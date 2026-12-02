// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Mensagens trocadas com o ESP32-S3. Tem que bater com o firmware
// (esp32-s3-teclado-mouse.ino) e com o app Android (BleProtocolo.kt).
#pragma once

#include <QBluetoothUuid>
#include <QByteArray>
#include <QList>
#include <QString>

namespace Protocolo {

inline const QBluetoothUuid SERVICO{QStringLiteral("32e449c2-3b81-436c-88c1-03ce30fd46c7")};
inline const QBluetoothUuid COMANDO{QStringLiteral("542b6745-297b-438c-9e4e-735d165ec1f0")};
inline const QBluetoothUuid ESTADO{QStringLiteral("cb1106ce-f2b9-4c6b-98ed-55d5195f9b87")};

constexpr int VERSAO = 1;
constexpr int MAX_MENSAGEM = 250;  // o firmware aceita até 250 bytes por mensagem

enum Comando : char {
    CMD_TEXTO = 0x01,     // [seq lo][seq hi][texto UTF-8]
    CMD_TECLAS = 0x02,    // [tecla]...  aperta juntas e solta
    CMD_MOVER = 0x03,     // [dx][dy]
    CMD_ROLAR = 0x04,     // [vertical][horizontal]
    CMD_BOTAO = 0x05,     // [botões][ação]
    CMD_LAYOUT = 0x06,    // [0 US | 1 ABNT2]
    CMD_CANCELAR = 0x07,
    CMD_ESTADO = 0x08,
};

enum Resposta : unsigned char {
    RESP_TEXTO = 0x81,      // [seq lo][seq hi][falhas lo][falhas hi]
    RESP_ESTADO = 0x82,     // [layout][versão][fila]
    RESP_CANCELADO = 0x83,
};

enum Botao { ESQUERDO = 0x01, DIREITO = 0x02, MEIO = 0x04 };
enum Acao { SOLTA = 0, APERTA = 1, CLICA = 2 };

inline QByteArray texto(quint16 seq, const QByteArray &utf8) {
    QByteArray m;
    m.append(CMD_TEXTO).append(char(seq & 0xFF)).append(char(seq >> 8)).append(utf8);
    return m;
}

inline QByteArray teclas(const QList<int> &codigos) {
    QByteArray m(1, CMD_TECLAS);
    for (int c : codigos) m.append(char(c));
    return m;
}

inline QByteArray mover(int dx, int dy) { return QByteArray{} + CMD_MOVER + char(dx) + char(dy); }
inline QByteArray rolar(int v, int h) { return QByteArray{} + CMD_ROLAR + char(v) + char(h); }
inline QByteArray botao(int b, int acao) { return QByteArray{} + CMD_BOTAO + char(b) + char(acao); }
inline QByteArray layout(bool abnt2) { return QByteArray{} + CMD_LAYOUT + char(abnt2 ? 1 : 0); }
inline QByteArray cancelar() { return QByteArray(1, CMD_CANCELAR); }
inline QByteArray estado() { return QByteArray(1, CMD_ESTADO); }

/** Divide em pedaços de até max bytes UTF-8 sem cortar um caractere ao meio. */
inline QList<QByteArray> dividirUtf8(const QString &t, int max) {
    QList<QByteArray> pedacos;
    QByteArray atual;
    for (auto it = t.cbegin(); it != t.cend();) {
        int n = (it->isHighSurrogate() && (it + 1) != t.cend()) ? 2 : 1;
        QByteArray b = QString(it, n).toUtf8();
        if (atual.size() + b.size() > max) {
            pedacos.append(atual);
            atual.clear();
        }
        atual.append(b);
        it += n;
    }
    if (!atual.isEmpty()) pedacos.append(atual);
    return pedacos;
}

}  // namespace Protocolo

/** Códigos de tecla do USBHIDKeyboard (Arduino), repassados pela placa ao computador. */
namespace Tecla {
constexpr int CTRL = 0x80, SHIFT = 0x81, ALT = 0x82, SUPER = 0x83, ALTGR = 0x86;
constexpr int CIMA = 0xDA, BAIXO = 0xD9, ESQUERDA = 0xD8, DIREITA = 0xD7;
constexpr int MENU = 0xED, BACKSPACE = 0xB2, TAB = 0xB3, ENTER = 0xB0, ESC = 0xB1;
constexpr int INSERT = 0xD1, DELETE = 0xD4, PAGE_UP = 0xD3, PAGE_DOWN = 0xD6;
constexpr int HOME = 0xD2, END = 0xD5, CAPS_LOCK = 0xC1, NUM_LOCK = 0xDB;
constexpr int PRINT_SCREEN = 0xCE, SCROLL_LOCK = 0xCF, PAUSE = 0xD0;
constexpr int f(int n) { return 0xC2 + (n - 1); }  // F1 a F12
}  // namespace Tecla
