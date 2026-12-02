// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#include "janelaprincipal.h"

#include "areacontrole.h"
#include "bluez.h"
#include "protocolo.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QDesktopServices>
#include <QGridLayout>
#include <QIcon>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QUrl>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

using Status = Conexao::Status;

JanelaPrincipal::JanelaPrincipal(Conexao *conexao, AgenteBluez *agente, QWidget *pai)
    : QMainWindow(pai), m_conexao(conexao), m_agente(agente) {
    setWindowTitle(tr("Teclado e Mouse ESP32"));
    QSettings ajustes;

    // ---------- Barra de ferramentas ----------
    auto *barra = addToolBar(tr("Conexão"));
    barra->setMovable(false);
    m_status = new QLabel;
    m_status->setContentsMargins(8, 0, 12, 0);
    barra->addWidget(m_status);
    barra->addAction(tr("Procurar placa"), this, &JanelaPrincipal::abrirProcura);
    m_acaoConectar = barra->addAction(tr("Conectar"), m_conexao, &Conexao::conectar);
    m_acaoDesconectar = barra->addAction(tr("Desconectar"), m_conexao, &Conexao::desconectar);
    m_acaoEsquecer = barra->addAction(tr("Esquecer placa"), this, [this] {
        if (QMessageBox::question(this, tr("Esquecer placa"),
                                  tr("Desfazer o pareamento com a placa neste PC?")) == QMessageBox::Yes)
            m_conexao->esquecer();
    });
    auto *espaco = new QWidget;
    espaco->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    barra->addWidget(espaco);
    barra->addWidget(new QLabel(tr("Layout do computador: ")));
    m_us = new QToolButton;
    m_br = new QToolButton;
    m_us->setText(QStringLiteral("US"));
    m_br->setText(QStringLiteral("BR (ABNT2)"));
    auto *grupoLayout = new QButtonGroup(this);
    for (QToolButton *b : {m_us, m_br}) {
        b->setCheckable(true);
        grupoLayout->addButton(b);
        barra->addWidget(b);
        m_precisaConexao << b;
    }
    m_us->setChecked(true);
    connect(m_us, &QToolButton::clicked, this, [this] { m_conexao->trocarLayout(false); });
    connect(m_br, &QToolButton::clicked, this, [this] { m_conexao->trocarLayout(true); });
    barra->addSeparator();
    barra->addAction(QIcon::fromTheme(QStringLiteral("help-about")), tr("Sobre"), this,
                     [this] { mostrarSobre(this); });

    // ---------- Área central ----------
    m_area = new AreaControle;
    m_area->definirSensibilidade(ajustes.value(QStringLiteral("sensibilidade"), 1.0).toDouble());
    connect(m_area, &AreaControle::mover, m_conexao, &Conexao::mover);
    connect(m_area, &AreaControle::rolar, m_conexao, &Conexao::rolar);
    connect(m_area, &AreaControle::botao, m_conexao, [this](int b, bool apertado) {
        m_conexao->botao(b, apertado ? Protocolo::APERTA : Protocolo::SOLTA);
    });
    connect(m_area, &AreaControle::teclas, this, [this](const QList<int> &c) {
        m_conexao->teclas(c);
        mostrarTeclas(c);
    });
    connect(m_area, &AreaControle::texto, this, [this](const QString &t) {
        m_conexao->digitar(t);
        mostrarTexto(t);
    });

    auto *esquerda = new QWidget;
    auto *le = new QVBoxLayout(esquerda);
    le->setContentsMargins(0, 0, 0, 0);
    le->addWidget(m_area, 1);
    le->addWidget(criarBotoesMouse());

    // O que já foi mandado para o computador (texto, Enter, Backspace)
    auto *grupoEnviado = new QGroupBox(tr("Texto enviado"));
    auto *lg = new QVBoxLayout(grupoEnviado);
    m_enviado = new QPlainTextEdit;
    m_enviado->setReadOnly(true);
    m_enviado->setFocusPolicy(Qt::NoFocus);
    m_enviado->setMaximumBlockCount(500);
    m_enviado->setPlaceholderText(tr("O que você digitar aparece aqui."));
    m_enviado->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_enviado->setFixedHeight(110);
    lg->addWidget(m_enviado);
    auto *limpar = new QPushButton(tr("Limpar"));
    limpar->setFocusPolicy(Qt::NoFocus);
    connect(limpar, &QPushButton::clicked, m_enviado, &QPlainTextEdit::clear);
    auto *ll = new QHBoxLayout;
    ll->addStretch();
    ll->addWidget(limpar);
    lg->addLayout(ll);
    le->addWidget(grupoEnviado);

    auto *direita = new QWidget;
    auto *ld = new QVBoxLayout(direita);
    ld->setContentsMargins(0, 0, 0, 0);
    ld->addWidget(criarEspeciais(), 1);
    ld->addWidget(criarTexto());

    auto *divisor = new QSplitter;
    divisor->addWidget(esquerda);
    divisor->addWidget(direita);
    divisor->setStretchFactor(0, 3);
    divisor->setStretchFactor(1, 2);
    divisor->setChildrenCollapsible(false);
    auto *central = new QWidget;
    auto *lc = new QVBoxLayout(central);
    lc->addWidget(divisor);
    setCentralWidget(central);

    // ---------- Sinais da conexão ----------
    connect(m_conexao, &Conexao::statusMudou, this, &JanelaPrincipal::aoMudarStatus);
    connect(m_conexao, &Conexao::aviso, this, [this](const QString &t) {
        statusBar()->showMessage(t, 12000);
    });
    connect(m_conexao, &Conexao::layoutMudou, this, [this](bool abnt2) {
        (abnt2 ? m_br : m_us)->setChecked(true);
    });
    connect(m_conexao, &Conexao::colagemProgresso, this, [this](int feitos, int total) {
        m_progresso->setMaximum(std::max(1, total));
        m_progresso->setValue(feitos);
        m_progresso->setFormat(tr("%1 de %2 caracteres").arg(feitos).arg(total));
        m_progresso->show();
        m_cancelar->show();
    });
    connect(m_conexao, &Conexao::colagemTerminou, this, [this] {
        m_progresso->hide();
        m_cancelar->hide();
    });
    connect(m_agente, &AgenteBluez::pinPedido, this, &JanelaPrincipal::pedirPin);
    connect(m_agente, &AgenteBluez::pinCancelado, this, [this] {
        if (m_dialogoPin) m_dialogoPin->reject();
    });

    restoreGeometry(ajustes.value(QStringLiteral("janela")).toByteArray());
    if (!ajustes.contains(QStringLiteral("janela"))) resize(1100, 680);
    aoMudarStatus(m_conexao->status());
}

