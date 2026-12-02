// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Teclado e Mouse ESP32 — controla pelo Linux a placa ESP32-S3 (teclado e mouse USB via Bluetooth LE).
#include "bluez.h"
#include "conexao.h"
#include "janelaprincipal.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("alexandreafz"));
    QApplication::setApplicationName(QStringLiteral("esp32-teclado-mouse"));
    QApplication::setApplicationDisplayName(QStringLiteral("Teclado e Mouse ESP32"));
    QApplication::setDesktopFileName(QStringLiteral("esp32-teclado-mouse"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/esp32-teclado-mouse.svg")));

    AgenteBluez agente;
    const bool agenteOk = agente.registrar();
    Conexao conexao;
    JanelaPrincipal janela(&conexao, &agente);
    janela.show();

    if (!agenteOk) {
        QMessageBox::warning(&janela, QStringLiteral("Bluetooth"),
                             QStringLiteral("Não foi possível falar com o BlueZ (o serviço bluetooth está "
                                            "rodando?). Sem ele o app não consegue parear com a placa."));
    }
    conexao.iniciar();
    return app.exec();
}
