// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Área que funciona como touchpad e, com o foco nela, captura o teclado do PC.
#pragma once

#include <QList>
#include <QPoint>
#include <QWidget>

class TravaPonteiro;

class AreaControle : public QWidget {
    Q_OBJECT

public:
    explicit AreaControle(QWidget *pai = nullptr);
    void definirSensibilidade(double s) { m_sensibilidade = s; }
    void definirAtiva(bool ativa);

signals:
    void mover(double dx, double dy);
    void rolar(int vertical, int horizontal);
    void botao(int botao, bool apertado);
    void teclas(const QList<int> &codigos);
    void texto(const QString &t);

protected:
    bool event(QEvent *e) override;
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    double m_sensibilidade = 1.0;
    bool m_ativa = false;

    // Mouse
    bool m_temUltimo = false;      // false ao entrar na área: o 1º movimento só marca a posição
    QPointF m_ultimo;
    int m_apertados = 0;           // botões apertados na placa (Protocolo::Botao)
    QPoint m_rodaAcumulada;
    Qt::MouseButtons m_ignorados;  // o clique que prende o mouse não vai para a placa
    TravaPonteiro *m_trava = nullptr;
    bool preso() const;
    void soltarTudo();             // solta o mouse e o teclado

    // Teclado
    bool m_superSozinho = false;
    bool m_ctrl = false, m_alt = false;
    bool m_soltarCtrlAlt = false;  // Ctrl+Alt apertados sem outra tecla: soltar ao largar
};

/** Converte uma tecla do Qt no código do USBHIDKeyboard (0 se não for tecla especial). */
int teclaEspecial(int teclaQt);