void JanelaPrincipal::closeEvent(QCloseEvent *e) {
    QSettings().setValue(QStringLiteral("janela"), saveGeometry());
    QMainWindow::closeEvent(e);
}

// ============ Partes da tela ============
QWidget *JanelaPrincipal::criarBotoesMouse() {
    auto *caixa = new QWidget;
    auto *l = new QHBoxLayout(caixa);
    l->setContentsMargins(0, 0, 0, 0);
    const QList<QPair<QString, int>> botoes = {
        {tr("Esquerdo"), Protocolo::ESQUERDO}, {tr("Meio"), Protocolo::MEIO}, {tr("Direito"), Protocolo::DIREITO}};
    for (const auto &[rotulo, botao] : botoes) {
        auto *b = new QPushButton(rotulo);
        b->setMinimumHeight(44);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(tr("Aperta enquanto você segura o botão (dá para arrastar)"));
        connect(b, &QPushButton::pressed, this, [this, botao] { m_conexao->botao(botao, Protocolo::APERTA); });
        connect(b, &QPushButton::released, this, [this, botao] { m_conexao->botao(botao, Protocolo::SOLTA); });
        l->addWidget(b);
        m_precisaConexao << b;
    }
    l->addSpacing(12);
    l->addWidget(new QLabel(tr("Velocidade:")));
    auto *vel = new QSlider(Qt::Horizontal);
    vel->setRange(3, 30);
    vel->setValue(int(QSettings().value(QStringLiteral("sensibilidade"), 1.0).toDouble() * 10));
    vel->setMaximumWidth(140);
    vel->setFocusPolicy(Qt::NoFocus);
    connect(vel, &QSlider::valueChanged, this, [this](int v) {
        m_area->definirSensibilidade(v / 10.0);
        QSettings().setValue(QStringLiteral("sensibilidade"), v / 10.0);
    });
    l->addWidget(vel);
    return caixa;
}

