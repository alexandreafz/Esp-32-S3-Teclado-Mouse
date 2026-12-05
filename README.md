# Esp-32 S3 - Teclado e Mouse

🇺🇸 [English](#english) · 🇧🇷 [Português](#português)

---

## English

### What it is

**An ESP32-S3 board becomes a USB keyboard and mouse that you control over Bluetooth, from your
phone or from a Linux PC.** The board is plugged into the USB port of a computer, phone or TV
and looks like an ordinary keyboard and mouse to it: no driver, no app on that side.

![The phone controlling a Debian PC](docs/celular-linux.en.png)

![The Debian app controlling a phone](docs/linux-celular.en.png)

It is the sibling of the [Telegram keyboard](https://github.com/alexandreafz/Esp-32-S3-Teclado):
same board, but controlled up close, with no Wi-Fi and no internet.

| Folder | What it is |
|---|---|
| [root](.) | **ESP32-S3 firmware** (Arduino): `esp32-s3-teclado-mouse.ino` |
| [`android/`](android/) | **Android app** (Kotlin + Jetpack Compose): the phone's own keyboard, a touchpad, the three mouse buttons and paste |
| [`linux/`](linux/) | **Linux app** (C++/Qt6): this PC's mouse and keyboard are locked into the window and drive the other device |

### ✨ Features

- **Android keyboard**: every letter goes straight to the computer, with Enter, Backspace and
  accents.
- **Touchpad** on the phone: drag to move, tap to click, two fingers for right click and scroll,
  three fingers for middle click, long press to drag.
- **Linux app**: click the area and the PC's mouse and keyboard are **locked into the window**
  (Wayland); the pointer of the other device reaches every corner of its screen. Press and
  release **Ctrl+Alt** to let go.
- **Three mouse buttons**, held while you hold them.
- **Paste** the clipboard: the board types it, with a progress bar and cancel.
- **Special keys**: Esc, Tab, arrows, F1–F12, Ctrl+Alt+Del, Ctrl+Alt+F1…F7, Alt+Tab…
- **US or Brazilian ABNT2 layout** of the computer where the board is plugged in.
- **Secure**: only your devices (up to 2), paired with a PIN **and** a press of the board's BOOT
  button, can control it. The link is encrypted and authenticated (LE Secure Connections).
- Remembers the paired devices across power cycles and reconnects by itself; releases every key
  and button if the connection drops; watchdog.

### 📥 Download (no building needed)

Open the [**latest release**][release] and download, under *Assets*:

- **Phone** — `TecladoMouse-….apk`: open it on the phone. If Android asks, allow installing apps
  from this source. Android 8 or newer with Bluetooth LE.
- **Linux PC (Debian/Ubuntu)** — `esp32-teclado-mouse_….deb`:
  ```sh
  sudo apt install ./esp32-teclado-mouse_*.deb
  ```
  Requires Debian 13 (trixie) or newer, or Ubuntu 25.04 or newer.

The **firmware** has to be built by you, because your PIN goes inside it (see below).

> [!NOTE]
> Tested with an ESP32-S3 DevKitC-1, a Samsung Galaxy S20 FE (Android 13) and **Debian 13**
> (KDE Plasma 6 on Wayland). Other phones, distributions and desktops should work, but have not
> been tested.

### 🛒 Where to buy

| Part | Link |
|---|---|
| ESP32-S3 development board with **two USB-C ports** | [AliExpress](https://s.click.aliexpress.com/e/_c3AbwGkp) |

The listing has several options. Any option with **two USB-C ports** works (one is the
keyboard and mouse, the other is for power and uploading): the firmware uses about 0.7 MB and no
PSRAM, so smaller ones like N8R2 are fine too. I use the **N16R8**, the board this project was
tested with. Avoid options with **N32** or ending in **V** (e.g. N32R8V): their octal flash needs
other upload settings.

**Cable:** on a computer with a USB-A port, use an ordinary USB-A → USB-C cable. On a computer
with USB-C or on a phone, a USB-C → USB-C cable is enough (tested with the board linked above, with
no OTG adapter). Use a data cable: some cheap cables only charge. If another board does not power
up with a USB-C → USB-C cable, use a USB-C → USB-A OTG adapter plus the ordinary cable.

> [!NOTE]
> This is an affiliate link: you pay the same price and I get a small commission, which helps
> keep the project going.

### 🔧 Firmware

You need an **ESP32-S3** with native USB (e.g. ESP32-S3 DevKitC-1) and the **Arduino IDE** with
the **esp32 3.x** boards package (tested with 3.3.0). No extra libraries.

1. Copy `secrets.example.h` to **`secrets.h`** and set your 6-digit **PIN** (`PIN_PAREAMENTO`),
   the Bluetooth name, the layout at power-up and the RGB LED pin (48 on DevKitC-1 v1.0, 38 on
   v1.1, -1 for none). `secrets.h` is in `.gitignore`.
2. **Tools → Board → ESP32S3 Dev Module** and **Tools → USB Mode → USB-OTG (TinyUSB)**.
3. Upload, then plug the board's **USB** port (not UART) into the computer, phone or TV.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=default .
arduino-cli upload  --fqbn esp32:esp32:esp32s3:USBMode=default -p /dev/ttyACM0 .
```

### 🤝 Pairing

1. Press the board's **BOOT** button: the LED blinks **blue** for 60 seconds.
2. In the app: **Search for board** and pick it.
3. Type the **PIN** from `secrets.h`.

Next time just open the app. Outside those 60 seconds the board refuses any new pairing, even
with the right PIN.

| LED | Meaning |
|---|---|
| blinking blue | pairing open (60 s) |
| green | a device is connected |
| off | waiting |
| red, 3 blinks | BOOT pressed, but 2 devices are already paired |

| BOOT | Does |
|---|---|
| short press | opens pairing for 60 s (if fewer than 2 devices are paired) |
| hold 5 s | forgets every paired device and opens pairing |

### 🧩 How it works

The apps talk to the board over a Bluetooth LE GATT service (`32e449c2-…`). Each write is one
command (type text, press keys, move, scroll, mouse button, layout, cancel, status) and the
board answers through notifications. The board then acts as a TinyUSB composite device
(keyboard + mouse). The full protocol is in the Portuguese section and in
[`linux/src/protocolo.h`](linux/src/protocolo.h).

### Building the apps

- **Android:** open `android/` in Android Studio, or `cd android && ./gradlew assembleDebug`.
- **Linux:**
  ```sh
  sudo apt install build-essential cmake pkg-config qt6-base-dev qt6-base-private-dev \
      qt6-connectivity-dev libwayland-dev wayland-protocols
  cd linux && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
  ```
  `linux/packaging/build-deb.sh` builds the `.deb`.

### ☕ Support the project

If this project helped you, consider buying me a coffee:

<a href="https://buymeacoffee.com/alexandreafz"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy me a coffee" height="60" width="217"></a>

---

**License:** [MIT](LICENSE). Android is a trademark of Google LLC; Bluetooth is a trademark of
Bluetooth SIG, Inc.; ESP32 is a trademark of Espressif Systems.

---

## Português

### O que é

**Uma placa ESP32-S3 vira teclado e mouse USB controlados pelo Bluetooth, do celular ou de um
PC com Linux.** A placa fica ligada no USB de um computador, celular ou TV e, para ele, é um
teclado e um mouse comuns: sem driver e sem app nenhum desse lado.

![O celular controlando um PC com Debian](docs/celular-linux.pt.png)

![O app do Debian controlando um celular](docs/linux-celular.pt.png)

É o irmão do [teclado pelo Telegram](https://github.com/alexandreafz/Esp-32-S3-Teclado): a mesma
placa, mas controlada de perto, sem Wi-Fi e sem internet.

| Pasta | O que é |
|---|---|
| [raiz](.) | **Firmware do ESP32-S3** (Arduino): `esp32-s3-teclado-mouse.ino` |
| [`android/`](android/) | **App Android** (Kotlin + Jetpack Compose): o próprio teclado do celular, touchpad, os três botões do mouse e colagem |
| [`linux/`](linux/) | **App para Linux** (C++/Qt6): o mouse e o teclado deste PC ficam presos na janela e controlam o outro aparelho |

### ✨ O que ele faz

- **Teclado do Android**: cada letra vai na hora para o computador, com Enter, Backspace e
  acentos (á, ã, ç…).
- **Touchpad** na tela do celular:
  | Gesto | Ação |
  |---|---|
  | arrastar 1 dedo | move o ponteiro |
  | toque | clique esquerdo |
  | toque com 2 dedos | clique direito |
  | toque com 3 dedos | clique do meio |
  | arrastar 2 dedos | rola a página |
  | toque longo e arrastar | segura o botão esquerdo (selecionar, arrastar janelas) |
- **App para Linux**: clique na área e o mouse e o teclado do PC ficam **presos na janela**
  (Wayland); o ponteiro do outro aparelho vai até qualquer canto da tela. Para soltar, aperte e
  solte **Ctrl+Alt**. Tem também um quadro com o texto já enviado.
- **Três botões do mouse** (Esquerdo, Meio, Direito): apertam enquanto você segura.
- **Colar** a área de transferência: a placa digita, com barra de progresso e cancelamento.
- **Ctrl, Alt, Shift, Super** presos: toque em *Ctrl* e depois digite `c` para Ctrl+C.
- **Teclas especiais**: Esc, Tab, setas, Home/End, PgUp/PgDn, F1–F12, Ctrl+Alt+Del,
  Ctrl+Alt+F1…F7 (terminais), Alt+Tab, Ctrl+C/V/X/Z/A/S e outras.
- **Layout US ou ABNT2** do computador onde a placa está.
- **Seguro**: só os seus aparelhos (até 2), pareados com PIN, controlam a placa (veja abaixo).
- **Lembra os aparelhos** mesmo depois de desligar e reconecta sozinho.
- **Solta tudo se a conexão cair**: nenhuma tecla ou botão fica preso. **Watchdog**: a placa
  reinicia sozinha se travar.

### 📥 Baixar (sem compilar)

Abra a [**versão mais recente**][release] e baixe, em *Assets*:

- **Celular** — `TecladoMouse-….apk`: abra o arquivo no celular. Se o Android pedir, permita
  instalar apps desta fonte. Android 8 ou mais novo, com Bluetooth LE.
- **PC com Linux (Debian/Ubuntu)** — `esp32-teclado-mouse_….deb`:
  ```sh
  sudo apt install ./esp32-teclado-mouse_*.deb
  ```
  Requer Debian 13 (trixie) ou mais novo, ou Ubuntu 25.04 ou mais novo.

O **firmware** você compila, porque o seu PIN vai dentro dele (veja abaixo).

> [!NOTE]
> Testado com uma ESP32-S3 DevKitC-1, um Samsung Galaxy S20 FE (Android 13) e o **Debian 13**
> (KDE Plasma 6 no Wayland). Outros celulares, distribuições e ambientes devem funcionar, mas
> não foram testados.

### 🛒 Onde comprar

| Peça | Link |
|---|---|
| Placa ESP32-S3 com **dois conectores USB-C** | [AliExpress](https://s.click.aliexpress.com/e/_c3AbwGkp) |

O anúncio tem várias opções. Qualquer opção com **dois conectores USB-C** serve (um é o teclado
e mouse, o outro serve para energia e gravação): o firmware ocupa cerca de 0,7 MB e não usa
PSRAM, então as menores, como a N8R2, também funcionam. Eu uso a **N16R8**, a placa com que o
projeto foi testado. Evite as opções com **N32** ou terminadas em **V** (ex.: N32R8V): a flash
octal delas precisa de outras configurações de gravação.

**Cabo:** num computador com porta USB-A, use um cabo USB-A → USB-C comum. Num computador com
USB-C ou num celular, um cabo USB-C → USB-C basta (testado com a placa do link acima, sem adaptador
OTG). Use um cabo de dados: alguns cabos baratos só carregam. Se outra placa não ligar com o cabo
USB-C → USB-C, use um adaptador OTG USB-C → USB-A e o cabo comum.

> [!NOTE]
> Este é um link de afiliado: você paga o mesmo preço e eu recebo uma pequena comissão, que
> ajuda a manter o projeto.

### 🔧 Firmware

Você precisa de uma **ESP32-S3** com USB nativo (ex.: ESP32-S3 DevKitC-1) e da **Arduino IDE**
com o pacote de placas **esp32 3.x** (testado com o 3.3.0). Nenhuma biblioteca extra.

1. Copie `secrets.example.h` para **`secrets.h`** e ajuste:
   - `PIN_PAREAMENTO`: o seu PIN de 6 dígitos. **Troque o do exemplo.**
   - `NOME_BLUETOOTH`: o nome que aparece no celular.
   - `LAYOUT_ABNT2_AO_LIGAR`: o layout ao ligar.
   - `PINO_LED_RGB`: o LED da placa (48 na DevKitC-1 v1.0, 38 na v1.1, -1 para não usar).

   O `secrets.h` está no `.gitignore`, então nunca vai para o GitHub.
2. **Ferramentas → Placa → ESP32S3 Dev Module** e **Ferramentas → USB Mode → USB-OTG (TinyUSB)**.
3. Grave e ligue a porta **USB** da placa (não a UART) no computador, celular ou TV.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=default .
arduino-cli upload  --fqbn esp32:esp32:esp32s3:USBMode=default -p /dev/ttyACM0 .
```

### 🔒 Segurança

Qualquer aparelho por perto **vê** a placa na lista do Bluetooth, mas ninguém manda comandos
sem estar pareado. E parear exige duas coisas ao mesmo tempo:

1. **o PIN** de 6 dígitos (do seu `secrets.h`), e
2. **estar com a placa na mão** para apertar o **BOOT**, que libera o pareamento por 60 s.

Fora desses 60 segundos a placa **recusa qualquer pareamento novo, mesmo com o PIN certo**.
Durante a janela, 3 PINs errados fecham a janela.

- A placa guarda **até 2 aparelhos** (por exemplo, o celular e um PC), e os dois podem ficar
  conectados ao mesmo tempo. Com 2 salvos, o BOOT nem abre o pareamento.
- A conexão é **criptografada e autenticada** (LE Secure Connections, com proteção contra
  intermediário). A placa só aceita comandos de aparelhos salvos.
- Uma conexão que não se autentica em 30 s é derrubada.
- O que você digita (inclusive senhas) vai direto para a placa: não passa por servidor nenhum e
  não fica histórico.

### 🤝 Parear

1. Aperte o **BOOT** da placa: o LED pisca em **azul** por 60 s.
2. No app: **Procurar placa** e escolha a placa.
3. Digite o **PIN** do `secrets.h`.

Das próximas vezes, basta abrir o app.

| LED | Significa |
|---|---|
| azul piscando | pareamento liberado (60 s) |
| verde | aparelho conectado |
| apagado | esperando |
| vermelho piscando 3× | você apertou o BOOT, mas já há 2 aparelhos salvos |

| BOOT | Faz |
|---|---|
| aperto rápido | libera o pareamento por 60 s (se houver menos de 2 aparelhos salvos) |
| segurar 5 s | apaga todos os aparelhos salvos e libera o pareamento |

### ⌨️ Uso

- **Layout US / BR**: tem que ser igual ao layout configurado **no computador** onde a placa
  está. Acentos só saem no BR.
- **Colar**: a placa digita uns 20 a 25 caracteres por segundo, tecla por tecla, para o
  computador não perder letras. Emojis e símbolos fora do teclado não são digitados (o app avisa
  quantos ficaram de fora).
- **Android**: o botão ⌨ abre o teclado; menu → Ajustes tem a velocidade do ponteiro e as
  sugestões do teclado (desligadas, cada letra vai na hora, o melhor para terminal e senhas).
- **Linux**: clique na área para prender o mouse e o teclado; **Ctrl+Alt** solta
  (Ctrl+Alt+outra tecla vai para o aparelho). Atalhos globais do PC (Alt+Tab, Super) ficam com
  o PC: use os botões de teclas especiais. Mais em [`linux/README.md`](linux/README.md).

### 🩺 Problemas comuns

| Problema | O que fazer |
|---|---|
| "Pareamento recusado" | A janela de 60 s não estava aberta, ou o PIN estava errado. Aperte o BOOT e tente de novo. |
| O BOOT só pisca vermelho | Já há 2 aparelhos salvos. Segure o BOOT por 5 s para apagar todos. |
| "A placa não aceitou a conexão" | A placa foi apagada (BOOT 5 s), mas o aparelho ainda lembra dela. No app: **Esquecer placa** e pareie de novo. |
| A placa não aparece na procura | Ela está ligada e com este firmware? Já há 2 aparelhos conectados? |
| Letras trocadas, `/` vira `;` | O layout do app não bate com o do computador: troque US/BR. |
| Nada é digitado | A placa está na porta USB nativa? O USB Mode estava em "USB-OTG (TinyUSB)" ao gravar? |

### 🧩 Como funciona por dentro

```
App Android / Linux ──Bluetooth LE (GATT, pareado)──▶ ESP32-S3 ──USB HID──▶ Computador
  teclado, mouse,                                     fila de comandos     teclado + mouse
  botões, colar                                       → USBHIDKeyboard     (sem driver)
                                                      → USBHIDMouse
```

| UUID | Direção | Uso |
|---|---|---|
| `32e449c2-3b81-436c-88c1-03ce30fd46c7` | — | serviço |
| `542b6745-297b-438c-9e4e-735d165ec1f0` | app → placa | comandos (escrita, exige pareamento autenticado) |
| `cb1106ce-f2b9-4c6b-98ed-55d5195f9b87` | placa → app | respostas (notificação) |

| Byte | Comando | Dados |
|---|---|---|
| `0x01` | digitar texto | seq (2 bytes) + texto UTF-8 |
| `0x02` | apertar teclas juntas | códigos do `USBHIDKeyboard` (ex.: `0x80 0x82 0xD4` = Ctrl+Alt+Del) |
| `0x03` | mover o mouse | dx, dy (−127…127) |
| `0x04` | rolar | vertical, horizontal |
| `0x05` | botão do mouse | botões (1 esq., 2 dir., 4 meio), ação (0 solta, 1 aperta, 2 clica) |
| `0x06` | layout | 0 US, 1 ABNT2 |
| `0x07` | cancelar | para de digitar e esvazia a fila |
| `0x08` | estado | pede o estado |

Respostas: `0x81` texto digitado (seq + quantos caracteres não puderam ser digitados),
`0x82` estado (layout, versão do protocolo, fila), `0x83` cancelado.

- A colagem vai em pedaços de até ~240 bytes; o app só manda o próximo depois que a placa
  confirma o anterior, então um texto longo nunca estoura a memória da placa.
- O mouse tem prioridade: entre uma tecla e outra a placa atende o mouse.
- Ao liberar um aparelho, a placa pede um intervalo de conexão de 7,5 a 15 ms, para o mouse
  ficar fluido. O app Linux escreve pelo canal direto do BlueZ (`AcquireWrite`).
- O NimBLE do core esp32 3.x guarda os pareamentos só na RAM; o firmware os copia para a flash
  (Preferences) e os recarrega ao ligar.

### Compilar os apps

- **Android:** abra `android/` no Android Studio, ou `cd android && ./gradlew assembleDebug`.
- **Linux:**
  ```sh
  sudo apt install build-essential cmake pkg-config qt6-base-dev qt6-base-private-dev \
      qt6-connectivity-dev libwayland-dev wayland-protocols
  cd linux && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
  ```
  O `linux/packaging/build-deb.sh` gera o `.deb`.

### ☕ Apoie o projeto

Se este projeto te ajudou, considere me pagar um café:

<a href="https://buymeacoffee.com/alexandreafz"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Me pague um café" height="60" width="217"></a>

---

**Licença:** [MIT](LICENSE). Android é marca do Google LLC; Bluetooth é marca do Bluetooth SIG,
Inc.; ESP32 é marca da Espressif Systems.

[release]: https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse/releases/latest
