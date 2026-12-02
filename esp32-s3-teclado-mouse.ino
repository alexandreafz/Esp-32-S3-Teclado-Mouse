// Esp-32-S3-Teclado-Mouse — firmware do ESP32-S3
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Teclado e mouse USB controlados pelo app Android ou pelo app Linux, via Bluetooth LE — ESP32-S3
//
// O ESP32-S3 fica ligado na porta USB do computador e aparece para ele como teclado e mouse
// comuns. O celular conecta pelo Bluetooth e manda o que deve ser digitado ou movido.
//
// Para compilar: placa "ESP32S3 Dev Module", USB Mode "USB-OTG (TinyUSB)".
// As configurações (nome, PIN, layout) ficam em secrets.h: copie o secrets.example.h.
//
// Segurança:
//  - Só aceita comandos de um celular pareado com o PIN (conexão criptografada e autenticada).
//  - Só pareia durante 60 s depois de apertar o botão BOOT, e só se houver vaga.
//    Fora disso o PIN não funciona: a placa usa um PIN aleatório que ninguém conhece.
//  - Até 2 aparelhos pareados (ex.: o celular e o PC). Segurar o BOOT por 5 s apaga todos.

#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHIDMouse.h"
#include "keyboardLayout/Keyboard_pt_BR.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include "host/ble_hs.h"
#include "host/ble_store.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copie secrets.example.h para secrets.h e preencha com os seus dados."
#endif

#if !CONFIG_BT_NIMBLE_ENABLED
#error "Este firmware usa a pilha NimBLE (padrão do core esp32 3.x na ESP32-S3)."
#endif

// Declarada no NimBLE, mas fora dos cabeçalhos públicos: recarrega as chaves de endereço (IRK)
// dos celulares pareados, para reconhecê-los mesmo com endereço Bluetooth aleatório.
extern "C" int ble_hs_misc_restore_irks(void);

// ============ BLUETOOTH: IDENTIFICAÇÃO ============
// Os mesmos UUIDs estão no app (BleProtocolo.kt).
#define UUID_SERVICO "32e449c2-3b81-436c-88c1-03ce30fd46c7"
#define UUID_COMANDO "542b6745-297b-438c-9e4e-735d165ec1f0"  // celular → placa
#define UUID_ESTADO  "cb1106ce-f2b9-4c6b-98ed-55d5195f9b87"  // placa → celular (notificação)

const uint8_t VERSAO_PROTOCOLO = 1;

// Comandos (primeiro byte de cada mensagem escrita em UUID_COMANDO)
enum : uint8_t {
  CMD_TEXTO    = 0x01,  // [seq lo][seq hi][texto UTF-8...]  digita o texto
  CMD_TECLAS   = 0x02,  // [tecla]...  aperta todas juntas e solta (códigos do USBHIDKeyboard)
  CMD_MOVER    = 0x03,  // [dx][dy]  int8, movimento relativo do mouse
  CMD_ROLAR    = 0x04,  // [vertical][horizontal]  int8
  CMD_BOTAO    = 0x05,  // [botões][ação]  ação: 0 solta, 1 aperta, 2 clica
  CMD_LAYOUT   = 0x06,  // [0 = US, 1 = ABNT2]
  CMD_CANCELAR = 0x07,  // para de digitar e descarta o que estiver na fila
  CMD_ESTADO   = 0x08,  // pede um RESP_ESTADO
};

// Respostas (notificações em UUID_ESTADO)
enum : uint8_t {
  RESP_TEXTO     = 0x81,  // [seq lo][seq hi][não digitados lo][não digitados hi]
  RESP_ESTADO    = 0x82,  // [layout][versão do protocolo][itens na fila]
  RESP_CANCELADO = 0x83,
};

// ============ TEMPOS (milissegundos) ============
const uint32_t WDT_TIMEOUT        = 60000;  // reinicia se o loop travar por 60 s
const unsigned long TECLA_PRESSIONADA = 20;  // tempo com a tecla apertada
const unsigned long TECLA_INTERVALO   = 20;  // pausa entre uma tecla e a próxima
const unsigned long JANELA_PAREAMENTO = 60000;
const unsigned long BOOT_LONGO        = 5000;  // segurar o BOOT por 5 s apaga o celular salvo
const unsigned long PRAZO_AUTENTICAR  = 30000; // conexão sem pareamento válido é derrubada
const int           MAX_FALHAS_PIN    = 3;     // PIN errado 3 vezes fecha a janela de pareamento
const int           MAX_APARELHOS     = 2;     // aparelhos pareados ao mesmo tempo