QWidget *JanelaPrincipal::criarEspeciais() {
    auto *grupo = new QGroupBox(tr("Teclas especiais"));
    auto *l = new QVBoxLayout(grupo);

    // Modificadores presos: valem para a próxima tecla especial e depois soltam.
    auto *linhaMods = new QHBoxLayout;
    linhaMods->addWidget(new QLabel(tr("Segurar:")));
    const QList<QPair<QString, int>> mods = {
        {QStringLiteral("Ctrl"), Tecla::CTRL}, {QStringLiteral("Alt"), Tecla::ALT},
        {QStringLiteral("Shift"), Tecla::SHIFT}, {QStringLiteral("Super"), Tecla::SUPER}};
    for (const auto &[rotulo, codigo] : mods) {
        auto *b = new QToolButton;
        b->setText(rotulo);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumWidth(56);
        linhaMods->addWidget(b);
        m_modificadores << qMakePair(b, codigo);
    }
    linhaMods->addStretch();
    l->addLayout(linhaMods);

    using Lista = QList<QPair<QString, QList<int>>>;
    const int C = Tecla::CTRL, A = Tecla::ALT, S = Tecla::SHIFT;
    Lista navegacao = {
        {QStringLiteral("Esc"), {Tecla::ESC}}, {QStringLiteral("Tab"), {Tecla::TAB}},
        {QStringLiteral("↑"), {Tecla::CIMA}}, {QStringLiteral("↓"), {Tecla::BAIXO}},
        {QStringLiteral("←"), {Tecla::ESQUERDA}}, {QStringLiteral("→"), {Tecla::DIREITA}},
        {QStringLiteral("Home"), {Tecla::HOME}}, {QStringLiteral("End"), {Tecla::END}},
        {QStringLiteral("PgUp"), {Tecla::PAGE_UP}}, {QStringLiteral("PgDn"), {Tecla::PAGE_DOWN}},
        {QStringLiteral("Insert"), {Tecla::INSERT}}, {QStringLiteral("Delete"), {Tecla::DELETE}},
        {QStringLiteral("Enter"), {Tecla::ENTER}}, {QStringLiteral("Backspace"), {Tecla::BACKSPACE}},
        {QStringLiteral("Menu"), {Tecla::MENU}}, {QStringLiteral("PrtSc"), {Tecla::PRINT_SCREEN}},
        {QStringLiteral("Caps Lock"), {Tecla::CAPS_LOCK}}, {QStringLiteral("Num Lock"), {Tecla::NUM_LOCK}},
    };
    Lista funcoes;
    for (int i = 1; i <= 12; i++) funcoes.append({QStringLiteral("F%1").arg(i), {Tecla::f(i)}});
    Lista atalhos = {
        {QStringLiteral("Ctrl+Alt+Del"), {C, A, Tecla::DELETE}},
        {QStringLiteral("Super"), {Tecla::SUPER}},
        {QStringLiteral("Alt+Tab"), {A, Tecla::TAB}}, {QStringLiteral("Alt+F4"), {A, Tecla::f(4)}},
        {QStringLiteral("Ctrl+C"), {C, 'c'}}, {QStringLiteral("Ctrl+V"), {C, 'v'}},
        {QStringLiteral("Ctrl+X"), {C, 'x'}}, {QStringLiteral("Ctrl+Z"), {C, 'z'}},
        {QStringLiteral("Ctrl+A"), {C, 'a'}}, {QStringLiteral("Ctrl+S"), {C, 's'}},
        {QStringLiteral("Ctrl+Shift+V"), {C, S, 'v'}}, {QStringLiteral("Ctrl+Alt+T"), {C, A, 't'}},
    };
    Lista terminais;
    for (int i = 1; i <= 7; i++)
        terminais.append({QStringLiteral("Ctrl+Alt+F%1").arg(i), {C, A, Tecla::f(i)}});

    auto *abas = new QTabWidget;
    abas->setFocusPolicy(Qt::NoFocus);
    auto criarAba = [this](const Lista &teclas, int colunas) {
        auto *w = new QWidget;
        auto *g = new QGridLayout(w);
        int i = 0;
        for (const auto &[rotulo, codigos] : teclas) {
            auto *b = new QPushButton(rotulo);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QPushButton::clicked, this, [this, codigos] { enviarTeclas(codigos); });
            g->addWidget(b, i / colunas, i % colunas);
            m_precisaConexao << b;
            i++;
        }
        g->setRowStretch(g->rowCount(), 1);
        return w;
    };
    abas->addTab(criarAba(navegacao, 4), tr("Navegação"));
    abas->addTab(criarAba(funcoes, 4), tr("F1–F12"));
    abas->addTab(criarAba(atalhos, 3), tr("Atalhos"));
    abas->addTab(criarAba(terminais, 2), tr("Terminais"));
    l->addWidget(abas, 1);
    return grupo;
}

