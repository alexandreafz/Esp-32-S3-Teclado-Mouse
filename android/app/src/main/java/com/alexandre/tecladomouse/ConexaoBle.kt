// Esp-32-S3-Teclado-Mouse — app Android
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

package com.alexandre.tecladomouse

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import androidx.core.content.ContextCompat
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update

/**
 * Conexão Bluetooth LE com a placa. Tudo roda na thread principal: os callbacks do GATT
 * chegam em outra thread e são repassados para cá, então não há concorrência.
 */
@SuppressLint("MissingPermission")  // as permissões são conferidas em temPermissoes()
class ConexaoBle(private val contexto: Context) {

    enum class Status { SEM_PERMISSAO, BLUETOOTH_DESLIGADO, SEM_PLACA, PAREANDO, CONECTANDO, CONECTADO, DESCONECTADO }

    data class Estado(
        val status: Status = Status.SEM_PLACA,
        val nomePlaca: String? = null,
        val layoutAbnt2: Boolean = false,
    )

    data class PlacaEncontrada(val nome: String, val endereco: String, val rssi: Int)

    /** Colagem em andamento: caracteres já digitados pela placa e total. */
    data class Colagem(val digitados: Int, val total: Int)

    private val _estado = MutableStateFlow(Estado())
    val estado: StateFlow<Estado> = _estado

    private val _encontradas = MutableStateFlow<List<PlacaEncontrada>>(emptyList())
    val encontradas: StateFlow<List<PlacaEncontrada>> = _encontradas

    private val _procurando = MutableStateFlow(false)
    val procurando: StateFlow<Boolean> = _procurando

    private val _colagem = MutableStateFlow<Colagem?>(null)
    val colagem: StateFlow<Colagem?> = _colagem

    private val _avisos = MutableSharedFlow<String>(extraBufferCapacity = 8)
    val avisos: SharedFlow<String> = _avisos

    private val main = Handler(Looper.getMainLooper())
    private val prefs = contexto.getSharedPreferences("conexao", Context.MODE_PRIVATE)
    private val adaptador: BluetoothAdapter?
        get() = contexto.getSystemService(BluetoothManager::class.java)?.adapter

    private var gatt: BluetoothGatt? = null
    private var carComando: BluetoothGattCharacteristic? = null
    private var carEstado: BluetoothGattCharacteristic? = null
    private var mtu = 23
    private var ativo = false
    private var falhasSeguidas = 0
    private var seq = 0

    // ---------- Fila de operações GATT (o Android só aceita uma por vez) ----------
    private sealed class Op {
        class Escrita(val dados: ByteArray, val semResposta: Boolean, val daColagem: Boolean = false) : Op()
        class Descritor(val descritor: BluetoothGattDescriptor, val valor: ByteArray) : Op()
    }

    private val fila = ArrayDeque<Op>()
    private var ocupado = false
    private val prazoOp = Runnable { aoTerminarOp() }

    // Movimento do mouse ainda não enviado (somado até a fila ficar livre)
    private var movX = 0f
    private var movY = 0f

    // Colagem: pedaços, quantos caracteres tem cada um, e os enviados sem confirmação
    private var pedacos: List<ByteArray> = emptyList()
    private var proximoPedaco = 0
    private val semConfirmacao = HashMap<Int, Int>()  // seq -> caracteres
    private var falhasColagem = 0

    private val conectado get() = _estado.value.status == Status.CONECTADO

    // ---------- Ciclo de vida ----------
    private val receptor = object : BroadcastReceiver() {
        override fun onReceive(c: Context, intent: Intent) {
            when (intent.action) {
                BluetoothAdapter.ACTION_STATE_CHANGED -> {
                    val s = intent.getIntExtra(BluetoothAdapter.EXTRA_STATE, BluetoothAdapter.ERROR)
                    if (s == BluetoothAdapter.STATE_OFF) {
                        fecharGatt()
                        mudarStatus(Status.BLUETOOTH_DESLIGADO)
                    } else if (s == BluetoothAdapter.STATE_ON && ativo) {
                        conectar()
                    }
                }
                BluetoothDevice.ACTION_BOND_STATE_CHANGED -> aoMudarPareamento(intent)
            }
        }
    }

