# Teclado e Mouse (app Android)

App que transforma o celular em teclado e mouse do computador, por meio de um ESP32-S3 ligado
no USB do computador e conectado ao celular por Bluetooth LE.

A explicação completa (firmware, segurança, pareamento, uso e protocolo) está no
[README principal](../README.md).

## Arquivos

| Arquivo | O que faz |
|---|---|
| `BleProtocolo.kt` | UUIDs, comandos e códigos de tecla (iguais aos do firmware) |
| `ConexaoBle.kt` | procura, pareamento, conexão, fila de escritas GATT, colagem |
| `CapturaTeclado.kt` | recebe o teclado do Android e converte em texto e teclas |
| `Touchpad.kt` | touchpad e botões do mouse |
| `TelaPrincipal.kt` | tela, diálogos e painel de teclas especiais |
| `MainActivity.kt` | activity, ViewModel, ajustes e tema |
| `Sobre.kt` | janela "Sobre": versão, autor, licença MIT e página do projeto |

## Compilar

```bash
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

O APK de release é assinado com a chave em `keystore/` (fora do git): `./gradlew assembleRelease`.

**Licença:** [MIT](../LICENSE).
