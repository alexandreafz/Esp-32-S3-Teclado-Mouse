// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import android.Manifest
import android.app.Activity
import android.bluetooth.BluetoothAdapter
import android.content.ClipboardManager
import android.content.Intent
import android.os.Build
import android.view.WindowManager
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.consumeWindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.isImeVisible
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ContentPaste
import androidx.compose.material.icons.filled.Keyboard
import androidx.compose.material.icons.filled.KeyboardHide
import androidx.compose.material.icons.filled.MoreVert
import androidx.compose.material.icons.filled.Widgets
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Slider
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.viewmodel.compose.viewModel
import com.alexandre.tecladomouse.ConexaoBle.Status

@OptIn(ExperimentalMaterial3Api::class, ExperimentalLayoutApi::class)
@Composable
fun TelaPrincipal(vm: PrincipalViewModel = viewModel()) {
    val conexao = vm.conexao
    val contexto = LocalContext.current
    val estado by conexao.estado.collectAsState()
    val colagem by conexao.colagem.collectAsState()
    val snackbar = remember { SnackbarHostState() }
    var captura by remember { mutableStateOf<CapturaTeclado?>(null) }

    var menuAberto by remember { mutableStateOf(false) }
    var procurarAberto by remember { mutableStateOf(false) }
    var ajustesAberto by remember { mutableStateOf(false) }
    var ajudaAberta by remember { mutableStateOf(false) }
    var sobreAberto by remember { mutableStateOf(false) }
    var especiaisAberto by remember { mutableStateOf(false) }
    var textoParaColar by remember { mutableStateOf<String?>(null) }

    val conectado = estado.status == Status.CONECTADO

    // ---------- Permissões ----------
    val pedirPermissoes = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { if (conexao.temPermissoes()) conexao.iniciar() }
    val permissoes = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
        arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
    else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
    val ligarBluetooth = rememberLauncherForActivityResult(
        ActivityResultContracts.StartActivityForResult()
    ) { conexao.conectar() }

    LaunchedEffect(Unit) {
        if (conexao.temPermissoes()) conexao.iniciar() else pedirPermissoes.launch(permissoes)
    }
    LaunchedEffect(Unit) {
        conexao.avisos.collect { snackbar.showSnackbar(it) }
    }

    // Tela acesa enquanto estiver conectado
    DisposableEffect(conectado) {
        val janela = (contexto as? Activity)?.window
        if (conectado) janela?.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        onDispose { janela?.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }
    }

    LaunchedEffect(vm.sugestoes, captura) { captura?.sugestoes = vm.sugestoes }

    Scaffold(
        snackbarHost = { SnackbarHost(snackbar) },
        topBar = {
            TopAppBar(
                title = { TituloStatus(estado) },
                actions = {
                    SingleChoiceSegmentedButtonRow(Modifier.width(112.dp)) {
                        SegmentedButton(
                            selected = !estado.layoutAbnt2,
                            onClick = { conexao.trocarLayout(false) },
                            shape = SegmentedButtonDefaults.itemShape(0, 2),
                            enabled = conectado,
                            icon = {},
                        ) { Text("US") }
                        SegmentedButton(
                            selected = estado.layoutAbnt2,
                            onClick = { conexao.trocarLayout(true) },
                            shape = SegmentedButtonDefaults.itemShape(1, 2),
                            enabled = conectado,
                            icon = {},
                        ) { Text("BR") }
                    }
                    Box {
                        IconButton(onClick = { menuAberto = true }) {
                            Icon(Icons.Default.MoreVert, contentDescription = "Menu")
                        }
                        DropdownMenu(expanded = menuAberto, onDismissRequest = { menuAberto = false }) {
                            DropdownMenuItem(text = { Text("Procurar placa") }, onClick = {
                                menuAberto = false; procurarAberto = true; conexao.procurar()
                            })
                            DropdownMenuItem(text = { Text("Esquecer placa") }, enabled = estado.nomePlaca != null, onClick = {
                                menuAberto = false; conexao.esquecer()
                            })
                            DropdownMenuItem(text = { Text("Ajustes") }, onClick = {
                                menuAberto = false; ajustesAberto = true
                            })
                            DropdownMenuItem(text = { Text("Ajuda") }, onClick = {
                                menuAberto = false; ajudaAberta = true
                            })
                            DropdownMenuItem(text = { Text("Sobre") }, onClick = {
                                menuAberto = false; sobreAberto = true
                            })
                        }
                    }
                },
            )
        },
    ) { margens ->
        Column(
            Modifier
                .fillMaxSize()
                .padding(margens)
                .consumeWindowInsets(margens)
                .imePadding()
                .padding(horizontal = 12.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            if (!conectado) {
                CartaoStatus(
                    estado = estado,
                    aoPermitir = { pedirPermissoes.launch(permissoes) },
                    aoLigarBluetooth = { ligarBluetooth.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)) },
                    aoProcurar = { procurarAberto = true; conexao.procurar() },
                    aoConectar = { conexao.conectar() },
                )
            }

            colagem?.let { c ->
                Card {
                    Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        Text("Colando: ${c.digitados} de ${c.total} caracteres")
                        LinearProgressIndicator(
                            progress = { if (c.total == 0) 0f else c.digitados.toFloat() / c.total },
                            modifier = Modifier.fillMaxWidth(),
                        )
                        TextButton(onClick = { conexao.cancelarColagem() }) { Text("Cancelar") }
                    }
                }
            }

            Touchpad(
                sensibilidade = vm.sensibilidade,
                aoMover = { dx, dy -> conexao.mover(dx, dy) },
                aoRolar = { conexao.rolar(it) },
                aoClicar = { conexao.botao(it, BleProtocolo.CLICA) },
                aoSegurar = { conexao.botao(BleProtocolo.BOTAO_ESQUERDO, if (it) BleProtocolo.APERTA else BleProtocolo.SOLTA) },
                modifier = Modifier.fillMaxWidth().weight(1f),
            )

            Row(Modifier.fillMaxWidth().height(56.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                for ((rotulo, botao) in listOf(
                    "Esquerdo" to BleProtocolo.BOTAO_ESQUERDO,
                    "Meio" to BleProtocolo.BOTAO_MEIO,
                    "Direito" to BleProtocolo.BOTAO_DIREITO,
                )) {
                    BotaoMouse(
                        rotulo,
                        aoMudar = { conexao.botao(botao, if (it) BleProtocolo.APERTA else BleProtocolo.SOLTA) },
                        modifier = Modifier.weight(1f).fillMaxSize(),
                    )
                }
            }

            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                for ((rotulo, tecla) in listOf(
                    "Ctrl" to Tecla.CTRL, "Alt" to Tecla.ALT, "Shift" to Tecla.SHIFT, "Super" to Tecla.SUPER,
                )) {
                    FilterChip(
                        selected = tecla in vm.modificadores,
                        onClick = { vm.alternarModificador(tecla) },
                        label = { Text(rotulo) },
                        modifier = Modifier.weight(1f),
                    )
                }
            }

            val tecladoVisivel = WindowInsets.isImeVisible
            Row(Modifier.fillMaxWidth().height(52.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(
                    onClick = { if (tecladoVisivel) captura?.esconderTeclado() else captura?.mostrarTeclado() },
                    modifier = Modifier.weight(1f).fillMaxSize(),
                ) {
                    Icon(
                        if (tecladoVisivel) Icons.Default.KeyboardHide else Icons.Default.Keyboard,
                        contentDescription = if (tecladoVisivel) "Esconder teclado" else "Teclado",
                        modifier = Modifier.size(28.dp),
                    )
                }
                FilledTonalButton(
                    onClick = {
                        val area = contexto.getSystemService(ClipboardManager::class.java)
                        val texto = area?.primaryClip?.takeIf { it.itemCount > 0 }
                            ?.getItemAt(0)?.coerceToText(contexto)?.toString()
                        if (texto.isNullOrEmpty()) textoParaColar = ""
                        else textoParaColar = texto
                    },
                    enabled = conectado && colagem == null,
                    modifier = Modifier.weight(1f).fillMaxSize(),
                ) {
                    Icon(Icons.Default.ContentPaste, contentDescription = "Colar", modifier = Modifier.size(28.dp))
                }
                OutlinedButton(
                    onClick = { especiaisAberto = true },
                    modifier = Modifier.weight(1f).fillMaxSize(),
                ) {
                    Icon(Icons.Default.Widgets, contentDescription = "Teclas especiais", modifier = Modifier.size(28.dp))
                }
            }

            // Recebe o teclado do Android (invisível)
            AndroidView(
                factory = { ctx ->
                    CapturaTeclado(ctx).also {
                        it.aoTexto = { t -> vm.texto(t) }
                        it.aoTecla = { k -> vm.tecla(k) }
                        it.sugestoes = vm.sugestoes
                        captura = it
                    }
                },
                modifier = Modifier.size(1.dp),
            )
        }
    }

    // ---------- Diálogos ----------
    if (procurarAberto) {
        DialogoProcurar(
            conexao = conexao,
            aoFechar = { procurarAberto = false; conexao.pararProcura() },
        )
    }

    textoParaColar?.let { texto ->
        if (texto.isEmpty()) {
            AlertDialog(
                onDismissRequest = { textoParaColar = null },
                confirmButton = { TextButton(onClick = { textoParaColar = null }) { Text("OK") } },
                title = { Text("Nada para colar") },
                text = { Text("A área de transferência do celular está vazia (ou não tem texto).") },
            )
        } else {
            val caracteres = texto.codePointCount(0, texto.length)
            AlertDialog(
                onDismissRequest = { textoParaColar = null },
                confirmButton = {
                    Button(onClick = { conexao.colar(texto); textoParaColar = null }) { Text("Colar") }
                },
                dismissButton = { TextButton(onClick = { textoParaColar = null }) { Text("Cancelar") } },
                title = { Text("Colar $caracteres caractere(s)?") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            texto.take(200) + if (texto.length > 200) "…" else "",
                            fontFamily = FontFamily.Monospace,
                            style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier
                                .fillMaxWidth()
                                .background(MaterialTheme.colorScheme.surfaceVariant, RoundedCornerShape(8.dp))
                                .padding(8.dp),
                        )
                        Text(
                            "A placa digita o texto no computador, na janela que estiver com o cursor. " +
                                "Leva cerca de ${maxOf(1, caracteres * 45 / 1000)} s.",
                            style = MaterialTheme.typography.bodySmall,
                        )
                    }
                },
            )
        }
    }

    if (ajustesAberto) {
        AlertDialog(
            onDismissRequest = { ajustesAberto = false },
            confirmButton = { TextButton(onClick = { ajustesAberto = false }) { Text("OK") } },
            title = { Text("Ajustes") },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    Text("Velocidade do ponteiro: ${"%.1f".format(vm.sensibilidade)}")
                    Slider(
                        value = vm.sensibilidade,
                        onValueChange = { vm.mudarSensibilidade(it) },
                        valueRange = 0.4f..3f,
                    )
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text("Sugestões do teclado")
                            Text(
                                "Ligado: o corretor do Android funciona. Desligado: cada letra vai na hora " +
                                    "(melhor para terminal e senhas).",
                                style = MaterialTheme.typography.bodySmall,
                            )
                        }
                        Switch(checked = vm.sugestoes, onCheckedChange = { vm.mudarSugestoes(it) })
                    }
                }
            },
        )
    }

    if (ajudaAberta) {
        AlertDialog(
            onDismissRequest = { ajudaAberta = false },
            confirmButton = { TextButton(onClick = { ajudaAberta = false }) { Text("OK") } },
            title = { Text("Como usar") },
            text = {
                Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text("Primeira vez", fontWeight = FontWeight.Bold)
                    Text("1. Aperte o botão BOOT da placa: o LED pisca em azul por 60 s.\n" +
                        "2. Menu → Procurar placa e toque nela.\n" +
                        "3. Digite o PIN do secrets.h na janela do Android.")
                    Text("Dois aparelhos", fontWeight = FontWeight.Bold)
                    Text("A placa guarda até 2 aparelhos pareados (por exemplo, este celular e um PC " +
                        "com o app Linux). Para parear o segundo, aperte o BOOT de novo. Para trocar, " +
                        "segure o BOOT por 5 s: apaga todos e libera o pareamento.")
                    Text("Touchpad", fontWeight = FontWeight.Bold)
                    Text("Arraste para mover. Toque = clique; toque com 2 dedos = botão direito; " +
                        "com 3 dedos = botão do meio. 2 dedos arrastando rolam a página. " +
                        "Toque longo segura o botão para arrastar.")
                    Text("Ctrl, Alt, Shift, Super", fontWeight = FontWeight.Bold)
                    Text("Ficam presos até a próxima tecla: toque em Ctrl e depois digite c para Ctrl+C.")
                    Text("Layout US / BR", fontWeight = FontWeight.Bold)
                    Text("Tem que ser igual ao layout configurado no computador. Acentos (á, ç, ã) " +
                        "só saem no BR.")
                }
            },
        )
    }

    if (sobreAberto) DialogoSobre(aoFechar = { sobreAberto = false })

    if (especiaisAberto) {
        ModalBottomSheet(onDismissRequest = { especiaisAberto = false }) {
            PainelEspeciais(aoTecla = { teclas ->
                conexao.teclas((vm.modificadores.toList() + teclas).distinct())
                vm.modificadores.clear()
            })
        }
    }
}