QWidget *JanelaPrincipal::criarTexto() {
    auto *grupo = new QGroupBox(tr("Digitar um texto"));
    auto *l = new QVBoxLayout(grupo);
    m_texto = new QPlainTextEdit;
    m_texto->setPlaceholderText(tr("Escreva aqui e clique em Digitar: a placa digita no computador."));
    m_texto->setMaximumHeight(110);
    l->addWidget(m_texto);

    auto *botoes = new QHBoxLayout;
    auto *digitar = new QPushButton(tr("Digitar"));
    connect(digitar, &QPushButton::clicked, this, [this] {
        const QString t = m_texto->toPlainText();
        if (t.isEmpty()) return;
        m_conexao->colar(t);
        mostrarTexto(t);
    });
    auto *colar = new QPushButton(tr("Colar a área de transferência"));
    connect(colar, &QPushButton::clicked, this, &JanelaPrincipal::colarAreaTransferencia);
    botoes->addWidget(digitar);
    botoes->addWidget(colar);
    botoes->addStretch();
    l->addLayout(botoes);
    m_precisaConexao << digitar << colar;

    auto *linhaProgresso = new QHBoxLayout;
    m_progresso = new QProgressBar;
    m_progresso->setTextVisible(true);
    m_progresso->hide();
    m_cancelar = new QPushButton(tr("Cancelar"));
    m_cancelar->hide();
    connect(m_cancelar, &QPushButton::clicked, m_conexao, &Conexao::cancelarColagem);
    linhaProgresso->addWidget(m_progresso, 1);
    linhaProgresso->addWidget(m_cancelar);
    l->addLayout(linhaProgresso);
    return grupo;
}

// ============ Ações ============
void JanelaPrincipal::enviarTeclas(QList<int> codigos) {
    QList<int> todos;
    for (auto &[botao, codigo] : m_modificadores) {
        if (botao->isChecked() && !codigos.contains(codigo)) todos << codigo;
        botao->setChecked(false);
    }
    m_conexao->teclas(todos + codigos);
    mostrarTeclas(todos + codigos);
}

void JanelaPrincipal::mostrarTexto(const QString &t) {
    if (m_conexao->status() != Status::Conectado) return;
    m_enviado->moveCursor(QTextCursor::End);
    m_enviado->insertPlainText(t);
    m_enviado->ensureCursorVisible();
}

void JanelaPrincipal::mostrarTeclas(const QList<int> &codigos) {
    if (codigos.size() != 1) return;  // atalhos (Ctrl+C...) não mudam o texto
    switch (codigos.first()) {
    case Tecla::ENTER: mostrarTexto(QStringLiteral("\n")); break;
    case Tecla::TAB: mostrarTexto(QStringLiteral("\t")); break;
    case Tecla::BACKSPACE:
        if (m_conexao->status() == Status::Conectado) {
            m_enviado->moveCursor(QTextCursor::End);
            m_enviado->textCursor().deletePreviousChar();
        }
        break;
    default: break;
    }
}

