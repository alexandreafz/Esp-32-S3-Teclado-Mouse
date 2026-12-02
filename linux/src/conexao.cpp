// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#include "conexao.h"

#include "bluez.h"
#include "protocolo.h"

#include <QLowEnergyDescriptor>
#include <QUuid>
#include <cerrno>
#include <cmath>
#include <unistd.h>

using namespace Protocolo;

Conexao::Conexao(QObject *pai) : QObject(pai) {
    m_procura = new QBluetoothDeviceDiscoveryAgent(this);
    m_procura->setLowEnergyDiscoveryTimeout(15000);
    auto aoVer = [this](const QBluetoothDeviceInfo &info) {
        if (!info.serviceUuids().contains(SERVICO)) return;
        m_vistas.insert(info.address().toString(), info);
        emit placaEncontrada(info);
    };
    connect(m_procura, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this, aoVer);
    connect(m_procura, &QBluetoothDeviceDiscoveryAgent::deviceUpdated, this,
            [aoVer](const QBluetoothDeviceInfo &info, QBluetoothDeviceInfo::Fields) { aoVer(info); });
    connect(m_procura, &QBluetoothDeviceDiscoveryAgent::finished, this, &Conexao::procuraTerminou);
    connect(m_procura, &QBluetoothDeviceDiscoveryAgent::canceled, this, &Conexao::procuraTerminou);
    connect(m_procura, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this, [this] {
        emit aviso(tr("Não foi possível procurar: %1").arg(m_procura->errorString()));
        emit procuraTerminou();
    });

    connect(&m_local, &QBluetoothLocalDevice::hostModeStateChanged, this,
            [this](QBluetoothLocalDevice::HostMode modo) {
                if (modo == QBluetoothLocalDevice::HostPoweredOff) {
                    fecharGatt();
                    mudarStatus(Status::BluetoothDesligado);
                } else if (m_status == Status::BluetoothDesligado) {
                    conectar();
                }
            });

    m_reconectar.setSingleShot(true);
    connect(&m_reconectar, &QTimer::timeout, this, &Conexao::conectar);

    m_ritmoMouse.setInterval(8);  // até 125 movimentos por segundo
    connect(&m_ritmoMouse, &QTimer::timeout, this, [this] {
        despachar();
        enviarMovimento();
    });
    m_ritmoMouse.start();
    m_ultimoMovimento.start();
}

Conexao::~Conexao() {
    m_ativo = false;
    fecharGatt();
}

QString Conexao::nomePlaca() const {
    return m_ajustes.value(QStringLiteral("placa/nome")).toString();
}

bool Conexao::temPlaca() const {
    return !m_ajustes.value(QStringLiteral("placa/endereco")).toString().isEmpty();
}

void Conexao::mudarStatus(Status s) {
    if (m_status == s) return;
    m_status = s;
    emit statusMudou(s);
}

// ============ Ciclo de vida ============
void Conexao::iniciar() {
    m_ativo = true;
    conectar();
}

void Conexao::ligarBluetooth() {
    m_local.powerOn();
}