@Composable
private fun TituloStatus(estado: ConexaoBle.Estado) {
    val (cor, texto) = when (estado.status) {
        Status.CONECTADO -> Color(0xFF2E9E5B) to (estado.nomePlaca ?: "Conectado")
        Status.CONECTANDO -> Color(0xFFE8A33A) to "Conectando…"
        Status.PAREANDO -> Color(0xFFE8A33A) to "Pareando…"
        Status.DESCONECTADO -> Color(0xFFD9534F) to "Desconectado"
        Status.SEM_PLACA -> Color.Gray to "Sem placa"
        Status.BLUETOOTH_DESLIGADO -> Color.Gray to "Bluetooth desligado"
        Status.SEM_PERMISSAO -> Color.Gray to "Sem permissão"
    }
    Row(verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(10.dp).background(cor, CircleShape))
        Spacer(Modifier.width(8.dp))
        Text(texto, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

@Composable
private fun CartaoStatus(
    estado: ConexaoBle.Estado,
    aoPermitir: () -> Unit,
    aoLigarBluetooth: () -> Unit,
    aoProcurar: () -> Unit,
    aoConectar: () -> Unit,
) {
    Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
        Column(Modifier.fillMaxWidth().padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            when (estado.status) {
                Status.SEM_PERMISSAO -> {
                    Text("O app precisa da permissão de Dispositivos próximos para achar a placa.")
                    Button(onClick = aoPermitir) { Text("Permitir") }
                }
                Status.BLUETOOTH_DESLIGADO -> {
                    Text("O Bluetooth do celular está desligado.")
                    Button(onClick = aoLigarBluetooth) { Text("Ligar Bluetooth") }
                }
                Status.SEM_PLACA -> {
                    Text("Nenhuma placa pareada.", fontWeight = FontWeight.Bold)
                    Text("1. Aperte o botão BOOT da placa (o LED pisca em azul).\n" +
                        "2. Toque em Procurar placa e escolha a sua.\n" +
                        "3. Digite o PIN da placa quando o Android pedir.")
                    Button(onClick = aoProcurar) { Text("Procurar placa") }
                }
                Status.PAREANDO -> {
                    Text("Digite o PIN da placa na janela de pareamento do Android.")
                    Text("Se a janela não aparecer, confira a área de notificações.",
                        style = MaterialTheme.typography.bodySmall)
                }
                Status.CONECTANDO -> Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp)
                    Spacer(Modifier.width(10.dp))
                    Text("Conectando a ${estado.nomePlaca ?: "placa"}…")
                }
                Status.DESCONECTADO -> {
                    Text("Placa desconectada. O app tenta de novo sozinho.")
                    Text("Ela está ligada no computador e a menos de uns 10 m?",
                        style = MaterialTheme.typography.bodySmall)
                    OutlinedButton(onClick = aoConectar) { Text("Conectar agora") }
                }
                Status.CONECTADO -> Unit
            }
        }
    }
}

