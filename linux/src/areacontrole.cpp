// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#include "areacontrole.h"

#include "protocolo.h"
#include "travaponteiro.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <cmath>

int teclaEspecial(int k) {
    switch (k) {
    case Qt::Key_Return:
    case Qt::Key_Enter: return Tecla::ENTER;
    case Qt::Key_Escape: return Tecla::ESC;
    case Qt::Key_Backspace: return Tecla::BACKSPACE;
    case Qt::Key_Tab:
    case Qt::Key_Backtab: return Tecla::TAB;
    case Qt::Key_Insert: return Tecla::INSERT;
    case Qt::Key_Delete: return Tecla::DELETE;
    case Qt::Key_Home: return Tecla::HOME;
    case Qt::Key_End: return Tecla::END;
    case Qt::Key_PageUp: return Tecla::PAGE_UP;
    case Qt::Key_PageDown: return Tecla::PAGE_DOWN;
    case Qt::Key_Up: return Tecla::CIMA;
    case Qt::Key_Down: return Tecla::BAIXO;
    case Qt::Key_Left: return Tecla::ESQUERDA;
    case Qt::Key_Right: return Tecla::DIREITA;
    case Qt::Key_CapsLock: return Tecla::CAPS_LOCK;
    case Qt::Key_NumLock: return Tecla::NUM_LOCK;
    case Qt::Key_ScrollLock: return Tecla::SCROLL_LOCK;
    case Qt::Key_Pause: return Tecla::PAUSE;
    case Qt::Key_Print: return Tecla::PRINT_SCREEN;
    case Qt::Key_Menu: return Tecla::MENU;
    default: break;
    }
    if (k >= Qt::Key_F1 && k <= Qt::Key_F12) return Tecla::f(k - Qt::Key_F1 + 1);
    return 0;
}

namespace {
bool ehModificador(int k) {
    return k == Qt::Key_Shift || k == Qt::Key_Control || k == Qt::Key_Alt || k == Qt::Key_Meta ||
           k == Qt::Key_AltGr || k == Qt::Key_Super_L || k == Qt::Key_Super_R ||
           k == Qt::Key_Hyper_L || k == Qt::Key_Hyper_R;
}

/** Caractere ASCII da tecla, para atalhos (Ctrl+C manda 'c'). 0 se não houver. */
int baseAscii(int k) {
    if (k >= Qt::Key_A && k <= Qt::Key_Z) return 'a' + (k - Qt::Key_A);
    if (k >= 0x20 && k <= 0x7E) return k;
    return 0;
}
}  // namespace

AreaControle::AreaControle(QWidget *pai) : QWidget(pai) {
    setFocusPolicy(Qt::ClickFocus);
    setMinimumSize(320, 220);
    setMouseTracking(true);  // o ponteiro acompanha o mouse mesmo sem botão apertado
    setAttribute(Qt::WA_InputMethodEnabled, false);  // queremos teclas, não composição

    m_trava = new TravaPonteiro(this, this);
    connect(m_trava, &TravaPonteiro::movimento, this, [this](double dx, double dy) {
        if (m_ativa) emit mover(dx * m_sensibilidade, dy * m_sensibilidade);
    });
    connect(m_trava, &TravaPonteiro::mudou, this, [this](bool travado) {
        setCursor(travado ? Qt::BlankCursor : Qt::ArrowCursor);
        update();
    });
}

bool AreaControle::preso() const {
    return m_trava->travado();
}

void AreaControle::soltarTudo() {
    m_trava->soltar();
    m_soltarCtrlAlt = m_ctrl = m_alt = false;
    clearFocus();
    update();
}

void AreaControle::definirAtiva(bool ativa) {
    m_ativa = ativa;
    if (!ativa) {
        m_trava->soltar();
        m_apertados = 0;
    }
    update();
}