    init {
        val filtro = IntentFilter().apply {
            addAction(BluetoothAdapter.ACTION_STATE_CHANGED)
            addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
        }
        ContextCompat.registerReceiver(contexto, receptor, filtro, ContextCompat.RECEIVER_EXPORTED)
        _estado.update { it.copy(nomePlaca = prefs.getString("nome", null)) }
    }

    fun temPermissoes(): Boolean {
        val lista = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
            listOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        else listOf(Manifest.permission.ACCESS_FINE_LOCATION)
        return lista.all {
            ContextCompat.checkSelfPermission(contexto, it) == PackageManager.PERMISSION_GRANTED
        }
    }

    /** Começa a manter a conexão com a placa salva (chamado quando há permissão). */
    fun iniciar() {
        ativo = true
        conectar()
    }

    fun fechar() {
        ativo = false
        pararProcura()
        fecharGatt()
        main.removeCallbacksAndMessages(null)
        runCatching { contexto.unregisterReceiver(receptor) }
    }

    // ---------- Procura e escolha da placa ----------
    private val callbackProcura = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val nome = result.scanRecord?.deviceName ?: result.device.name ?: "Placa sem nome"
            val placa = PlacaEncontrada(nome, result.device.address, result.rssi)
            _encontradas.update { lista -> lista.filter { it.endereco != placa.endereco } + placa }
        }

        override fun onScanFailed(errorCode: Int) {
            _procurando.value = false
            avisar("Não foi possível procurar (erro $errorCode)")
        }
    }

    fun procurar() {
        if (!temPermissoes()) return mudarStatus(Status.SEM_PERMISSAO)
        val scanner = adaptador?.takeIf { it.isEnabled }?.bluetoothLeScanner
            ?: return mudarStatus(Status.BLUETOOTH_DESLIGADO)
        pararProcura()
        _encontradas.value = emptyList()
        val filtros = listOf(ScanFilter.Builder().setServiceUuid(ParcelUuid(BleProtocolo.SERVICO)).build())
        val config = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        scanner.startScan(filtros, config, callbackProcura)
        _procurando.value = true
        main.postDelayed({ pararProcura() }, 15_000)
    }

    fun pararProcura() {
        if (!_procurando.value) return
        _procurando.value = false
        runCatching { adaptador?.bluetoothLeScanner?.stopScan(callbackProcura) }
    }

    fun escolher(placa: PlacaEncontrada) {
        pararProcura()
        prefs.edit().putString("endereco", placa.endereco).putString("nome", placa.nome).apply()
        _estado.update { it.copy(nomePlaca = placa.nome) }
        falhasSeguidas = 0
        conectar()
    }

    /** Desfaz o pareamento com a placa salva, no celular e no app. */
    fun esquecer() {
        val endereco = prefs.getString("endereco", null)
        prefs.edit().clear().apply()
        fecharGatt()
        _estado.update { it.copy(nomePlaca = null) }
        mudarStatus(Status.SEM_PLACA)
        if (endereco != null) {
            val dispositivo = adaptador?.getRemoteDevice(endereco) ?: return
            // removeBond não é pública, mas existe em todos os Android; se falhar, o usuário
            // pode desparear nas configurações do Bluetooth.
            val ok = runCatching { dispositivo.javaClass.getMethod("removeBond").invoke(dispositivo) as Boolean }
                .getOrDefault(false)
            if (!ok) avisar("Desfaça o pareamento também nas configurações do Bluetooth do celular")
        }
    }

    // ---------- Conexão ----------
    fun conectar() {
        main.removeCallbacks(reconectar)
        if (!ativo) return
        if (!temPermissoes()) return mudarStatus(Status.SEM_PERMISSAO)
        val adaptador = adaptador
        if (adaptador == null || !adaptador.isEnabled) return mudarStatus(Status.BLUETOOTH_DESLIGADO)
        val endereco = prefs.getString("endereco", null) ?: return mudarStatus(Status.SEM_PLACA)
        val dispositivo = adaptador.getRemoteDevice(endereco)

        fecharGatt()
        if (dispositivo.bondState != BluetoothDevice.BOND_BONDED) {
            // O Android abre a janela pedindo o PIN; quando terminar, aoMudarPareamento conecta.
            mudarStatus(Status.PAREANDO)
            if (dispositivo.bondState == BluetoothDevice.BOND_NONE && !dispositivo.createBond()) {
                avisar("Não foi possível iniciar o pareamento")
                agendarReconexao()
            }
            return
        }
        mudarStatus(Status.CONECTANDO)
        gatt = dispositivo.connectGatt(contexto, false, callbackGatt, BluetoothDevice.TRANSPORT_LE)
    }

    private val reconectar = Runnable { conectar() }

    private fun agendarReconexao() {
        if (!ativo) return
        main.removeCallbacks(reconectar)
        main.postDelayed(reconectar, if (falhasSeguidas < 5) 2_000 else 6_000)
    }

    private fun aoMudarPareamento(intent: Intent) {
        val dispositivo: BluetoothDevice? = if (Build.VERSION.SDK_INT >= 33)
            intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java)
        else @Suppress("DEPRECATION") intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE)
        if (dispositivo?.address != prefs.getString("endereco", null)) return
        val novo = intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.ERROR)
        val anterior = intent.getIntExtra(BluetoothDevice.EXTRA_PREVIOUS_BOND_STATE, BluetoothDevice.ERROR)
        if (_estado.value.status != Status.PAREANDO) return
        when {
            novo == BluetoothDevice.BOND_BONDED -> main.postDelayed({ conectar() }, 500)
            novo == BluetoothDevice.BOND_NONE && anterior == BluetoothDevice.BOND_BONDING -> {
                mudarStatus(Status.DESCONECTADO)
                avisar("Pareamento recusado. Aperte o botão BOOT da placa (LED azul piscando) e digite o PIN em até 60 s.")
                // Não tenta de novo sozinho: o usuário toca em Conectar quando a placa estiver pronta.
            }
        }
    }

    private fun fecharGatt() {
        main.removeCallbacks(prazoOp)
        gatt?.let { runCatching { it.disconnect(); it.close() } }
        gatt = null
        carComando = null
        carEstado = null
        fila.clear()
        ocupado = false
        movX = 0f
        movY = 0f
        interromperColagem()
    }

    private val callbackGatt = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, novoEstado: Int) {
            main.post {
                if (g != gatt) return@post
                if (novoEstado == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                    g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH)  // mouse fluido
                    g.discoverServices()
                } else {
                    aoDesconectar()
                }
            }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            main.post {
                if (g != gatt) return@post
                val servico = g.getService(BleProtocolo.SERVICO)
                if (servico == null) {
                    avisar("Esse aparelho não é a placa do teclado")
                    return@post aoDesconectar()
                }
                carComando = servico.getCharacteristic(BleProtocolo.COMANDO)
                carEstado = servico.getCharacteristic(BleProtocolo.ESTADO)
                if (!g.requestMtu(247)) ativarNotificacoes()
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, novoMtu: Int, status: Int) {
            main.post {
                if (g != gatt) return@post
                if (status == BluetoothGatt.GATT_SUCCESS) mtu = novoMtu
                ativarNotificacoes()
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            main.post {
                if (g != gatt) return@post
                if (status == BluetoothGatt.GATT_SUCCESS) {
                    falhasSeguidas = 0
                    mudarStatus(Status.CONECTADO)
                    enfileirar(BleProtocolo.estado(), semResposta = false)
                } else {
                    avisar("A placa recusou a conexão (erro $status)")
                }
                aoTerminarOp()
            }
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            main.post { if (g == gatt) aoTerminarOp() }
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, valor: ByteArray) {
            main.post { if (g == gatt) aoNotificar(valor) }
        }

        @Deprecated("Android 12 e anteriores")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            @Suppress("DEPRECATION") val valor = c.value?.copyOf() ?: return
            main.post { if (g == gatt) aoNotificar(valor) }
        }
    }

    private fun ativarNotificacoes() {
        val g = gatt ?: return
        val c = carEstado ?: return
        g.setCharacteristicNotification(c, true)
        val d = c.getDescriptor(BleProtocolo.CCCD) ?: return
        fila.addFirst(Op.Descritor(d, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE))
        enviarProxima()
    }

    private fun aoDesconectar() {
        val estavaConectado = conectado
        fecharGatt()
        if (!estavaConectado) falhasSeguidas++
        mudarStatus(Status.DESCONECTADO)
        if (falhasSeguidas == 3) {
            avisar("A placa não aceitou a conexão. Se ela foi apagada (BOOT por 5 s), toque em " +
                "Esquecer placa e pareie de novo.")
        }
        agendarReconexao()
    }

    // ---------- Envio ----------
    private fun escreverAgora(op: Op): Boolean {
        val g = gatt ?: return false
        return when (op) {
            is Op.Escrita -> {
                val c = carComando ?: return false
                val tipo = if (op.semResposta) BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                else BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
                if (Build.VERSION.SDK_INT >= 33) {
                    g.writeCharacteristic(c, op.dados, tipo) == BluetoothStatusCodes.SUCCESS
                } else {
                    @Suppress("DEPRECATION")
                    run { c.writeType = tipo; c.value = op.dados; g.writeCharacteristic(c) }
                }
            }
            is Op.Descritor -> {
                if (Build.VERSION.SDK_INT >= 33) {
                    g.writeDescriptor(op.descritor, op.valor) == BluetoothStatusCodes.SUCCESS
                } else {
                    @Suppress("DEPRECATION")
                    run { op.descritor.value = op.valor; g.writeDescriptor(op.descritor) }
                }
            }
        }
    }

    private fun enviarProxima() {
        if (ocupado || gatt == null) return
        if (fila.isEmpty()) adicionarMovimento()
        val op = fila.removeFirstOrNull() ?: return
        if (!escreverAgora(op)) {
            // Pilha do Bluetooth ocupada: tenta de novo daqui a pouco, na mesma ordem.
            fila.addFirst(op)
            main.postDelayed({ enviarProxima() }, 15)
            return
        }
        ocupado = true
        main.postDelayed(prazoOp, 3_000)  // se o callback não vier, não trava a fila
    }

    private fun aoTerminarOp() {
        main.removeCallbacks(prazoOp)
        ocupado = false
        enviarProxima()
    }

    private fun enfileirar(dados: ByteArray, semResposta: Boolean, daColagem: Boolean = false) {
        if (!conectado) return
        while (adicionarMovimento()) Unit  // mantém a ordem: o movimento anterior vai antes
        fila.addLast(Op.Escrita(dados, semResposta, daColagem))
        enviarProxima()
    }

    /** Põe na fila o movimento acumulado (até 127 por mensagem). Retorna false se não havia. */
    private fun adicionarMovimento(): Boolean {
        val x = movX.toInt().coerceIn(-127, 127)
        val y = movY.toInt().coerceIn(-127, 127)
        if (x == 0 && y == 0) return false
        movX -= x
        movY -= y
        fila.addLast(Op.Escrita(BleProtocolo.mover(x, y), semResposta = true))
        return true
    }

    private val maxTexto: Int
        get() = minOf(mtu - 3, BleProtocolo.MAX_MENSAGEM) - 3

    private fun proximoSeq(): Int {
        seq = (seq + 1) and 0xFFFF
        return seq
    }

    // ---------- Comandos ----------
    fun mover(dx: Float, dy: Float) {
        if (!conectado) return
        movX += dx
        movY += dy
        enviarProxima()
    }

    fun rolar(vertical: Int) = enfileirar(BleProtocolo.rolar(vertical, 0), semResposta = true)

    fun botao(botoes: Int, acao: Int) = enfileirar(BleProtocolo.botao(botoes, acao), semResposta = false)

    fun digitar(texto: String) {
        if (texto.isEmpty()) return
        for (p in BleProtocolo.dividirUtf8(texto, maxTexto)) {
            enfileirar(BleProtocolo.texto(proximoSeq(), p), semResposta = false)
        }
    }

    fun teclas(vararg codigos: Int) = teclas(codigos.toList())

    fun teclas(codigos: List<Int>) = enfileirar(BleProtocolo.teclas(codigos), semResposta = false)

    fun trocarLayout(abnt2: Boolean) = enfileirar(BleProtocolo.layout(abnt2), semResposta = false)

    // ---------- Colagem ----------
    fun colar(texto: String) {
        if (!conectado || _colagem.value != null || texto.isEmpty()) return
        pedacos = BleProtocolo.dividirUtf8(texto, maxTexto)
        proximoPedaco = 0
        semConfirmacao.clear()
        falhasColagem = 0
        _colagem.value = Colagem(0, texto.codePointCount(0, texto.length))
        enviarPedacos()
    }

    /** Mantém dois pedaços na placa: um sendo digitado e o próximo esperando. */
    private fun enviarPedacos() {
        while (semConfirmacao.size < 2 && proximoPedaco < pedacos.size) {
            val p = pedacos[proximoPedaco++]
            val s = proximoSeq()
            semConfirmacao[s] = String(p, Charsets.UTF_8).let { it.codePointCount(0, it.length) }
            enfileirar(BleProtocolo.texto(s, p), semResposta = false, daColagem = true)
        }
        val atual = _colagem.value ?: return
        if (semConfirmacao.isEmpty() && proximoPedaco >= pedacos.size) {
            _colagem.value = null
            pedacos = emptyList()
            avisar(
                if (falhasColagem == 0) "Colado: ${atual.total} caractere(s)"
                else "Colado, mas $falhasColagem caractere(s) não puderam ser digitados. Confira o layout (US/BR)."
            )
        }
    }

    fun cancelarColagem() {
        if (_colagem.value == null) return
        interromperColagem()
        fila.removeAll { it is Op.Escrita && it.daColagem }
        enfileirar(BleProtocolo.cancelar(), semResposta = false)
        avisar("Colagem cancelada")
    }

    private fun interromperColagem() {
        if (_colagem.value != null) {
            _colagem.value = null
            if (gatt == null) avisar("Colagem interrompida: a conexão caiu")
        }
        pedacos = emptyList()
        proximoPedaco = 0
        semConfirmacao.clear()
    }

    // ---------- Respostas da placa ----------
    private fun aoNotificar(v: ByteArray) {
        if (v.isEmpty()) return
        fun u8(i: Int) = v[i].toInt() and 0xFF
        when (u8(0)) {
            BleProtocolo.RESP_TEXTO -> if (v.size >= 5) {
                val s = u8(1) or (u8(2) shl 8)
                val falhas = u8(3) or (u8(4) shl 8)
                val caracteres = semConfirmacao.remove(s)
                if (caracteres != null) {
                    falhasColagem += falhas
                    _colagem.update { it?.copy(digitados = minOf(it.total, it.digitados + caracteres)) }
                    enviarPedacos()
                } else if (falhas > 0) {
                    avisar("$falhas caractere(s) não digitado(s). Confira o layout (US/BR).")
                }
            }
            BleProtocolo.RESP_ESTADO -> if (v.size >= 3) {
                _estado.update { it.copy(layoutAbnt2 = u8(1) != 0) }
                if (u8(2) != BleProtocolo.VERSAO) {
                    avisar("O firmware da placa é de outra versão: atualize o firmware ou o app")
                }
            }
        }
    }

    private fun mudarStatus(s: Status) = _estado.update { it.copy(status = s) }

    private fun avisar(texto: String) {
        _avisos.tryEmit(texto)
    }
}