@Composable
private fun DialogoProcurar(conexao: ConexaoBle, aoFechar: () -> Unit) {
    val encontradas by conexao.encontradas.collectAsState()
    val procurando by conexao.procurando.collectAsState()
    AlertDialog(
        onDismissRequest = aoFechar,
        confirmButton = {
            if (!procurando) TextButton(onClick = { conexao.procurar() }) { Text("Procurar de novo") }
        },
        dismissButton = { TextButton(onClick = aoFechar) { Text("Fechar") } },
        title = { Text("Escolha a placa") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                if (procurando) Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp)
                    Spacer(Modifier.width(8.dp))
                    Text("Procurando…")
                }
                if (encontradas.isEmpty() && !procurando) {
                    Text("Nenhuma placa encontrada. Ela está ligada e com o firmware do teclado e mouse?")
                }
                LazyColumn {
                    items(encontradas.sortedByDescending { it.rssi }, key = { it.endereco }) { placa ->
                        Column(
                            Modifier
                                .fillMaxWidth()
                                .clickable { conexao.escolher(placa); aoFechar() }
                                .padding(vertical = 10.dp)
                        ) {
                            Text(placa.nome, fontWeight = FontWeight.Bold)
                            Text("${placa.endereco} · sinal ${placa.rssi} dBm", style = MaterialTheme.typography.bodySmall)
                        }
                        HorizontalDivider()
                    }
                }
                Text("Lembre de apertar o BOOT da placa antes de parear.",
                    style = MaterialTheme.typography.bodySmall)
            }
        },
    )
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun PainelEspeciais(aoTecla: (List<Int>) -> Unit) {
    val C = Tecla.CTRL
    val A = Tecla.ALT
    val S = Tecla.SHIFT
    val grupos = listOf(
        "Navegação" to listOf(
            "Esc" to listOf(Tecla.ESC), "Tab" to listOf(Tecla.TAB),
            "↑" to listOf(Tecla.CIMA), "↓" to listOf(Tecla.BAIXO),
            "←" to listOf(Tecla.ESQUERDA), "→" to listOf(Tecla.DIREITA),
            "Home" to listOf(Tecla.HOME), "End" to listOf(Tecla.END),
            "PgUp" to listOf(Tecla.PAGE_UP), "PgDn" to listOf(Tecla.PAGE_DOWN),
            "Insert" to listOf(Tecla.INSERT), "Delete" to listOf(Tecla.DELETE),
            "Menu" to listOf(Tecla.MENU), "PrtSc" to listOf(Tecla.PRINT_SCREEN),
            "Caps Lock" to listOf(Tecla.CAPS_LOCK),
        ),
        "Funções" to (1..12).map { "F$it" to listOf(Tecla.f(it)) },
        "Atalhos" to listOf(
            "Ctrl+C" to listOf(C, 'c'.code), "Ctrl+V" to listOf(C, 'v'.code),
            "Ctrl+X" to listOf(C, 'x'.code), "Ctrl+Z" to listOf(C, 'z'.code),
            "Ctrl+A" to listOf(C, 'a'.code), "Ctrl+S" to listOf(C, 's'.code),
            "Ctrl+Shift+V" to listOf(C, S, 'v'.code),
            "Alt+Tab" to listOf(A, Tecla.TAB), "Alt+F4" to listOf(A, Tecla.f(4)),
            "Super" to listOf(Tecla.SUPER), "Ctrl+Alt+T" to listOf(C, A, 't'.code),
            "Ctrl+Alt+Del" to listOf(C, A, Tecla.DELETE),
        ),
        "Terminais (Ctrl+Alt+F1…F7)" to (1..7).map { "TTY$it" to listOf(C, A, Tecla.f(it)) },
    )
    Column(
        Modifier
            .fillMaxWidth()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 16.dp)
            .navigationBarsPadding(),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        for ((titulo, teclas) in grupos) {
            Text(titulo, style = MaterialTheme.typography.titleSmall)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                for ((rotulo, codigos) in teclas) {
                    OutlinedButton(onClick = { aoTecla(codigos) }) { Text(rotulo) }
                }
            }
        }
        Spacer(Modifier.height(12.dp))
    }
}
