// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Pareamento pelo BlueZ (D-Bus): o app registra o próprio "agente" para pedir o PIN numa
// janela dele, sem depender do gerenciador de Bluetooth do KDE ou do GNOME.
#pragma once

#include <QBluetoothAddress>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>

/** Implementa org.bluez.Agent1. O BlueZ chama estes métodos durante o pareamento. */
class AgenteBluez : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit AgenteBluez(QObject *pai = nullptr);
    bool registrar();

    /** Resposta ao pedido de PIN: ok = false cancela o pareamento. */
    void responderPin(bool ok, quint32 pin);

signals:
    void pinPedido();
    void pinCancelado();

public slots:  // chamados pelo BlueZ
    void Release();
    QString RequestPinCode(const QDBusObjectPath &dispositivo);
    void DisplayPinCode(const QDBusObjectPath &dispositivo, const QString &pin);
    quint32 RequestPasskey(const QDBusObjectPath &dispositivo);
    void DisplayPasskey(const QDBusObjectPath &dispositivo, quint32 passkey, quint16 digitado);
    void RequestConfirmation(const QDBusObjectPath &dispositivo, quint32 passkey);
    void RequestAuthorization(const QDBusObjectPath &dispositivo);
    void AuthorizeService(const QDBusObjectPath &dispositivo, const QString &uuid);
    void Cancel();

private:
    QDBusMessage m_pedido;  // RequestPasskey esperando o usuário
    bool m_esperando = false;
};

/** Operações do BlueZ que o Qt Bluetooth não oferece do jeito que precisamos. */
namespace Bluez {
QString caminhoDispositivo(const QBluetoothAddress &endereco);  // vazio se o BlueZ não conhece
bool pareado(const QBluetoothAddress &endereco);
/** Pede o pareamento (assíncrono). O resultado chega em aoTerminar(ok, erro). */
void parear(const QBluetoothAddress &endereco, QObject *contexto,
            std::function<void(bool, QString)> aoTerminar);
void confiar(const QBluetoothAddress &endereco);
bool remover(const QBluetoothAddress &endereco);

/**
 * Canal direto de escrita (AcquireWrite do BlueZ) para a característica com o UUID dado:
 * cada write() no descritor vira uma mensagem para a placa, sem passar pelo D-Bus.
 * Retorna o descritor (não bloqueante) ou -1; mtu recebe o tamanho máximo da mensagem.
 */
int adquirirEscrita(const QBluetoothAddress &endereco, const QString &uuid, int *mtu);
}  // namespace Bluez