const int PINO_BOOT = 0;

// ============ ESTADO ============
USBHIDKeyboard Keyboard;
USBHIDMouse Mouse;
Preferences prefs;

BLEServer* servidor = nullptr;
BLECharacteristic* carEstado = nullptr;

bool layoutAbnt2 = false;

// Conexões de aparelhos pareados: só elas podem mandar comandos.
volatile uint16_t liberadas[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
volatile unsigned long janelaAte = 0;   // fim da janela de pareamento (0 = fechada)
volatile int falhasPin = 0;
volatile int celularesSalvos = 0;
volatile bool cancelar = false;
volatile bool soltarTudo = false;       // pedido pelo Bluetooth ao desconectar

// Conexões ainda não liberadas e quando começaram (para derrubar quem não se autenticar)
struct ConexaoPendente { uint16_t handle; unsigned long inicio; };
ConexaoPendente pendentes[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];

// Filas: o Bluetooth só recebe; quem mexe no USB é o loop.
const size_t MAX_MENSAGEM = 250;
struct ItemTexto { uint16_t tamanho; uint8_t dados[MAX_MENSAGEM]; };
struct ItemMouse { uint8_t tipo; int8_t a; int8_t b; };
QueueHandle_t filaTexto;
QueueHandle_t filaMouse;

// ============ WATCHDOG ============
void iniciarWatchdog() {
  esp_task_wdt_config_t cfg = {
    .timeout_ms = WDT_TIMEOUT,
    .idle_core_mask = (1 << 0),
    .trigger_panic = true
  };
  esp_err_t ret = esp_task_wdt_reconfigure(&cfg);
  if (ret == ESP_ERR_INVALID_STATE) ret = esp_task_wdt_init(&cfg);
  if (ret != ESP_OK) {
    Serial.printf("Watchdog não configurado: %d\n", ret);
    return;
  }
  enableLoopWDT();
}

void alimentarWatchdog() {
  esp_task_wdt_reset();
}

// ============ LED ============
void led(uint8_t r, uint8_t g, uint8_t b) {
  if (PINO_LED_RGB >= 0) rgbLedWrite(PINO_LED_RGB, r, g, b);
}

bool estaLiberada(uint16_t h) {
  for (auto l : liberadas) if (l == h) return true;
  return false;
}

bool algumaLiberada() {
  for (auto l : liberadas) if (l != BLE_HS_CONN_HANDLE_NONE) return true;
  return false;
}

void liberar(uint16_t h) {
  if (estaLiberada(h)) return;
  for (auto& l : liberadas) if (l == BLE_HS_CONN_HANDLE_NONE) { l = h; return; }
}

// Retorna true se a conexão estava liberada.
bool revogar(uint16_t h) {
  bool estava = false;
  for (auto& l : liberadas) if (l == h) { l = BLE_HS_CONN_HANDLE_NONE; estava = true; }
  return estava;
}

bool janelaAberta() {
  unsigned long fim = janelaAte;
  return fim != 0 && (long)(fim - millis()) > 0;
}

void atualizarLed() {
  static unsigned long ultimo = 0;
  static int estadoAnterior = -1;
  int estado;
  if (janelaAberta()) estado = (millis() / 250) % 2 ? 1 : 2;   // azul piscando
  else if (algumaLiberada()) estado = 3;                        // verde
  else estado = 0;                                              // apagado
  if (estado == estadoAnterior && millis() - ultimo < 2000) return;
  ultimo = millis();
  estadoAnterior = estado;
  switch (estado) {
    case 1: led(0, 0, 40); break;
    case 2: led(0, 0, 0); break;
    case 3: led(0, 12, 0); break;
    default: led(0, 0, 0); break;
  }
}

// ============ PAREAMENTOS SALVOS NA FLASH ============
// O NimBLE deste core guarda os pareamentos só na RAM. Para o celular não precisar parear de
// novo a cada vez que o computador reinicia, copiamos tudo para a flash (Preferences).
ble_store_write_fn* gravarOriginal = nullptr;
ble_store_delete_fn* apagarOriginal = nullptr;
bool restaurando = false;

const int MAX_SALVOS = 4;
struct ColetaSec { ble_store_value_sec v[MAX_SALVOS]; int n; };

int coletarSec(int tipo, union ble_store_value* val, void* arg) {
  ColetaSec* c = (ColetaSec*)arg;
  if (c->n < MAX_SALVOS) c->v[c->n++] = val->sec;
  return 0;
}

void salvarPareamentos() {
  ColetaSec nossas = {}, deles = {};
  ble_store_iterate(BLE_STORE_OBJ_TYPE_OUR_SEC, coletarSec, &nossas);
  ble_store_iterate(BLE_STORE_OBJ_TYPE_PEER_SEC, coletarSec, &deles);
  prefs.putUInt("tam", sizeof(ble_store_value_sec));
  prefs.putBytes("nossas", nossas.v, nossas.n * sizeof(ble_store_value_sec));
  prefs.putBytes("deles", deles.v, deles.n * sizeof(ble_store_value_sec));
  Serial.printf("Pareamentos salvos na flash: %d\n", deles.n);
}

int gravarStore(int tipo, const union ble_store_value* val) {
  int rc = gravarOriginal(tipo, val);
  if (rc == 0 && !restaurando && tipo != BLE_STORE_OBJ_TYPE_CCCD) salvarPareamentos();
  return rc;
}

int contarCelulares();

int apagarStore(int tipo, const union ble_store_key* chave) {
  int rc = apagarOriginal(tipo, chave);
  if (rc == 0 && !restaurando && tipo != BLE_STORE_OBJ_TYPE_CCCD) {
    salvarPareamentos();
    // Um pareamento apagado (inclusive pelo NimBLE, quando o celular pede para parear de novo)
    // baixa a contagem; assim um pareamento seguinte ainda é reconhecido como novo.
    celularesSalvos = contarCelulares();
  }
  return rc;
}

void restaurarPareamentos() {
  gravarOriginal = ble_hs_cfg.store_write_cb;
  apagarOriginal = ble_hs_cfg.store_delete_cb;
  ble_hs_cfg.store_write_cb = gravarStore;
  ble_hs_cfg.store_delete_cb = apagarStore;

  // Dados de outra versão do core podem ter outro formato: nesse caso, descarta.
  if (prefs.getUInt("tam", 0) != sizeof(ble_store_value_sec)) return;

  ble_store_value_sec v[MAX_SALVOS];
  restaurando = true;
  size_t n = prefs.getBytes("nossas", v, sizeof(v)) / sizeof(ble_store_value_sec);
  for (size_t i = 0; i < n; i++) ble_store_write_our_sec(&v[i]);
  n = prefs.getBytes("deles", v, sizeof(v)) / sizeof(ble_store_value_sec);
  for (size_t i = 0; i < n; i++) ble_store_write_peer_sec(&v[i]);
  restaurando = false;
  ble_hs_misc_restore_irks();
}

int contarCelulares() {
  int n = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &n);
  return n;
}

