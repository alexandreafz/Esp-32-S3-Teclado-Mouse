// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import android.app.Application
import android.content.Context
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.lifecycle.AndroidViewModel

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            Tema { TelaPrincipal() }
        }
    }
}

/** Sobrevive à rotação da tela: a conexão Bluetooth não cai ao girar o celular. */
class PrincipalViewModel(app: Application) : AndroidViewModel(app) {
    val conexao = ConexaoBle(app)
    private val prefs = app.getSharedPreferences("ajustes", Context.MODE_PRIVATE)

    var sensibilidade by mutableFloatStateOf(prefs.getFloat("sensibilidade", 1.2f))
        private set
    var sugestoes by mutableStateOf(prefs.getBoolean("sugestoes", false))
        private set

    /** Ctrl, Alt, Shift e Super "presos": valem para a próxima tecla e depois soltam. */
    val modificadores = mutableStateListOf<Int>()

    fun mudarSensibilidade(valor: Float) {
        sensibilidade = valor
        prefs.edit().putFloat("sensibilidade", valor).apply()
    }

    fun mudarSugestoes(valor: Boolean) {
        sugestoes = valor
        prefs.edit().putBoolean("sugestoes", valor).apply()
    }

    fun alternarModificador(tecla: Int) {
        if (!modificadores.remove(tecla)) modificadores.add(tecla)
    }

    /** Texto vindo do teclado do Android. Com modificador preso, o 1º caractere vira atalho. */
    fun texto(t: String) {
        if (modificadores.isEmpty() || t.isEmpty()) return conexao.digitar(t)
        val cp = t.codePointAt(0)
        val resto = t.substring(Character.charCount(cp))
        when {
            cp == '\n'.code -> tecla(Tecla.ENTER)
            cp in 0x20..0x7E -> tecla(cp)
            else -> {
                modificadores.clear()
                conexao.digitar(t)
                return
            }
        }
        conexao.digitar(resto)
    }

    /** Tecla especial ou atalho, junto com os modificadores presos. */
    fun tecla(codigo: Int) {
        conexao.teclas(modificadores.toList() + codigo)
        modificadores.clear()
    }

    override fun onCleared() {
        conexao.fechar()
    }
}

@Composable
fun Tema(conteudo: @Composable () -> Unit) {
    val escuro = isSystemInDarkTheme()
    val contexto = LocalContext.current
    val cores = when {
        Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ->
            if (escuro) dynamicDarkColorScheme(contexto) else dynamicLightColorScheme(contexto)
        escuro -> darkColorScheme(primary = Color(0xFF8DB0FF))
        else -> lightColorScheme(primary = Color(0xFF3B6FD8))
    }
    MaterialTheme(colorScheme = cores, content = conteudo)
}
