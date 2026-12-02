# Teclado e Mouse ESP32 — app para Linux

App em **C++ e Qt 6** que controla, pelo Bluetooth, a placa ESP32-S3 do projeto
[Esp-32-S3-Teclado-Mouse](..): a placa fica ligada no USB
de **outro** computador e digita e mexe o mouse nele.

A explicação do firmware, da segurança e das mensagens trocadas está no
[README principal](../README.md). O firmware é o mesmo do app
Android.

## ✨ O que ele faz

- **Mouse e teclado presos**: clique na área e o mouse e o teclado do PC passam a controlar o
  aparelho onde a placa está. O cursor do PC some e fica preso na janela, então o ponteiro do
  aparelho vai até qualquer canto da tela, sem bordas. **Para soltar: aperte e solte Ctrl+Alt.**
  (Ctrl+Alt+outra tecla, como Ctrl+Alt+T, vai para o aparelho e não solta.)
  | Com o mouse preso | Faz |
  |---|---|
  | mover o mouse | move o ponteiro do aparelho |
  | apertar e soltar os botões | aperta e solta o mesmo botão (dá para arrastar e selecionar) |
  | roda do mouse (vertical e horizontal) | rola |
  | digitar | digita no aparelho |

  Usa os protocolos `pointer-constraints` e `relative-pointer` do Wayland (KDE Plasma, GNOME e
  outros). Onde eles não existem (X11), o ponteiro acompanha o mouse enquanto ele estiver dentro
  da área.
- **Teclado capturado**: letras e acentos vão como texto (já resolvidos pelo layout deste PC);
  Enter, Tab, Esc, setas, F1–F12 e atalhos (Ctrl+C, Ctrl+Shift+T, Alt+F4…) vão como teclas.
  Tecla Super sozinha também vai.
- **Botões Esquerdo, Meio e Direito**: apertam enquanto você segura.
- **Teclas especiais** em abas: navegação, F1–F12, atalhos (Ctrl+Alt+Del, Alt+Tab…) e
  terminais (Ctrl+Alt+F1…F7). **Segurar Ctrl/Alt/Shift/Super** vale para a próxima tecla
  especial.
- **Digitar um texto** ou **colar a área de transferência**, com barra de progresso e
  cancelamento.
- **Layout US / BR (ABNT2)** do computador onde a placa está.
- **Pareamento pelo próprio app**: ele pede o PIN numa janela (registra um agente no BlueZ),
  sem depender do gerenciador de Bluetooth do KDE ou do GNOME.
- **Texto enviado**: um quadro mostra o que já foi digitado no computador (Backspace apaga, Enter
  pula linha).
- **Conectar / Desconectar**: desconectado, o app não tenta reconectar até você pedir.
- Reconecta sozinho e lembra a placa e o tamanho da janela.
- **Mouse rápido**: os comandos vão direto pelo canal de escrita do BlueZ (`AcquireWrite`), sem
  passar pelo D-Bus a cada movimento.

## 🔧 Compilar

Debian 13 / Ubuntu 24.04 ou mais novo:

```bash
sudo apt install build-essential cmake pkg-config qt6-base-dev qt6-base-private-dev \
    qt6-connectivity-dev libwayland-dev wayland-protocols
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/esp32-teclado-mouse
```

Para instalar no menu de aplicativos:

```bash
sudo cmake --install build          # em /usr/local
```

Ou gere o pacote Debian (`dist/esp32-teclado-mouse_<versão>-1_amd64.deb`):

```bash
packaging/build-deb.sh
sudo apt install ./dist/esp32-teclado-mouse_*.deb
```

## 🤝 Parear

A placa guarda **até 2 aparelhos** (por exemplo, o celular e este PC), e os dois podem ficar
conectados ao mesmo tempo. Se já houver 2, segure o BOOT por 5 s para apagar todos.

1. Aperte o **BOOT** da placa: o LED pisca em azul por 60 s.
2. No app: **Procurar placa**, escolha a placa e clique em **Usar esta placa**.
3. Digite o **PIN** (do `secrets.h` do firmware) na janela que aparecer.

Das próximas vezes, basta abrir o app.

## Observações

- Atalhos globais do sistema (Alt+Tab, Super, Ctrl+Alt+Del
  no KDE) ficam com o próprio PC: use os botões de teclas especiais.
- A mensagem `Missing CAP_NET_ADMIN permission` no terminal é só um aviso do Qt e pode ser
  ignorada: a placa usa endereço Bluetooth público.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `src/protocolo.h` | UUIDs, comandos e códigos de tecla (iguais aos do firmware) |
| `src/bluez.*` | agente de pareamento e operações do BlueZ por D-Bus |
| `src/conexao.*` | procura, conexão GATT, envio de comandos, colagem |
| `src/areacontrole.*` | área do mouse e captura do teclado |
| `src/travaponteiro.*` | prende o cursor na janela (Wayland) e lê o movimento puro do mouse |
| `src/janelaprincipal.*` | janela, teclas especiais, texto e diálogos |

- **Sobre** (barra de ferramentas): versão, autor, licença e página do projeto.

**Licença:** [MIT](../LICENSE).