// Apaga todos os pareamentos, menos o do endereço informado (nullptr apaga todos).
void apagarCelulares(const ble_addr_t* manter) {
  ble_addr_t enderecos[MAX_SALVOS];
  int n = 0;
  ble_store_util_bonded_peers(enderecos, &n, MAX_SALVOS);
  for (int i = 0; i < n; i++) {
    if (manter && ble_addr_cmp(&enderecos[i], manter) == 0) continue;
    ble_gap_unpair(&enderecos[i]);
  }
  celularesSalvos = contarCelulares();
}

// ============ BLUETOOTH: SEGURANÇA E CONEXÕES ============
bool conexaoSegura(uint16_t handle) {
  ble_gap_conn_desc d;
  if (ble_gap_conn_find(handle, &d) != 0) return false;
  return d.sec_state.encrypted && d.sec_state.authenticated && d.sec_state.bonded;
}

void lembrarPendente(uint16_t handle) {
  for (auto& p : pendentes) {
    if (p.handle == BLE_HS_CONN_HANDLE_NONE) { p.handle = handle; p.inicio = millis(); return; }
  }
}

void esquecerPendente(uint16_t handle) {
  for (auto& p : pendentes) if (p.handle == handle) p.handle = BLE_HS_CONN_HANDLE_NONE;
}

