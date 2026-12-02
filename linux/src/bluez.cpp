// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#include "bluez.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QDBusVariant>
#include <QRegularExpression>

#include <fcntl.h>
#include <unistd.h>

namespace {
const QString SERVICO_BLUEZ = QStringLiteral("org.bluez");
const QString CAMINHO_AGENTE = QStringLiteral("/esp32teclado/agente");
const QString IF_DISPOSITIVO = QStringLiteral("org.bluez.Device1");
const QString IF_PROPRIEDADES = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusConnection barramento() { return QDBusConnection::systemBus(); }

QVariant propriedade(const QString &caminho, const QString &nome,
                     const QString &interface = IF_DISPOSITIVO) {
    QDBusMessage m = QDBusMessage::createMethodCall(SERVICO_BLUEZ, caminho, IF_PROPRIEDADES,
                                                    QStringLiteral("Get"));
    m << interface << nome;
    QDBusReply<QDBusVariant> r = barramento().call(m, QDBus::Block, 3000);
    return r.isValid() ? r.value().variant() : QVariant();
}
/** Nomes dos nós filhos de um objeto do BlueZ (ex.: service000a, char000b). */
QStringList filhos(const QString &caminho) {
    QDBusMessage m = QDBusMessage::createMethodCall(SERVICO_BLUEZ, caminho,
                                                    QStringLiteral("org.freedesktop.DBus.Introspectable"),
                                                    QStringLiteral("Introspect"));
    QDBusReply<QString> r = barramento().call(m, QDBus::Block, 3000);
    QStringList nomes;
    if (!r.isValid()) return nomes;
    static const QRegularExpression no(QStringLiteral("<node name=\"([^\"]+)\""));
    for (auto it = no.globalMatch(r.value()); it.hasNext();) nomes << it.next().captured(1);
    return nomes;
}
}  // namespace

// ============ Agente ============
AgenteBluez::AgenteBluez(QObject *pai) : QObject(pai) {}

bool AgenteBluez::registrar() {
    if (!barramento().registerObject(CAMINHO_AGENTE, this, QDBusConnection::ExportAllSlots))
        return false;
    QDBusInterface gerente(SERVICO_BLUEZ, QStringLiteral("/org/bluez"),
                           QStringLiteral("org.bluez.AgentManager1"), barramento());
    // "KeyboardOnly": este PC só digita o PIN que a placa conhece.
    QDBusReply<void> r = gerente.call(QStringLiteral("RegisterAgent"),
                                      QVariant::fromValue(QDBusObjectPath(CAMINHO_AGENTE)),
                                      QStringLiteral("KeyboardOnly"));
    return r.isValid();
}

void AgenteBluez::responderPin(bool ok, quint32 pin) {
    if (!m_esperando) return;
    m_esperando = false;
    barramento().send(ok ? m_pedido.createReply(QVariant::fromValue(pin))
                         : m_pedido.createErrorReply(QStringLiteral("org.bluez.Error.Canceled"),
                                                     QStringLiteral("Cancelado pelo usuário")));
}

void AgenteBluez::Release() {}