void JanelaPrincipal::aoMudarStatus(Status s) {
    QString cor, texto;
    switch (s) {
    case Status::Conectado:
        cor = QStringLiteral("#2e9e5b");
        texto = m_conexao->nomePlaca().isEmpty() ? tr("Conectado") : m_conexao->nomePlaca();
        break;
    case Status::Conectando: cor = QStringLiteral("#e8a33a"); texto = tr("Conectando…"); break;
    case Status::Pareando: cor = QStringLiteral("#e8a33a"); texto = tr("Pareando…"); break;
    case Status::Desconectado: cor = QStringLiteral("#d9534f"); texto = tr("Desconectado (tentando de novo)"); break;
    case Status::Parado: cor = QStringLiteral("gray"); texto = tr("Desconectado"); break;
    case Status::SemPlaca: cor = QStringLiteral("gray"); texto = tr("Nenhuma placa: clique em Procurar placa"); break;
    case Status::BluetoothDesligado: cor = QStringLiteral("gray"); texto = tr("Bluetooth do PC desligado"); break;
    }
    m_status->setText(QStringLiteral("<span style='color:%1; font-size:16pt'>●</span> <b>%2</b>").arg(cor, texto));

    const bool conectado = s == Status::Conectado;
    for (QWidget *w : std::as_const(m_precisaConexao)) w->setEnabled(conectado);
    m_area->definirAtiva(conectado);
    const bool tentando = s == Status::Conectando || s == Status::Pareando || s == Status::Desconectado;
    m_acaoConectar->setEnabled(m_conexao->temPlaca() && (s == Status::Parado || s == Status::Desconectado));
    m_acaoDesconectar->setEnabled(conectado || tentando);
    m_acaoEsquecer->setEnabled(m_conexao->temPlaca());

    if (s == Status::BluetoothDesligado &&
        QMessageBox::question(this, tr("Bluetooth desligado"),
                              tr("O Bluetooth deste PC está desligado. Ligar agora?")) == QMessageBox::Yes)
        m_conexao->ligarBluetooth();
}

void JanelaPrincipal::abrirProcura() {
    QDialog dialogo(this);
    dialogo.setWindowTitle(tr("Procurar placa"));
    auto *l = new QVBoxLayout(&dialogo);
    auto *aviso = new QLabel(tr("Para parear: aperte o botão BOOT da placa (o LED pisca em azul), "
                                "escolha a placa abaixo e digite o PIN.\n"
                                "A placa aceita até 2 aparelhos (ex.: o celular e este PC). Se já houver 2, "
                                "segure o BOOT por 5 s para apagar todos antes."));
    aviso->setWordWrap(true);
    l->addWidget(aviso);
    auto *estado = new QLabel(tr("Procurando…"));
    l->addWidget(estado);
    auto *lista = new QListWidget;
    l->addWidget(lista);
    auto *botoes = new QDialogButtonBox;
    auto *deNovo = botoes->addButton(tr("Procurar de novo"), QDialogButtonBox::ActionRole);
    auto *escolher = botoes->addButton(tr("Usar esta placa"), QDialogButtonBox::AcceptRole);
    botoes->addButton(QDialogButtonBox::Cancel);
    escolher->setEnabled(false);
    l->addWidget(botoes);
    dialogo.resize(460, 380);

    QHash<QString, QBluetoothDeviceInfo> placas;
    auto conexoes = {
        connect(m_conexao, &Conexao::placaEncontrada, &dialogo, [&](const QBluetoothDeviceInfo &p) {
            const QString end = p.address().toString();
            const QString rotulo = QStringLiteral("%1   (%2, sinal %3 dBm)")
                                       .arg(p.name().isEmpty() ? tr("Placa") : p.name(), end)
                                       .arg(p.rssi());
            if (!placas.contains(end)) {
                auto *item = new QListWidgetItem(rotulo, lista);
                item->setData(Qt::UserRole, end);
            } else {
                for (int i = 0; i < lista->count(); i++)
                    if (lista->item(i)->data(Qt::UserRole) == end) lista->item(i)->setText(rotulo);
            }
            placas.insert(end, p);
            if (!lista->currentItem()) lista->setCurrentRow(0);
        }),
        connect(m_conexao, &Conexao::procuraTerminou, &dialogo, [&] {
            estado->setText(placas.isEmpty()
                                ? tr("Nenhuma placa encontrada. Ela está ligada, com o firmware do teclado e mouse?")
                                : tr("Procura terminada."));
        }),
    };
    connect(lista, &QListWidget::currentItemChanged, &dialogo,
            [escolher](QListWidgetItem *i) { escolher->setEnabled(i != nullptr); });
    connect(lista, &QListWidget::itemDoubleClicked, &dialogo, &QDialog::accept);
    connect(deNovo, &QPushButton::clicked, &dialogo, [&] {
        lista->clear();
        placas.clear();
        estado->setText(tr("Procurando…"));
        m_conexao->procurar();
    });
    connect(botoes, &QDialogButtonBox::accepted, &dialogo, &QDialog::accept);
    connect(botoes, &QDialogButtonBox::rejected, &dialogo, &QDialog::reject);

    m_conexao->procurar();
    const bool ok = dialogo.exec() == QDialog::Accepted && lista->currentItem();
    for (const auto &c : conexoes) disconnect(c);
    m_conexao->pararProcura();
    if (ok) m_conexao->escolher(placas.value(lista->currentItem()->data(Qt::UserRole).toString()));
}

