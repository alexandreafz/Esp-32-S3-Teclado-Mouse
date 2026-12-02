// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#pragma once

#include "conexao.h"

#include <QMainWindow>

class AgenteBluez;
class AreaControle;
class QLabel;
class QProgressBar;
class QPushButton;
class QPlainTextEdit;
class QToolButton;
class QInputDialog;

class JanelaPrincipal : public QMainWindow {
    Q_OBJECT

public:
    JanelaPrincipal(Conexao *conexao, AgenteBluez *agente, QWidget *pai = nullptr);

    /** Janela "Sobre": versão, autor, licença e página do projeto. */
    static void mostrarSobre(QWidget *pai);

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    QWidget *criarBotoesMouse();
    QWidget *criarEspeciais();
    QWidget *criarTexto();
    void aoMudarStatus(Conexao::Status s);
    void abrirProcura();
    void pedirPin();
    void colarAreaTransferencia();
    void enviarTeclas(QList<int> codigos);  // com Ctrl/Alt/Shift/Super presos
    void mostrarTexto(const QString &t);     // painel "Texto enviado"
    void mostrarTeclas(const QList<int> &codigos);

    Conexao *m_conexao;
    AgenteBluez *m_agente;
    AreaControle *m_area = nullptr;
    QLabel *m_status = nullptr;
    QAction *m_acaoConectar = nullptr;
    QAction *m_acaoDesconectar = nullptr;
    QAction *m_acaoEsquecer = nullptr;
    QToolButton *m_us = nullptr;
    QToolButton *m_br = nullptr;
    QList<QPair<QToolButton *, int>> m_modificadores;
    QList<QWidget *> m_precisaConexao;
    QPlainTextEdit *m_texto = nullptr;
    QPlainTextEdit *m_enviado = nullptr;
    QProgressBar *m_progresso = nullptr;
    QPushButton *m_cancelar = nullptr;
    QInputDialog *m_dialogoPin = nullptr;
};