QString AgenteBluez::RequestPinCode(const QDBusObjectPath &) {
    sendErrorReply(QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Só PIN numérico"));
    return {};
}

void AgenteBluez::DisplayPinCode(const QDBusObjectPath &, const QString &) {}

quint32 AgenteBluez::RequestPasskey(const QDBusObjectPath &) {
    // Responde depois, quando o usuário digitar o PIN na janela.
    setDelayedReply(true);
    m_pedido = message();
    m_esperando = true;
    emit pinPedido();
    return 0;
}

void AgenteBluez::DisplayPasskey(const QDBusObjectPath &, quint32, quint16) {}

// A placa só pareia com PIN digitado; qualquer outro tipo de pareamento é recusado.
void AgenteBluez::RequestConfirmation(const QDBusObjectPath &, quint32) {
    sendErrorReply(QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Recusado"));
}

void AgenteBluez::RequestAuthorization(const QDBusObjectPath &) {
    sendErrorReply(QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Recusado"));
}

void AgenteBluez::AuthorizeService(const QDBusObjectPath &, const QString &) {}

void AgenteBluez::Cancel() {
    if (!m_esperando) return;
    m_esperando = false;
    emit pinCancelado();
}

// ============ Operações ============
namespace Bluez {

QString caminhoDispositivo(const QBluetoothAddress &endereco) {
    const QString sufixo = QStringLiteral("/dev_") + endereco.toString().replace(':', '_');
    for (int i = 0; i < 4; i++) {
        QString caminho = QStringLiteral("/org/bluez/hci%1").arg(i) + sufixo;
        if (propriedade(caminho, QStringLiteral("Address")).isValid()) return caminho;
    }
    return {};
}

bool pareado(const QBluetoothAddress &endereco) {
    QString c = caminhoDispositivo(endereco);
    return !c.isEmpty() && propriedade(c, QStringLiteral("Paired")).toBool();
}

void parear(const QBluetoothAddress &endereco, QObject *contexto,
            std::function<void(bool, QString)> aoTerminar) {
    QString c = caminhoDispositivo(endereco);
    if (c.isEmpty()) {
        aoTerminar(false, QStringLiteral("O Bluetooth do PC não encontrou a placa. Procure de novo."));
        return;
    }
    QDBusMessage m = QDBusMessage::createMethodCall(SERVICO_BLUEZ, c, IF_DISPOSITIVO,
                                                    QStringLiteral("Pair"));
    auto *espera = new QDBusPendingCallWatcher(barramento().asyncCall(m, 90000), contexto);
    QObject::connect(espera, &QDBusPendingCallWatcher::finished, contexto,
                     [espera, aoTerminar](QDBusPendingCallWatcher *) {
                         QDBusPendingReply<> r = *espera;
                         espera->deleteLater();
                         if (r.isError() && r.error().name() != QStringLiteral("org.bluez.Error.AlreadyExists"))
                             aoTerminar(false, r.error().name() + QStringLiteral(": ") + r.error().message());
                         else
                             aoTerminar(true, {});
                     });
}

void confiar(const QBluetoothAddress &endereco) {
    QString c = caminhoDispositivo(endereco);
    if (c.isEmpty()) return;
    QDBusMessage m = QDBusMessage::createMethodCall(SERVICO_BLUEZ, c, IF_PROPRIEDADES,
                                                    QStringLiteral("Set"));
    m << IF_DISPOSITIVO << QStringLiteral("Trusted") << QVariant::fromValue(QDBusVariant(true));
    barramento().call(m, QDBus::Block, 3000);
}

bool remover(const QBluetoothAddress &endereco) {
    QString c = caminhoDispositivo(endereco);
    if (c.isEmpty()) return true;
    QString adaptador = c.left(c.indexOf(QStringLiteral("/dev_")));
    QDBusInterface a(SERVICO_BLUEZ, adaptador, QStringLiteral("org.bluez.Adapter1"), barramento());
    QDBusReply<void> r = a.call(QStringLiteral("RemoveDevice"), QVariant::fromValue(QDBusObjectPath(c)));
    return r.isValid();
}

int adquirirEscrita(const QBluetoothAddress &endereco, const QString &uuid, int *mtu) {
    const QString dispositivo = caminhoDispositivo(endereco);
    if (dispositivo.isEmpty()) return -1;
    const QString IF_CARACTERISTICA = QStringLiteral("org.bluez.GattCharacteristic1");
    for (const QString &s : filhos(dispositivo)) {
        if (!s.startsWith(QStringLiteral("service"))) continue;
        for (const QString &c : filhos(dispositivo + '/' + s)) {
            if (!c.startsWith(QStringLiteral("char"))) continue;
            const QString caminho = dispositivo + '/' + s + '/' + c;
            if (propriedade(caminho, QStringLiteral("UUID"), IF_CARACTERISTICA).toString().toLower() != uuid)
                continue;
            QDBusMessage m = QDBusMessage::createMethodCall(SERVICO_BLUEZ, caminho, IF_CARACTERISTICA,
                                                            QStringLiteral("AcquireWrite"));
            m << QVariantMap();
            QDBusMessage r = barramento().call(m, QDBus::Block, 5000);
            if (r.type() != QDBusMessage::ReplyMessage || r.arguments().size() < 2) return -1;
            const auto fd = qdbus_cast<QDBusUnixFileDescriptor>(r.arguments().at(0));
            if (!fd.isValid()) return -1;
            const int meu = ::dup(fd.fileDescriptor());  // o QDBusUnixFileDescriptor fecha o dele
            if (meu < 0) return -1;
            ::fcntl(meu, F_SETFL, ::fcntl(meu, F_GETFL) | O_NONBLOCK);
            if (mtu) *mtu = r.arguments().at(1).toInt();
            return meu;
        }
    }
    return -1;
}

}  // namespace Bluez