void JanelaPrincipal::pedirPin() {
    if (m_dialogoPin) m_dialogoPin->deleteLater();
    m_dialogoPin = new QInputDialog(this);
    m_dialogoPin->setWindowTitle(tr("PIN da placa"));
    m_dialogoPin->setLabelText(tr("Digite o PIN de 6 dígitos da placa (está no secrets.h do firmware).\n"
                                  "O LED da placa tem que estar piscando em azul: se não estiver, "
                                  "aperte o BOOT antes."));
    m_dialogoPin->setInputMode(QInputDialog::IntInput);
    m_dialogoPin->setIntRange(0, 999999);
    m_dialogoPin->setIntValue(0);
    connect(m_dialogoPin, &QInputDialog::intValueSelected, m_agente,
            [this](int v) { m_agente->responderPin(true, quint32(v)); });
    connect(m_dialogoPin, &QDialog::rejected, m_agente, [this] { m_agente->responderPin(false, 0); });
    m_dialogoPin->open();
}

void JanelaPrincipal::colarAreaTransferencia() {
    const QString t = QApplication::clipboard()->text();
    if (t.isEmpty()) {
        QMessageBox::information(this, tr("Nada para colar"), tr("A área de transferência não tem texto."));
        return;
    }
    const int n = t.toUcs4().size();
    QMessageBox caixa(QMessageBox::Question, tr("Colar"),
                      tr("Colar %1 caractere(s) no computador?\n"
                         "A placa digita na janela que estiver com o cursor (uns %2 s).")
                          .arg(n).arg(std::max(1, n * 45 / 1000)),
                      QMessageBox::Yes | QMessageBox::No, this);
    caixa.setDetailedText(t.left(2000));
    if (caixa.exec() == QMessageBox::Yes) {
        m_conexao->colar(t);
        mostrarTexto(t);
    }
}

// ============ Sobre ============
namespace {
const char *const SITE = "https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse";

const char *const LICENCA =
    "MIT License\n\n"
    "Copyright (c) 2026 Alexandre Ferreira (https://github.com/alexandreafz/alexandreafz)\n\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and "
    "associated documentation files (the \"Software\"), to deal in the Software without restriction, "
    "including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, "
    "and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, "
    "subject to the following conditions:\n\n"
    "The above copyright notice and this permission notice shall be included in all copies or substantial "
    "portions of the Software.\n\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT "
    "LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO "
    "EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER "
    "IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR "
    "THE USE OR OTHER DEALINGS IN THE SOFTWARE.";
}  // namespace

void JanelaPrincipal::mostrarSobre(QWidget *pai) {
    const QString site = QString::fromLatin1(SITE);
    QMessageBox caixa(pai);
    caixa.setWindowTitle(tr("Sobre o Teclado e Mouse ESP32"));
    caixa.setIconPixmap(QApplication::windowIcon().pixmap(64, 64));
    caixa.setTextFormat(Qt::RichText);
    caixa.setText(QStringLiteral("<h3>Teclado e Mouse ESP32 %1</h3><p>%2</p><p>%3</p><p>%4<br><a href=\"%5\">%5</a></p>")
                      .arg(QStringLiteral(APP_VERSION),
                           tr("O teclado e o mouse deste PC controlam, pelo Bluetooth, o aparelho onde a "
                              "placa ESP32-S3 está ligada no USB."),
                           tr("Autor: Alexandre Ferreira · Licença MIT"), tr("Página do projeto:"), site));
    caixa.setTextInteractionFlags(Qt::TextBrowserInteraction);
    QPushButton *licenca = caixa.addButton(tr("Licença"), QMessageBox::ActionRole);
    QPushButton *pagina = caixa.addButton(tr("Página do projeto"), QMessageBox::ActionRole);
    caixa.addButton(QMessageBox::Ok);
    caixa.exec();
    if (caixa.clickedButton() == licenca) {
        QMessageBox l(QMessageBox::NoIcon, tr("Licença"), QString::fromLatin1(LICENCA), QMessageBox::Ok, pai);
        l.exec();
    } else if (caixa.clickedButton() == pagina) {
        QDesktopServices::openUrl(QUrl(site));
    }
}
