// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Conexão Bluetooth LE com a placa: procura, pareamento, GATT, comandos e colagem.
#pragma once

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QBluetoothLocalDevice>
#include <QElapsedTimer>
#include <QHash>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QObject>
#include <QSettings>
#include <QTimer>

class Conexao : public QObject {
    Q_OBJECT

public:
    enum class Status { BluetoothDesligado, SemPlaca, Pareando, Conectando, Conectado, Desconectado, Parado };
    Q_ENUM(Status)

    explicit Conexao(QObject *pai = nullptr);
    ~Conexao() override;

    Status status() const { return m_status; }
    QString nomePlaca() const;
    bool temPlaca() const;
    bool layoutAbnt2() const { return m_layoutAbnt2; }
    bool colando() const { return m_colagemTotal > 0; }

    void iniciar();
    void ligarBluetooth();
    void procurar();
    void pararProcura();
    void escolher(const QBluetoothDeviceInfo &placa);
    void conectar();
    void desconectar();  // fica desconectado até o usuário pedir para conectar
    void esquecer();

    // Comandos
    void mover(double dx, double dy);
    void rolar(int vertical, int horizontal);
    void botao(int botoes, int acao);
    void digitar(const QString &texto);
    void teclas(const QList<int> &codigos);
    void trocarLayout(bool abnt2);
    void colar(const QString &texto);
    void cancelarColagem();

signals:
    void statusMudou(Conexao::Status status);
    void placaEncontrada(const QBluetoothDeviceInfo &placa);
    void procuraTerminou();
    void layoutMudou(bool abnt2);
    void aviso(const QString &texto);
    void colagemProgresso(int digitados, int total);
    void colagemTerminou();

private:
    void mudarStatus(Status s);
    void conectarGatt();
    void fecharGatt();
    void aoDesconectar();
    void aoServicoMudar(QLowEnergyService::ServiceState estado);
    void aoNotificar(const QByteArray &v);
    void enviar(const QByteArray &dados, bool comResposta = true);
    void enviarMovimento();
    void enviarPedacos();
    void encerrarColagem(bool avisar);
    int maxTexto() const;
    void abrirCanal();
    void fecharCanal();
    void despachar();
    quint16 proximoSeq();

    QSettings m_ajustes;
    QBluetoothLocalDevice m_local;
    QBluetoothDeviceDiscoveryAgent *m_procura = nullptr;
    QHash<QString, QBluetoothDeviceInfo> m_vistas;  // placas vistas na procura (por endereço)
    QLowEnergyController *m_controle = nullptr;
    QLowEnergyService *m_servico = nullptr;
    QLowEnergyCharacteristic m_carComando;
    Status m_status = Status::SemPlaca;
    bool m_ativo = false;
    bool m_layoutAbnt2 = false;
    int m_falhasSeguidas = 0;
    quint16 m_seq = 0;
    QTimer m_reconectar;

    // Movimento do mouse acumulado, enviado em ritmo fixo
    double m_movX = 0, m_movY = 0;
    QTimer m_ritmoMouse;
    QElapsedTimer m_ultimoMovimento;

    // Canal direto de escrita do BlueZ (AcquireWrite): bem mais rápido que o D-Bus
    int m_fd = -1;
    int m_mtuFd = 23;
    QList<QByteArray> m_fila;  // mensagens esperando espaço no canal

    // Colagem
    QList<QByteArray> m_pedacos;
    int m_proximoPedaco = 0;
    QHash<quint16, int> m_semConfirmacao;  // seq -> caracteres
    int m_colagemTotal = 0;
    int m_colagemDigitados = 0;
    int m_falhasColagem = 0;
};