class Conexoes : public BLEServerCallbacks {
  void onConnect(BLEServer* s, ble_gap_conn_desc* desc) override {
    Serial.printf("Conexão %d aberta\n", desc->conn_handle);
    lembrarPendente(desc->conn_handle);
    // Celular já pareado: retoma a criptografia. Desconhecido: o Android pede o PIN.
    ble_gap_security_initiate(desc->conn_handle);
    BLEDevice::startAdvertising();  // continua visível para o celular certo, se for outro
  }

  void onDisconnect(BLEServer* s, ble_gap_conn_desc* desc) override {
    Serial.printf("Conexão %d fechada\n", desc->conn_handle);
    esquecerPendente(desc->conn_handle);
    if (revogar(desc->conn_handle)) {
      // O aparelho que saiu pode ter deixado teclas, botões ou uma colagem pela metade.
      cancelar = true;
      soltarTudo = true;
    }
    BLEDevice::startAdvertising();
  }

  // Chamado pelo NimBLE no evento BLE_SM_IOACT_DISP: o PIN que o celular tem que digitar.
  uint32_t onPassKeyRequest() override {
    if (janelaAberta()) return PIN_PAREAMENTO;
    Serial.println("Pedido de pareamento fora da janela: recusado (PIN aleatório)");
    return esp_random() % 1000000;
  }

  void onAuthenticationComplete(ble_gap_conn_desc* desc) override {
    uint16_t h = desc->conn_handle;
    bool ok = desc->sec_state.encrypted && desc->sec_state.authenticated && desc->sec_state.bonded;
    if (!ok) {
      Serial.println("Pareamento falhou (PIN errado ou cancelado)");
      falhasPin = falhasPin + 1;
      if (janelaAberta() && falhasPin >= MAX_FALHAS_PIN) {
        janelaAte = 0;
        Serial.println("PIN errado demais: janela de pareamento fechada");
      }
      ble_gap_terminate(h, BLE_ERR_REM_USER_CONN_TERM);
      return;
    }

    int agora = contarCelulares();
    if (agora > celularesSalvos) {  // pareamento novo
      if (!janelaAberta()) {
        Serial.println("Pareamento novo fora da janela: apagado");
        ble_gap_unpair(&desc->peer_id_addr);
        return;
      }
      celularesSalvos = agora;
      janelaAte = 0;
      Serial.printf("Aparelho pareado e salvo (%d de %d)\n", agora, MAX_APARELHOS);
    }

    esquecerPendente(h);
    liberar(h);
    cancelar = false;
    Serial.printf("Conexão %d liberada\n", h);

    // Pede uma conexão rápida (intervalo de 7,5 a 15 ms): o mouse fica fluido. O Linux usa
    // 30 a 50 ms se a placa não pedir; o Android pode ajustar por conta própria.
    ble_gap_upd_params p = {};
    p.itvl_min = 6;              // x 1,25 ms
    p.itvl_max = 12;
    p.latency = 0;
    p.supervision_timeout = 300; // x 10 ms
    ble_gap_update_params(h, &p);
  }
};

void notificar(const uint8_t* dados, size_t n) {
  if (!algumaLiberada()) return;
  carEstado->setValue((uint8_t*)dados, n);
  carEstado->notify();
}

void notificarEstado() {
  uint8_t r[] = { RESP_ESTADO, (uint8_t)layoutAbnt2, VERSAO_PROTOCOLO,
                  (uint8_t)uxQueueMessagesWaiting(filaTexto) };
  notificar(r, sizeof(r));
}

