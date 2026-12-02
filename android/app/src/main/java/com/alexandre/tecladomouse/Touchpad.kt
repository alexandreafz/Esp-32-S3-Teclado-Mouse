// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import kotlin.math.abs
import kotlin.math.min

/**
 * Área de touchpad:
 *  - 1 dedo arrastando: move o ponteiro (mais rápido quanto mais rápido o dedo);
 *  - toque: clique esquerdo; toque com 2 dedos: direito; com 3 dedos: do meio;
 *  - 2 dedos arrastando: rola a página;
 *  - toque longo: segura o botão esquerdo para arrastar; soltar o dedo solta o botão.
 */
@Composable
fun Touchpad(
    sensibilidade: Float,
    aoMover: (Float, Float) -> Unit,
    aoRolar: (Int) -> Unit,
    aoClicar: (Int) -> Unit,
    aoSegurar: (Boolean) -> Unit,
    modifier: Modifier = Modifier,
) {
    val vibrar = LocalHapticFeedback.current
    val sens by rememberUpdatedState(sensibilidade)
    var segurando by remember { mutableStateOf(false) }
    val cores = MaterialTheme.colorScheme

    Box(
        modifier
            .background(
                if (segurando) cores.primaryContainer else cores.surfaceVariant,
                RoundedCornerShape(16.dp),
            )
            .border(1.dp, cores.outlineVariant, RoundedCornerShape(16.dp))
            .pointerInput(Unit) {
                val folga = viewConfiguration.touchSlop
                val passoRolagem = 28.dp.toPx()
                val tempoToque = 250L
                val tempoLongo = viewConfiguration.longPressTimeoutMillis

                awaitEachGesture {
                    val primeiro = awaitFirstDown(requireUnconsumed = false)
                    val inicio = primeiro.uptimeMillis
                    var maxDedos = 1
                    var dedosAntes = 1
                    var centroAntes = primeiro.position
                    var distancia = 0f
                    var moveu = false
                    var rolagem = 0f
                    var ultimoTempo = inicio

                    while (true) {
                        // Enquanto o dedo está parado, espera o toque longo.
                        val podeSegurar = !moveu && !segurando && maxDedos == 1
                        val evento = if (podeSegurar) {
                            val resta = tempoLongo - (ultimoTempo - inicio)
                            withTimeoutOrNull(resta.coerceAtLeast(1)) { awaitPointerEvent() }
                        } else {
                            awaitPointerEvent()
                        }
                        if (evento == null) {
                            segurando = true
                            vibrar.performHapticFeedback(HapticFeedbackType.LongPress)
                            aoSegurar(true)
                            continue
                        }

                        ultimoTempo = evento.changes.maxOf { it.uptimeMillis }
                        val ativos = evento.changes.filter { it.pressed }
                        evento.changes.forEach { it.consume() }
                        if (ativos.isEmpty()) break

                        maxDedos = maxOf(maxDedos, ativos.size)
                        val centro = ativos.fold(Offset.Zero) { s, c -> s + c.position } / ativos.size.toFloat()
                        if (ativos.size != dedosAntes) {  // entrou ou saiu um dedo: recomeça a medida
                            dedosAntes = ativos.size
                            centroAntes = centro
                            continue
                        }
                        val d = centro - centroAntes
                        centroAntes = centro
                        distancia += d.getDistance()
                        if (distancia > folga) moveu = true
                        if (!moveu) continue

                        if (ativos.size == 1) {
                            // Aceleração: movimento lento é preciso, rápido atravessa a tela.
                            val velocidade = d.getDistance()
                            val fator = sens * (0.6f + min(velocidade / 25f, 2.4f))
                            aoMover(d.x * fator, d.y * fator)
                        } else {
                            // Rolagem "natural", como no celular: o conteúdo acompanha os dedos.
                            rolagem += d.y
                            while (abs(rolagem) >= passoRolagem) {
                                val sinal = if (rolagem > 0) 1 else -1
                                aoRolar(sinal)
                                rolagem -= sinal * passoRolagem
                            }
                        }
                    }

                    if (segurando) {
                        segurando = false
                        aoSegurar(false)
                    } else if (!moveu) {
                        if (ultimoTempo - inicio < tempoToque * 2) {
                            aoClicar(
                                when (maxDedos) {
                                    1 -> BleProtocolo.BOTAO_ESQUERDO
                                    2 -> BleProtocolo.BOTAO_DIREITO
                                    else -> BleProtocolo.BOTAO_MEIO
                                }
                            )
                        }
                    }
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Text(
                if (segurando) "SEGURANDO" else "TOUCHPAD",
                style = MaterialTheme.typography.titleMedium,
                fontWeight = FontWeight.Bold,
                color = cores.primary.copy(alpha = 0.6f),
            )
            Text(
                "toque = clique · 2 dedos = rolar / botão direito\ntoque longo = segurar e arrastar",
                style = MaterialTheme.typography.bodySmall,
                textAlign = TextAlign.Center,
                color = cores.onSurfaceVariant.copy(alpha = 0.7f),
            )
        }
    }
}

/** Botão do mouse: aperta quando o dedo encosta e solta quando sai (dá para arrastar). */
@Composable
fun BotaoMouse(
    rotulo: String,
    aoMudar: (apertado: Boolean) -> Unit,
    modifier: Modifier = Modifier,
) {
    var apertado by remember { mutableStateOf(false) }
    val vibrar = LocalHapticFeedback.current
    val cores = MaterialTheme.colorScheme
    Box(
        modifier
            .background(
                if (apertado) cores.primary else cores.secondaryContainer,
                RoundedCornerShape(12.dp),
            )
            .pointerInput(Unit) {
                detectTapGestures(onPress = {
                    apertado = true
                    vibrar.performHapticFeedback(HapticFeedbackType.TextHandleMove)
                    aoMudar(true)
                    tryAwaitRelease()
                    apertado = false
                    aoMudar(false)
                })
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            rotulo,
            fontWeight = FontWeight.Bold,
            color = if (apertado) cores.onPrimary else cores.onSecondaryContainer,
        )
    }
}