void Conexao::procurar() {
    if (m_local.hostMode() == QBluetoothLocalDevice::HostPoweredOff) {
        mudarStatus(Status::BluetoothDesligado);
        emit procuraTerminou();
        return;
    }
    pararProcura();
    m_vistas.clear();
    m_procura->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

void Conexao::pararProcura() {
    if (m_procura->isActive()) m_procura->stop();
}

void Conexao::escolher(const QBluetoothDeviceInfo &placa) {
    pararProcura();
    m_ajustes.setValue(QStringLiteral("placa/endereco"), placa.address().toString());
    m_ajustes.setValue(QStringLiteral("placa/nome"), placa.name());
    m_falhasSeguidas = 0;
    conectar();
}

void Conexao::esquecer() {
    const QString endereco = m_ajustes.value(QStringLiteral("placa/endereco")).toString();
    m_ajustes.remove(QStringLiteral("placa"));
    m_reconectar.stop();
    fecharGatt();
    if (!endereco.isEmpty() && !Bluez::remover(QBluetoothAddress(endereco)))
        emit aviso(tr("Remova a placa também nas configurações de Bluetooth do sistema."));
    mudarStatus(Status::SemPlaca);
}

// ============ Conexão ============
void Conexao::desconectar() {
    m_ativo = false;
    m_reconectar.stop();
    fecharGatt();
    mudarStatus(Status::Parado);
}

void Conexao::conectar() {
    m_reconectar.stop();
    m_ativo = true;
    if (m_local.hostMode() == QBluetoothLocalDevice::HostPoweredOff)
        return mudarStatus(Status::BluetoothDesligado);
    const QString endereco = m_ajustes.value(QStringLiteral("placa/endereco")).toString();
    if (endereco.isEmpty()) return mudarStatus(Status::SemPlaca);

    const QBluetoothAddress addr(endereco);
    if (Bluez::pareado(addr)) return conectarGatt();

    // Ainda não pareado: o BlueZ chama o nosso agente, que pede o PIN numa janela.
    fecharGatt();
    mudarStatus(Status::Pareando);
    Bluez::parear(addr, this, [this, addr](bool ok, const QString &erro) {
        if (ok) {
            Bluez::confiar(addr);  // reconecta sem pedir autorização de novo
            conectarGatt();
            return;
        }
        mudarStatus(Status::Desconectado);
        emit aviso(tr("Pareamento recusado. Aperte o botão BOOT da placa (LED azul piscando) e "
                      "digite o PIN em até 60 s.\n(%1)").arg(erro));
    });
}

void Conexao::conectarGatt() {
    fecharGatt();
    mudarStatus(Status::Conectando);
    const QString endereco = m_ajustes.value(QStringLiteral("placa/endereco")).toString();
    QBluetoothDeviceInfo info = m_vistas.value(
        endereco, QBluetoothDeviceInfo(QBluetoothAddress(endereco), nomePlaca(), 0));
    info.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);

    m_controle = QLowEnergyController::createCentral(info, this);
    connect(m_controle, &QLowEnergyController::connected, m_controle,
            &QLowEnergyController::discoverServices);
    connect(m_controle, &QLowEnergyController::disconnected, this, &Conexao::aoDesconectar);
    connect(m_controle, &QLowEnergyController::errorOccurred, this, [this] {
        if (m_controle && m_controle->state() == QLowEnergyController::UnconnectedState)
            aoDesconectar();
    });
    connect(m_controle, &QLowEnergyController::discoveryFinished, this, [this] {
        m_servico = m_controle->createServiceObject(SERVICO, this);
        if (!m_servico) {
            emit aviso(tr("Esse aparelho não é a placa do teclado e mouse."));
            m_controle->disconnectFromDevice();
            return;
        }
        connect(m_servico, &QLowEnergyService::stateChanged, this, &Conexao::aoServicoMudar);
        connect(m_servico, &QLowEnergyService::characteristicChanged, this,
                [this](const QLowEnergyCharacteristic &, const QByteArray &v) { aoNotificar(v); });
        connect(m_servico, &QLowEnergyService::descriptorWritten, this, [this] {
            m_falhasSeguidas = 0;
            abrirCanal();
            mudarStatus(Status::Conectado);
            enviar(estado());
        });
        connect(m_servico, &QLowEnergyService::errorOccurred, this,
                [this](QLowEnergyService::ServiceError e) {
                    if (e == QLowEnergyService::DescriptorWriteError)
                        emit aviso(tr("A placa recusou a conexão: este PC não está pareado com ela."));
                    else if (e == QLowEnergyService::CharacteristicWriteError)
                        emit aviso(tr("A placa recusou um comando."));
                });
        m_servico->discoverDetails();
    });
    m_controle->connectToDevice();
}