class Comandos : public BLECharacteristicCallbacks {
  // Roda na tarefa do Bluetooth: só confere e põe na fila certa.
  void onWrite(BLECharacteristic* c, ble_gap_conn_desc* desc) override {
    uint16_t h = desc->conn_handle;
    if (!estaLiberada(h) || !conexaoSegura(h)) return;

    const uint8_t* d = c->getData();
    size_t n = c->getLength();
    if (n == 0 || n > MAX_MENSAGEM) return;

    switch (d[0]) {
      case CMD_MOVER:
      case CMD_ROLAR:
      case CMD_BOTAO:
        if (n >= 3) {
          ItemMouse m = { d[0], (int8_t)d[1], (int8_t)d[2] };
          xQueueSend(filaMouse, &m, 0);
        }
        break;
      case CMD_CANCELAR: {
        cancelar = true;
        xQueueReset(filaTexto);
        break;
      }
      default: {
        ItemTexto item;
        item.tamanho = n;
        memcpy(item.dados, d, n);
        if (xQueueSend(filaTexto, &item, 0) != pdTRUE) Serial.println("Fila de texto cheia");
        break;
      }
    }
  }
};

void iniciarBluetooth() {
  BLEDevice::init(NOME_BLUETOOTH);
  restaurarPareamentos();
  celularesSalvos = contarCelulares();
  Serial.printf("Aparelhos pareados: %d de %d\n", celularesSalvos, MAX_APARELHOS);

  // PIN digitado no celular (a placa "mostra", o celular digita), com vínculo salvo,
  // proteção contra intermediário (MITM) e LE Secure Connections.
  // (Configurado direto no NimBLE: os setters do BLESecurity não ligam no core 3.3.0.)
  ble_hs_cfg.sm_io_cap = BLE_HS_IO_DISPLAY_ONLY;
  ble_hs_cfg.sm_bonding = 1;
  ble_hs_cfg.sm_mitm = 1;
  ble_hs_cfg.sm_sc = 1;
  ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

  for (auto& p : pendentes) p.handle = BLE_HS_CONN_HANDLE_NONE;
  for (auto& l : liberadas) l = BLE_HS_CONN_HANDLE_NONE;

  servidor = BLEDevice::createServer();
  servidor->setCallbacks(new Conexoes());

  BLEService* servico = servidor->createService(UUID_SERVICO);
  BLECharacteristic* carComando = servico->createCharacteristic(
    UUID_COMANDO,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR |
    BLECharacteristic::PROPERTY_WRITE_AUTHEN);
  carComando->setCallbacks(new Comandos());

  carEstado = servico->createCharacteristic(
    UUID_ESTADO,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_READ_AUTHEN |
    BLECharacteristic::PROPERTY_NOTIFY);

  servico->start();

  BLEAdvertising* anuncio = BLEDevice::getAdvertising();
  anuncio->addServiceUUID(UUID_SERVICO);
  anuncio->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.println("Bluetooth pronto");
}

// Derruba conexões que não se autenticaram a tempo (estranhos ocupando a placa).
void verificarPendentes() {
  for (auto& p : pendentes) {
    if (p.handle != BLE_HS_CONN_HANDLE_NONE && millis() - p.inicio > PRAZO_AUTENTICAR) {
      Serial.printf("Conexão %d sem pareamento válido: derrubada\n", p.handle);
      ble_gap_terminate(p.handle, BLE_ERR_REM_USER_CONN_TERM);
      p.handle = BLE_HS_CONN_HANDLE_NONE;
    }
  }
}

// ============ BOTÃO BOOT ============
void abrirJanela() {
  falhasPin = 0;
  janelaAte = millis() + JANELA_PAREAMENTO;
  if (janelaAte == 0) janelaAte = 1;
  Serial.println("Pareamento liberado por 60 s");
}