// ============ Desenho ============
void AreaControle::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette &pal = palette();
    const bool capturado = hasFocus();
    const bool travado = preso();
    QColor fundo = pal.color(QPalette::AlternateBase);
    if (m_apertados) fundo = pal.color(QPalette::Highlight).lighter(170);
    QColor borda = capturado ? pal.color(QPalette::Highlight) : pal.color(QPalette::Mid);

    QRectF r = rect().adjusted(2, 2, -2, -2);
    QPainterPath caminho;
    caminho.addRoundedRect(r, 14, 14);
    p.fillPath(caminho, fundo);
    p.setPen(QPen(borda, capturado ? 3 : 1, capturado ? Qt::SolidLine : Qt::DashLine));
    p.drawPath(caminho);

    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 1.6);
    f.setBold(true);
    p.setFont(f);
    p.setPen(capturado ? pal.color(QPalette::Highlight) : pal.color(QPalette::PlaceholderText));
    QString titulo = !m_ativa ? tr("Sem conexão")
                   : travado ? tr("MOUSE E TECLADO PRESOS")
                   : capturado ? tr("TECLADO CAPTURADO")
                               : tr("MOUSE E TECLADO");
    QRectF topo = r.adjusted(0, 0, 0, -r.height() / 2);
    p.drawText(topo, Qt::AlignHCenter | Qt::AlignBottom, titulo);

    p.setFont(font());
    p.setPen(pal.color(QPalette::PlaceholderText));
    QString dica;
    if (travado)
        dica = tr("O mouse e o teclado deste PC controlam o aparelho da placa.\n\n"
                  "Para soltar: aperte e solte Ctrl+Alt.");
    else if (m_trava->disponivel())
        dica = tr("Clique aqui para prender o mouse e o teclado:\n"
                  "eles passam a controlar o aparelho onde a placa está.\n\n"
                  "Para soltar: aperte e solte Ctrl+Alt.");
    else if (capturado)
        dica = tr("Tudo o que você digitar vai para a placa.\n"
                  "Mova o mouse aqui dentro: o ponteiro acompanha.\n"
                  "Ctrl+Alt ou clicar fora desta área solta o teclado.");
    else
        dica = tr("Mova o mouse aqui dentro: o ponteiro da placa acompanha.\n"
                  "Clique aqui para capturar também o teclado do PC.\n"
                  "(Este sistema não permite prender o mouse na janela.)");
    p.drawText(r.adjusted(12, r.height() / 2 + 8, -12, -8), Qt::AlignHCenter | Qt::AlignTop, dica);
}

void AreaControle::focusInEvent(QFocusEvent *e) {
    QWidget::focusInEvent(e);
    update();
}

void AreaControle::focusOutEvent(QFocusEvent *e) {
    QWidget::focusOutEvent(e);
    m_trava->soltar();
    m_superSozinho = false;
    m_soltarCtrlAlt = m_ctrl = m_alt = false;
    update();
}

// ============ Teclado ============
bool AreaControle::event(QEvent *e) {
    // Com o foco aqui, atalhos da janela e o Tab (troca de foco) também vão para a placa.
    if (e->type() == QEvent::ShortcutOverride) {
        e->accept();
        return true;
    }
    if (e->type() == QEvent::KeyPress) {
        keyPressEvent(static_cast<QKeyEvent *>(e));
        return true;
    }
    return QWidget::event(e);
}

void AreaControle::keyPressEvent(QKeyEvent *e) {
    const int k = e->key();
    const Qt::KeyboardModifiers mods = e->modifiers();
    if (ehModificador(k)) {
        m_superSozinho = (k == Qt::Key_Meta || k == Qt::Key_Super_L || k == Qt::Key_Super_R);
        if (k == Qt::Key_Control) m_ctrl = true;
        if (k == Qt::Key_Alt) m_alt = true;
        if (m_ctrl && m_alt) m_soltarCtrlAlt = true;
        return;
    }
    m_superSozinho = false;
    m_soltarCtrlAlt = false;  // Ctrl+Alt+outra tecla é atalho para a placa, não para soltar

    QList<int> codigos;
    if (mods & Qt::ControlModifier) codigos << Tecla::CTRL;
    if (mods & Qt::AltModifier) codigos << Tecla::ALT;
    if (mods & Qt::MetaModifier) codigos << Tecla::SUPER;
    const bool atalho = !codigos.isEmpty();

    if (int esp = teclaEspecial(k)) {
        if ((mods & Qt::ShiftModifier) || k == Qt::Key_Backtab) codigos << Tecla::SHIFT;
        emit teclas(codigos << esp);
        return;
    }
    if (atalho) {
        if (int base = baseAscii(k)) {
            if (mods & Qt::ShiftModifier) codigos << Tecla::SHIFT;
            emit teclas(codigos << base);
        }
        return;
    }
    // Texto comum, já com acentos e Shift resolvidos pelo layout do PC.
    const QString t = e->text();
    if (!t.isEmpty() && t.at(0).isPrint()) emit texto(t);
}

