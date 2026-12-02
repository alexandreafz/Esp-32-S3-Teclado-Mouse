// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import android.content.Intent
import android.net.Uri
import android.widget.Toast
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

const val SITE = "https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse"

private const val LICENCA = "MIT License\n\n" +
    "Copyright (c) 2026 Alexandre Ferreira (https://github.com/alexandreafz/alexandreafz)\n\n" +
    "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and " +
    "associated documentation files (the \"Software\"), to deal in the Software without restriction, including " +
    "without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell " +
    "copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the " +
    "following conditions:\n\n" +
    "The above copyright notice and this permission notice shall be included in all copies or substantial " +
    "portions of the Software.\n\n" +
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT " +
    "LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO " +
    "EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER " +
    "IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR " +
    "THE USE OR OTHER DEALINGS IN THE SOFTWARE."

/** "Sobre": versão, autor, licença e página do projeto (com o texto completo da licença MIT). */
@Composable
fun DialogoSobre(aoFechar: () -> Unit) {
    val contexto = LocalContext.current
    var verLicenca by remember { mutableStateOf(false) }
    val versao = remember {
        runCatching { contexto.packageManager.getPackageInfo(contexto.packageName, 0).versionName }
            .getOrNull() ?: ""
    }

    if (verLicenca) {
        AlertDialog(
            onDismissRequest = { verLicenca = false },
            confirmButton = { TextButton(onClick = { verLicenca = false }) { Text("OK") } },
            title = { Text("Licença") },
            text = {
                Text(LICENCA, Modifier.verticalScroll(rememberScrollState()), fontSize = 13.sp)
            },
        )
        return
    }

    AlertDialog(
        onDismissRequest = aoFechar,
        confirmButton = { TextButton(onClick = aoFechar) { Text("OK") } },
        dismissButton = {
            TextButton(onClick = { verLicenca = true }) { Text("Licença") }
            TextButton(onClick = {
                try {
                    contexto.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(SITE)))
                } catch (e: Exception) {
                    Toast.makeText(contexto, SITE, Toast.LENGTH_LONG).show()
                }
            }) { Text("Página do projeto") }
        },
        title = { Text("Teclado e Mouse $versao") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text("O teclado e o touchpad do celular controlam, pelo Bluetooth, o computador " +
                    "(ou celular, TV) onde a placa ESP32-S3 está ligada no USB.")
                Text("Autor: Alexandre Ferreira\nLicença: MIT")
                Column {
                    Text("Página do projeto:", fontWeight = FontWeight.Bold)
                    Text(SITE)
                }
            }
        },
    )
}