void verificarBotao() {
  static bool apertado = false;
  static bool longoFeito = false;
  static unsigned long inicio = 0;
  bool agora = digitalRead(PINO_BOOT) == LOW;

  if (agora && !apertado) { apertado = true; longoFeito = false; inicio = millis(); }

  if (agora && apertado && !longoFeito && millis() - inicio >= BOOT_LONGO) {
    longoFeito = true;
    Serial.println("BOOT segurado: apagando os aparelhos pareados");
    for (auto l : liberadas) if (l != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(l, BLE_ERR_REM_USER_CONN_TERM);
    apagarCelulares(nullptr);
    abrirJanela();
  }

  if (!agora && apertado) {
    apertado = false;
    if (!longoFeito && millis() - inicio > 50) {
      celularesSalvos = contarCelulares();
      if (celularesSalvos < MAX_APARELHOS) abrirJanela();
      else {
        Serial.println("Já há 2 aparelhos pareados. Segure o BOOT 5 s para apagar todos.");
        for (int i = 0; i < 3; i++) { led(40, 0, 0); delay(150); led(0, 0, 0); delay(150); }
      }
    }
  }
}

// ============ MOUSE ============
void processarMouse() {
  ItemMouse m;
  int dx = 0, dy = 0;
  auto enviarMovimento = [&]() {
    while (dx != 0 || dy != 0) {
      int8_t x = constrain(dx, -127, 127), y = constrain(dy, -127, 127);
      Mouse.move(x, y);
      dx -= x; dy -= y;
    }
  };

  while (xQueueReceive(filaMouse, &m, 0) == pdTRUE) {
    if (m.tipo == CMD_MOVER) { dx += m.a; dy += m.b; continue; }  // junta movimentos seguidos
    enviarMovimento();
    if (m.tipo == CMD_ROLAR) {
      Mouse.move(0, 0, m.a, m.b);
    } else if (m.tipo == CMD_BOTAO) {
      uint8_t botoes = (uint8_t)m.a & (MOUSE_LEFT | MOUSE_RIGHT | MOUSE_MIDDLE);
      if (m.b == 0) Mouse.release(botoes);
      else if (m.b == 1) Mouse.press(botoes);
      else Mouse.click(botoes);
    }
  }
  enviarMovimento();
}

// ============ TECLADO ============
void definirLayout(bool abnt2) {
  layoutAbnt2 = abnt2;
  Keyboard.begin(abnt2 ? KeyboardLayout_pt_BR : KeyboardLayout_en_US);
}

// Aperta e solta com uma pausa entre os dois: rápido demais, o computador pode perder teclas.
// Entre uma tecla e outra atende o mouse, para ele não travar enquanto um texto é digitado.
void escreverTecla(uint8_t c) {
  Keyboard.press(c);
  delay(TECLA_PRESSIONADA);
  Keyboard.release(c);
  delay(TECLA_INTERVALO);
  processarMouse();
}

void pressionarComShift(uint8_t key) {
  Keyboard.press(KEY_LEFT_SHIFT);
  Keyboard.press(key);
  delay(TECLA_PRESSIONADA);
  Keyboard.releaseAll();
  delay(TECLA_INTERVALO);
}

// No ABNT2, ~ ^ ` são teclas mortas: sozinhas precisam de um espaço depois.
bool ehTeclaMorta(char c) {
  return c == '~' || c == '^' || c == '`';
}

// Digita um caractere acentuado (Unicode) no layout ABNT2. Retorna false se não souber.
bool digitarAcentuado(uint32_t cp) {
  if (cp == 0xE7) { escreverTecla(KEY_C_CEDILLA); return true; }       // ç
  if (cp == 0xC7) { pressionarComShift(KEY_C_CEDILLA); return true; }  // Ç
  if (cp == 0xB4) { escreverTecla(KEY_ACUTE); escreverTecla(' '); return true; }  // ´

  // Linhas: agudo, grave, circunflexo, til, trema. Colunas: letra base em baseMin.
  static const char* baseMin[] = { "aeiou", "aeiou", "aeiou", "aon", "aeiou" };
  static const uint16_t tabela[5][5] = {
    { 0xE1, 0xE9, 0xED, 0xF3, 0xFA },
    { 0xE0, 0xE8, 0xEC, 0xF2, 0xF9 },
    { 0xE2, 0xEA, 0xEE, 0xF4, 0xFB },
    { 0xE3, 0xF5, 0xF1, 0, 0 },
    { 0xE4, 0xEB, 0xEF, 0xF6, 0xFC },
  };

  bool maiuscula = false;
  uint32_t minus = cp;
  if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) {  // maiúsculas Latin-1
    minus = cp + 0x20;
    maiuscula = true;
  }

  for (int acento = 0; acento < 5; acento++) {
    for (int i = 0; i < 5 && tabela[acento][i]; i++) {
      if (tabela[acento][i] != minus) continue;
      switch (acento) {
        case 0: escreverTecla(KEY_ACUTE); break;
        case 1: escreverTecla('`'); break;
        case 2: escreverTecla('^'); break;
        case 3: escreverTecla('~'); break;
        case 4: pressionarComShift(KEY_UMLAUT); break;
      }
      char base = baseMin[acento][i];
      escreverTecla(maiuscula ? base - 32 : base);
      return true;
    }
  }
  return false;
}