void Conexao::aoServicoMudar(QLowEnergyService::ServiceState estado) {
    if (estado != QLowEnergyService::RemoteServiceDiscovered) return;
    m_carComando = m_servico->characteristic(COMANDO);
    QLowEnergyCharacteristic carEstado = m_servico->characteristic(ESTADO);
    QLowEnergyDescriptor cccd =
        carEstado.descriptor(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    if (!m_carComando.isValid() || !cccd.isValid()) {
        emit aviso(tr("A placa respondeu de um jeito inesperado: o firmware é desta versão?"));
        m_controle->disconnectFromDevice();
        return;
    }
    // Liga as notificações; quando a escrita terminar (descriptorWritten), está conectado.
    m_servico->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
}

void Conexao::fecharGatt() {
    encerrarColagem(true);
    fecharCanal();
    m_movX = m_movY = 0;
    m_carComando = {};
    if (m_servico) {
        m_servico->disconnect(this);
        m_servico->deleteLater();
        m_servico = nullptr;
    }
    if (m_controle) {
        m_controle->disconnect(this);
        m_controle->disconnectFromDevice();
        m_controle->deleteLater();
        m_controle = nullptr;
    }
}

void Conexao::aoDesconectar() {
    const bool estava = m_status == Status::Conectado;
    fecharGatt();
    if (!estava) m_falhasSeguidas++;
    mudarStatus(Status::Desconectado);
    if (m_falhasSeguidas == 3) {
        emit aviso(tr("A placa não aceitou a conexão. Se ela foi apagada (BOOT por 5 s), "
                      "use Esquecer placa e pareie de novo."));
    }
    if (m_ativo) m_reconectar.start(m_falhasSeguidas < 5 ? 3000 : 8000);
}

// ============ Envio ============
void Conexao::enviar(const QByteArray &dados, bool comResposta) {
    if (m_status != Status::Conectado || !m_servico || !m_carComando.isValid()) return;
    if (comResposta) enviarMovimento();  // o movimento anterior vai antes, na ordem
    if (m_fd >= 0) {
        m_fila.append(dados);
        despachar();
        return;
    }
    m_servico->writeCharacteristic(m_carComando, dados,
                                   comResposta ? QLowEnergyService::WriteWithResponse
                                               : QLowEnergyService::WriteWithoutResponse);
}

void Conexao::enviarMovimento() {
    if (m_fd >= 0) {
        if (!m_fila.isEmpty()) return;  // canal cheio: o movimento continua somando
    } else if (m_ultimoMovimento.elapsed() < 30) {
        return;  // pelo D-Bus cada escrita é lenta: espaça para não acumular atraso
    }
    m_ultimoMovimento.restart();
    const int x = std::clamp(int(m_movX), -127, 127);
    const int y = std::clamp(int(m_movY), -127, 127);
    if (x == 0 && y == 0) return;
    m_movX -= x;
    m_movY -= y;
    enviar(Protocolo::mover(x, y), false);
}

void Conexao::abrirCanal() {
    fecharCanal();
    const QBluetoothAddress addr(m_ajustes.value(QStringLiteral("placa/endereco")).toString());
    int mtu = 23;
    m_fd = Bluez::adquirirEscrita(addr, COMANDO.toString(QUuid::WithoutBraces).toLower(), &mtu);
    m_mtuFd = std::max(23, mtu);
    if (m_fd < 0) qWarning("Canal direto indisponível: usando o D-Bus (o mouse fica mais lento)");
}

void Conexao::fecharCanal() {
    if (m_fd >= 0) ::close(m_fd);
    m_fd = -1;
    m_fila.clear();
}

void Conexao::despachar() {
    while (m_fd >= 0 && !m_fila.isEmpty()) {
        const QByteArray &d = m_fila.first();
        if (::write(m_fd, d.constData(), size_t(d.size())) >= 0) {
            m_fila.removeFirst();
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return;  // tenta no próximo ciclo
        // O canal fechou: o resto vai pelo D-Bus.
        QList<QByteArray> resto = m_fila;
        fecharCanal();
        if (m_servico && m_carComando.isValid())
            for (const QByteArray &r : resto)
                m_servico->writeCharacteristic(m_carComando, r, QLowEnergyService::WriteWithResponse);
    }
}

int Conexao::maxTexto() const {
    if (m_fd >= 0) return std::min(m_mtuFd - 3, MAX_MENSAGEM) - 3;
    int mtu = m_controle ? m_controle->mtu() : 23;
    if (mtu < 23) mtu = 23;
    return std::min(mtu - 3, MAX_MENSAGEM) - 3;
}

quint16 Conexao::proximoSeq() {
    return ++m_seq;
}

// ============ Comandos ============
void Conexao::mover(double dx, double dy) {
    if (m_status != Status::Conectado) return;
    m_movX += dx;
    m_movY += dy;
}

void Conexao::rolar(int vertical, int horizontal) {
    enviar(Protocolo::rolar(vertical, horizontal), false);
}

void Conexao::botao(int botoes, int acao) {
    enviar(Protocolo::botao(botoes, acao));
}

void Conexao::digitar(const QString &t) {
    if (t.isEmpty()) return;
    for (const QByteArray &p : dividirUtf8(t, maxTexto())) enviar(Protocolo::texto(proximoSeq(), p));
}

void Conexao::teclas(const QList<int> &codigos) {
    enviar(Protocolo::teclas(codigos));
}

void Conexao::trocarLayout(bool abnt2) {
    enviar(Protocolo::layout(abnt2));
}

// ============ Colagem ============
void Conexao::colar(const QString &t) {
    if (m_status != Status::Conectado || colando() || t.isEmpty()) return;
    m_pedacos = dividirUtf8(t, maxTexto());
    m_proximoPedaco = 0;
    m_semConfirmacao.clear();
    m_falhasColagem = 0;
    m_colagemDigitados = 0;
    m_colagemTotal = t.toUcs4().size();
    emit colagemProgresso(0, m_colagemTotal);
    enviarPedacos();
}

// Mantém dois pedaços na placa: um sendo digitado e o próximo esperando.
void Conexao::enviarPedacos() {
    while (m_semConfirmacao.size() < 2 && m_proximoPedaco < m_pedacos.size()) {
        const QByteArray &p = m_pedacos.at(m_proximoPedaco++);
        const quint16 s = proximoSeq();
        m_semConfirmacao.insert(s, QString::fromUtf8(p).toUcs4().size());
        enviar(Protocolo::texto(s, p));
    }
    if (colando() && m_semConfirmacao.isEmpty() && m_proximoPedaco >= m_pedacos.size()) {
        const int total = m_colagemTotal;
        const int falhas = m_falhasColagem;
        encerrarColagem(false);
        emit aviso(falhas == 0 ? tr("Colado: %1 caractere(s)").arg(total)
                               : tr("Colado, mas %1 caractere(s) não puderam ser digitados. "
                                    "Confira o layout (US/BR).").arg(falhas));
    }
}

void Conexao::cancelarColagem() {
    if (!colando()) return;
    encerrarColagem(false);
    enviar(Protocolo::cancelar());
    emit aviso(tr("Colagem cancelada"));
}

void Conexao::encerrarColagem(bool avisar) {
    const bool estava = colando();
    m_pedacos.clear();
    m_proximoPedaco = 0;
    m_semConfirmacao.clear();
    m_colagemTotal = 0;
    m_colagemDigitados = 0;
    if (estava) {
        if (avisar) emit aviso(tr("Colagem interrompida: a conexão caiu"));
        emit colagemTerminou();
    }
}

// ============ Respostas da placa ============
void Conexao::aoNotificar(const QByteArray &v) {
    if (v.isEmpty()) return;
    auto u8 = [&v](int i) { return int(quint8(v.at(i))); };
    switch (u8(0)) {
    case RESP_TEXTO: {
        if (v.size() < 5) return;
        const quint16 s = quint16(u8(1) | (u8(2) << 8));
        const int falhas = u8(3) | (u8(4) << 8);
        auto it = m_semConfirmacao.find(s);
        if (it != m_semConfirmacao.end()) {
            m_falhasColagem += falhas;
            m_colagemDigitados = std::min(m_colagemTotal, m_colagemDigitados + it.value());
            m_semConfirmacao.erase(it);
            emit colagemProgresso(m_colagemDigitados, m_colagemTotal);
            enviarPedacos();
        } else if (falhas > 0) {
            emit aviso(tr("%1 caractere(s) não digitado(s). Confira o layout (US/BR).").arg(falhas));
        }
        break;
    }
    case RESP_ESTADO:
        if (v.size() < 3) return;
        m_layoutAbnt2 = u8(1) != 0;
        emit layoutMudou(m_layoutAbnt2);
        if (u8(2) != VERSAO)
            emit aviso(tr("O firmware da placa é de outra versão: atualize o firmware ou o app."));
        break;
    default:
        break;
    }
}