void AreaControle::keyReleaseEvent(QKeyEvent *e) {
    const int k = e->key();
    if (k == Qt::Key_Control || k == Qt::Key_Alt) {
        if (m_soltarCtrlAlt) {
            soltarTudo();
            return;
        }
        (k == Qt::Key_Control ? m_ctrl : m_alt) = false;
    }
    if (m_superSozinho && (k == Qt::Key_Meta || k == Qt::Key_Super_L || k == Qt::Key_Super_R))
        emit teclas({Tecla::SUPER});
    m_superSozinho = false;
}

// ============ Mouse ============
namespace {
int botaoPlaca(Qt::MouseButton b) {
    switch (b) {
    case Qt::LeftButton: return Protocolo::ESQUERDO;
    case Qt::RightButton: return Protocolo::DIREITO;
    case Qt::MiddleButton: return Protocolo::MEIO;
    default: return 0;
    }
}
}  // namespace

void AreaControle::enterEvent(QEnterEvent *e) {
    m_ultimo = e->position();
    m_temUltimo = true;
    QWidget::enterEvent(e);
}

void AreaControle::leaveEvent(QEvent *e) {
    m_temUltimo = false;  // ao voltar, recomeça de onde entrar (sem pulo do ponteiro)
    QWidget::leaveEvent(e);
}

void AreaControle::mousePressEvent(QMouseEvent *e) {
    const int b = botaoPlaca(e->button());
    if (!hasFocus()) setFocus(Qt::MouseFocusReason);  // clicar aqui também captura o teclado
    if (!b || !m_ativa) return;
    if (!preso() && m_trava->travar()) {
        // Este clique só prende o mouse; não clica no aparelho.
        m_ignorados |= e->button();
        return;
    }
    m_apertados |= b;
    emit botao(b, true);
    update();
}

void AreaControle::mouseDoubleClickEvent(QMouseEvent *e) {
    // O 2º clique do duplo clique chega aqui: vira um aperto normal.
    mousePressEvent(e);
}

void AreaControle::mouseMoveEvent(QMouseEvent *e) {
    if (preso()) return;  // preso, o movimento chega pela TravaPonteiro
    const QPointF pos = e->position();
    if (!m_temUltimo) {
        m_ultimo = pos;
        m_temUltimo = true;
        return;
    }
    const QPointF d = pos - m_ultimo;
    m_ultimo = pos;
    if (!m_ativa || d.isNull()) return;
    // Aceleração: movimento lento é preciso, rápido atravessa a tela.
    const double velocidade = std::hypot(d.x(), d.y());
    const double fator = m_sensibilidade * (0.8 + std::min(velocidade / 25.0, 2.2));
    emit mover(d.x() * fator, d.y() * fator);
}

void AreaControle::mouseReleaseEvent(QMouseEvent *e) {
    if (m_ignorados & e->button()) {
        m_ignorados &= ~e->button();
        return;
    }
    const int b = botaoPlaca(e->button());
    if (!b || !(m_apertados & b)) return;
    m_apertados &= ~b;
    emit botao(b, false);
    update();
}

void AreaControle::wheelEvent(QWheelEvent *e) {
    // 120 = um "dente" da roda; touchpads mandam valores menores, que vão se somando.
    m_rodaAcumulada += e->angleDelta();
    const int v = m_rodaAcumulada.y() / 120;
    const int h = m_rodaAcumulada.x() / 120;
    if (v || h) {
        m_rodaAcumulada -= QPoint(h * 120, v * 120);
        emit rolar(std::clamp(v, -127, 127), std::clamp(h, -127, 127));
    }
    e->accept();
}
