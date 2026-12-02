// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import android.content.Context
import android.text.InputType
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager

/**
 * View invisível que recebe o teclado do Android e repassa tudo para a placa.
 *
 * O teclado do Android não manda "teclas", manda edições de texto: confirma um texto
 * (commitText), mostra uma palavra ainda em composição (setComposingText, com sugestões),
 * apaga (deleteSurroundingText) ou, às vezes, manda uma tecla de verdade (sendKeyEvent).
 * Aqui cada edição vira o que o computador precisa receber: texto novo ou Backspaces.
 */
class CapturaTeclado(contexto: Context) : View(contexto) {

    /** Texto a digitar. */
    var aoTexto: (String) -> Unit = {}

    /** Tecla especial (código do USBHIDKeyboard), ex.: Tecla.BACKSPACE, Tecla.ENTER. */
    var aoTecla: (Int) -> Unit = {}

    /**
     * Com sugestões o Gboard mostra palavras e corrige; sem elas, cada letra vai na hora
     * (mais previsível para terminal e senhas).
     */
    var sugestoes = false
        set(valor) {
            if (field == valor) return
            field = valor
            imm.restartInput(this)
        }

    private val imm = contexto.getSystemService(InputMethodManager::class.java)

    init {
        isFocusable = true
        isFocusableInTouchMode = true
    }

    fun mostrarTeclado() {
        requestFocus()
        imm.showSoftInput(this, InputMethodManager.SHOW_IMPLICIT)
    }

    fun esconderTeclado() {
        imm.hideSoftInputFromWindow(windowToken, 0)
        clearFocus()
    }

    override fun onCheckIsTextEditor() = true

    override fun onCreateInputConnection(info: EditorInfo): InputConnection {
        info.inputType = if (sugestoes) {
            InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or
                InputType.TYPE_TEXT_FLAG_AUTO_CORRECT
        } else {
            // "Senha visível" faz o Gboard mandar letra por letra, sem composição nem corretor.
            InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD or
                InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS or InputType.TYPE_TEXT_FLAG_MULTI_LINE
        }
        info.imeOptions = EditorInfo.IME_ACTION_NONE or EditorInfo.IME_FLAG_NO_EXTRACT_UI or
            EditorInfo.IME_FLAG_NO_FULLSCREEN or EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
        info.initialSelStart = 0
        info.initialSelEnd = 0
        return Conexao()
    }

    // Teclado físico (ou Bluetooth) ligado ao celular também funciona.
    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean =
        tratarTecla(event) || super.onKeyDown(keyCode, event)

    private fun tratarTecla(e: KeyEvent): Boolean {
        val especial = when (e.keyCode) {
            KeyEvent.KEYCODE_DEL -> Tecla.BACKSPACE
            KeyEvent.KEYCODE_FORWARD_DEL -> Tecla.DELETE
            KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER -> Tecla.ENTER
            KeyEvent.KEYCODE_TAB -> Tecla.TAB
            KeyEvent.KEYCODE_ESCAPE -> Tecla.ESC
            KeyEvent.KEYCODE_DPAD_UP -> Tecla.CIMA
            KeyEvent.KEYCODE_DPAD_DOWN -> Tecla.BAIXO
            KeyEvent.KEYCODE_DPAD_LEFT -> Tecla.ESQUERDA
            KeyEvent.KEYCODE_DPAD_RIGHT -> Tecla.DIREITA
            KeyEvent.KEYCODE_MOVE_HOME -> Tecla.HOME
            KeyEvent.KEYCODE_MOVE_END -> Tecla.END
            KeyEvent.KEYCODE_PAGE_UP -> Tecla.PAGE_UP
            KeyEvent.KEYCODE_PAGE_DOWN -> Tecla.PAGE_DOWN
            else -> null
        }
        if (especial != null) {
            aoTecla(especial)
            return true
        }
        val c = e.unicodeChar
        if (c != 0) {
            aoTexto(String(Character.toChars(c)))
            return true
        }
        return false
    }

    private inner class Conexao : BaseInputConnection(this, false) {
        /** Palavra em composição: já foi digitada no computador, mas o Gboard ainda pode trocá-la. */
        private var compondo = ""

        /** Troca o que está em composição por [novo], mandando só a diferença. */
        private fun trocar(novo: String) {
            var comum = 0
            while (comum < compondo.length && comum < novo.length && compondo[comum] == novo[comum]) comum++
            if (comum > 0 && Character.isHighSurrogate(compondo[comum - 1])) comum--
            val apagar = compondo.codePointCount(comum, compondo.length)
            repeat(apagar) { aoTecla(Tecla.BACKSPACE) }
            if (comum < novo.length) aoTexto(novo.substring(comum))
        }

        override fun commitText(text: CharSequence, newCursorPosition: Int): Boolean {
            trocar(text.toString())
            compondo = ""
            return true
        }

        override fun setComposingText(text: CharSequence, newCursorPosition: Int): Boolean {
            trocar(text.toString())
            compondo = text.toString()
            return true
        }

        override fun finishComposingText(): Boolean {
            compondo = ""
            return true
        }

        override fun setComposingRegion(start: Int, end: Int): Boolean = true

        override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
            // O texto antes do cursor é a palavra em composição: o que for apagado sai dela.
            val apagados = compondo.takeLast(beforeLength.coerceAtMost(compondo.length))
            compondo = compondo.dropLast(apagados.length)
            val vezes = apagados.codePointCount(0, apagados.length) + (beforeLength - apagados.length)
            repeat(vezes) { aoTecla(Tecla.BACKSPACE) }
            repeat(afterLength) { aoTecla(Tecla.DELETE) }
            return true
        }

        override fun sendKeyEvent(event: KeyEvent): Boolean {
            if (event.action == KeyEvent.ACTION_DOWN) tratarTecla(event)
            return true
        }

        override fun performEditorAction(actionCode: Int): Boolean {
            aoTecla(Tecla.ENTER)
            return true
        }

        // O campo "parece" sempre ter texto antes do cursor: assim o Backspace nunca é
        // ignorado pelo teclado, e ele não tenta recompor palavras antigas.
        override fun getTextBeforeCursor(n: Int, flags: Int): CharSequence = " ".repeat(minOf(n, 32))

        override fun getTextAfterCursor(n: Int, flags: Int): CharSequence = ""

        override fun getCursorCapsMode(reqModes: Int): Int = 0
    }
}
