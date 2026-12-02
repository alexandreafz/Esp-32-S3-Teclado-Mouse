// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import java.io.ByteArrayOutputStream
import java.util.UUID

/**
 * Mensagens trocadas com o ESP32-S3. Tem que bater com o firmware
 * (esp32-s3-teclado-mouse.ino): mesmos UUIDs e mesmos códigos.
 */
object BleProtocolo {
    val SERVICO: UUID = UUID.fromString("32e449c2-3b81-436c-88c1-03ce30fd46c7")
    val COMANDO: UUID = UUID.fromString("542b6745-297b-438c-9e4e-735d165ec1f0")
    val ESTADO: UUID = UUID.fromString("cb1106ce-f2b9-4c6b-98ed-55d5195f9b87")
    val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

    const val VERSAO = 1

    private const val CMD_TEXTO: Byte = 0x01
    private const val CMD_TECLAS: Byte = 0x02
    private const val CMD_MOVER: Byte = 0x03
    private const val CMD_ROLAR: Byte = 0x04
    private const val CMD_BOTAO: Byte = 0x05
    private const val CMD_LAYOUT: Byte = 0x06
    private const val CMD_CANCELAR: Byte = 0x07
    private const val CMD_ESTADO: Byte = 0x08

    const val RESP_TEXTO = 0x81
    const val RESP_ESTADO = 0x82
    const val RESP_CANCELADO = 0x83

    // Botões do mouse (iguais aos do USBHIDMouse)
    const val BOTAO_ESQUERDO = 0x01
    const val BOTAO_DIREITO = 0x02
    const val BOTAO_MEIO = 0x04

    const val SOLTA = 0
    const val APERTA = 1
    const val CLICA = 2

    /** O firmware aceita até 250 bytes por mensagem. */
    const val MAX_MENSAGEM = 250

    fun texto(seq: Int, utf8: ByteArray): ByteArray =
        byteArrayOf(CMD_TEXTO, (seq and 0xFF).toByte(), ((seq shr 8) and 0xFF).toByte()) + utf8

    fun teclas(codigos: List<Int>): ByteArray =
        byteArrayOf(CMD_TECLAS) + ByteArray(codigos.size) { codigos[it].toByte() }

    fun mover(dx: Int, dy: Int) = byteArrayOf(CMD_MOVER, dx.toByte(), dy.toByte())

    fun rolar(vertical: Int, horizontal: Int) =
        byteArrayOf(CMD_ROLAR, vertical.toByte(), horizontal.toByte())

    fun botao(botoes: Int, acao: Int) = byteArrayOf(CMD_BOTAO, botoes.toByte(), acao.toByte())

    fun layout(abnt2: Boolean) = byteArrayOf(CMD_LAYOUT, if (abnt2) 1 else 0)

    fun cancelar() = byteArrayOf(CMD_CANCELAR)

    fun estado() = byteArrayOf(CMD_ESTADO)

    /** Divide o texto em pedaços de até [max] bytes UTF-8, sem cortar um caractere ao meio. */
    fun dividirUtf8(texto: String, max: Int): List<ByteArray> {
        val pedacos = mutableListOf<ByteArray>()
        val atual = ByteArrayOutputStream()
        var i = 0
        while (i < texto.length) {
            val cp = texto.codePointAt(i)
            val bytes = String(Character.toChars(cp)).toByteArray(Charsets.UTF_8)
            if (atual.size() + bytes.size > max) {
                pedacos += atual.toByteArray()
                atual.reset()
            }
            atual.write(bytes)
            i += Character.charCount(cp)
        }
        if (atual.size() > 0) pedacos += atual.toByteArray()
        return pedacos
    }
}

/** Códigos de tecla do USBHIDKeyboard (Arduino) que o firmware repassa ao computador. */
object Tecla {
    const val CTRL = 0x80
    const val SHIFT = 0x81
    const val ALT = 0x82
    const val SUPER = 0x83
    const val ALTGR = 0x86

    const val CIMA = 0xDA
    const val BAIXO = 0xD9
    const val ESQUERDA = 0xD8
    const val DIREITA = 0xD7
    const val MENU = 0xED
    const val BACKSPACE = 0xB2
    const val TAB = 0xB3
    const val ENTER = 0xB0
    const val ESC = 0xB1
    const val INSERT = 0xD1
    const val DELETE = 0xD4
    const val PAGE_UP = 0xD3
    const val PAGE_DOWN = 0xD6
    const val HOME = 0xD2
    const val END = 0xD5
    const val CAPS_LOCK = 0xC1
    const val PRINT_SCREEN = 0xCE

    /** F1 a F12. */
    fun f(n: Int): Int = 0xC2 + (n - 1)
}