// Digita um texto UTF-8. Retorna quantos caracteres não puderam ser digitados.
int digitarTexto(const uint8_t* t, size_t n) {
  int naoDigitados = 0;
  size_t i = 0;
  while (i < n && !cancelar) {
    uint8_t b = t[i];

    if (b < 0x80) {  // ASCII
      if (b == '\n') escreverTecla(KEY_RETURN);
      else if (b == '\t') escreverTecla(KEY_TAB);
      else if (b == '\r') { /* ignora: o \n já dá o Enter */ }
      else if (b >= 0x20 && b < 0x7F) {
        escreverTecla(b);
        if (layoutAbnt2 && ehTeclaMorta(b)) escreverTecla(' ');
      }
      else naoDigitados++;
      i++;
    }
    else if ((b & 0xE0) == 0xC0 && i + 1 < n) {  // 2 bytes: acentos do português
      uint32_t cp = ((b & 0x1F) << 6) | (t[i + 1] & 0x3F);
      if (cp == 0xA0) escreverTecla(' ');  // espaço não separável
      else if (!(layoutAbnt2 && digitarAcentuado(cp))) naoDigitados++;
      i += 2;
    }
    else {  // 3 ou 4 bytes (emojis, símbolos): não há como digitar
      naoDigitados++;
      i++;
      while (i < n && (t[i] & 0xC0) == 0x80) i++;
    }
    alimentarWatchdog();
  }
  return naoDigitados;
}

void apertarTeclas(const uint8_t* teclas, size_t n) {
  Keyboard.releaseAll();
  for (size_t i = 0; i < n; i++) Keyboard.press(teclas[i]);
  delay(60);
  Keyboard.releaseAll();
  delay(TECLA_INTERVALO);
}

void processarTexto() {
  ItemTexto item;
  if (xQueueReceive(filaTexto, &item, 0) != pdTRUE) return;
  const uint8_t* d = item.dados;
  size_t n = item.tamanho;

  switch (d[0]) {
    case CMD_TEXTO: {
      if (n < 3) break;
      int falhas = digitarTexto(d + 3, n - 3);
      if (cancelar) break;
      uint8_t r[] = { RESP_TEXTO, d[1], d[2], (uint8_t)(falhas & 0xFF), (uint8_t)(falhas >> 8) };
      notificar(r, sizeof(r));
      break;
    }
    case CMD_TECLAS:
      apertarTeclas(d + 1, n - 1);
      break;
    case CMD_LAYOUT:
      if (n >= 2) definirLayout(d[1] != 0);
      notificarEstado();
      break;
    case CMD_ESTADO:
      notificarEstado();
      break;
  }
}

void soltarTudoAgora() {
  Keyboard.releaseAll();
  Mouse.release(MOUSE_ALL);
}

// ============ SETUP / LOOP ============
void setup() {
  Serial.begin(115200);
  pinMode(PINO_BOOT, INPUT_PULLUP);
  led(0, 0, 0);

  filaTexto = xQueueCreate(24, sizeof(ItemTexto));
  filaMouse = xQueueCreate(128, sizeof(ItemMouse));

  Keyboard.begin();
  Mouse.begin();
  USB.begin();
  definirLayout(LAYOUT_ABNT2_AO_LIGAR);

  prefs.begin("pareamentos", false);
  iniciarWatchdog();
  iniciarBluetooth();

  if (celularesSalvos == 0) {
    Serial.println("Nenhum aparelho pareado: aperte o BOOT para liberar o pareamento.");
  }
}

void loop() {
  if (soltarTudo) {
    soltarTudo = false;
    xQueueReset(filaTexto);
    xQueueReset(filaMouse);
    soltarTudoAgora();
  }

  if (cancelar && algumaLiberada()) {
    // CMD_CANCELAR: a digitação em andamento já parou; avisa o app e volta ao normal.
    cancelar = false;
    Keyboard.releaseAll();
    uint8_t r[] = { RESP_CANCELADO };
    notificar(r, sizeof(r));
  }

  processarMouse();
  processarTexto();
  verificarBotao();
  verificarPendentes();
  atualizarLed();
  alimentarWatchdog();
  delay(2);
}
