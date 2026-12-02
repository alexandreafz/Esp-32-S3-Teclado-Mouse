// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT

#include "travaponteiro.h"

#include <QGuiApplication>
#include <cstring>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include <qpa/qplatformnativeinterface.h>

#include <wayland-client.h>

#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"

namespace {

void aoGlobal(void *dados, wl_registry *r, uint32_t nome, const char *interface, uint32_t versao) {
    static_cast<TravaPonteiro *>(dados)->_global(r, nome, interface, versao);
}
void aoGlobalRemovido(void *, wl_registry *, uint32_t) {}
const wl_registry_listener ouvinteRegistro = {aoGlobal, aoGlobalRemovido};

void aoTravar(void *dados, zwp_locked_pointer_v1 *) { static_cast<TravaPonteiro *>(dados)->_travou(); }
void aoDestravar(void *dados, zwp_locked_pointer_v1 *) {
    static_cast<TravaPonteiro *>(dados)->_destravou();
}
const zwp_locked_pointer_v1_listener ouvinteTrava = {aoTravar, aoDestravar};

void aoMovimento(void *dados, zwp_relative_pointer_v1 *, uint32_t, uint32_t, wl_fixed_t, wl_fixed_t,
                 wl_fixed_t dxPuro, wl_fixed_t dyPuro) {
    static_cast<TravaPonteiro *>(dados)->_relativo(wl_fixed_to_double(dxPuro), wl_fixed_to_double(dyPuro));
}
const zwp_relative_pointer_v1_listener ouvinteRelativo = {aoMovimento};

}  // namespace

TravaPonteiro::TravaPonteiro(QWidget *janela, QObject *pai) : QObject(pai), m_janela(janela) {}

TravaPonteiro::~TravaPonteiro() {
    if (m_preso) zwp_locked_pointer_v1_destroy(m_preso);
    if (m_relativo) zwp_relative_pointer_v1_destroy(m_relativo);
    if (m_gerenteRelativo) zwp_relative_pointer_manager_v1_destroy(m_gerenteRelativo);
    if (m_restricoes) zwp_pointer_constraints_v1_destroy(m_restricoes);
    if (m_registro) wl_registry_destroy(m_registro);
    if (m_display) wl_display_flush(m_display);
    if (m_fila) wl_event_queue_destroy(m_fila);
}

bool TravaPonteiro::iniciar() {
    if (m_iniciado) return m_restricoes && m_gerenteRelativo;
    m_iniciado = true;

    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wayland || !wayland->display() || !wayland->pointer()) return false;
    m_display = wayland->display();

    // Fila própria: os eventos destes objetos são tratados aqui, sem mexer nos do Qt.
    m_fila = wl_display_create_queue(m_display);
    auto *proxyFila = static_cast<wl_display *>(wl_proxy_create_wrapper(m_display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(proxyFila), m_fila);
    m_registro = wl_display_get_registry(proxyFila);
    wl_proxy_wrapper_destroy(proxyFila);
    wl_registry_add_listener(m_registro, &ouvinteRegistro, this);
    wl_display_roundtrip_queue(m_display, m_fila);
    if (!m_restricoes || !m_gerenteRelativo) return false;

    m_relativo = zwp_relative_pointer_manager_v1_get_relative_pointer(m_gerenteRelativo, wayland->pointer());
    zwp_relative_pointer_v1_add_listener(m_relativo, &ouvinteRelativo, this);

    // O Qt lê o socket do Wayland; aqui só despachamos o que chegou na nossa fila.
    m_despacho = new QTimer(this);
    m_despacho->setInterval(4);
    connect(m_despacho, &QTimer::timeout, this, [this] {
        wl_display_dispatch_queue_pending(m_display, m_fila);
    });
    m_despacho->start();
    wl_display_flush(m_display);
    return true;
}

void TravaPonteiro::_global(wl_registry *r, uint32_t nome, const char *interface, uint32_t) {
    if (strcmp(interface, zwp_pointer_constraints_v1_interface.name) == 0)
        m_restricoes = static_cast<zwp_pointer_constraints_v1 *>(
            wl_registry_bind(r, nome, &zwp_pointer_constraints_v1_interface, 1));
    else if (strcmp(interface, zwp_relative_pointer_manager_v1_interface.name) == 0)
        m_gerenteRelativo = static_cast<zwp_relative_pointer_manager_v1 *>(
            wl_registry_bind(r, nome, &zwp_relative_pointer_manager_v1_interface, 1));
}

bool TravaPonteiro::disponivel() const {
    return const_cast<TravaPonteiro *>(this)->iniciar();
}

wl_surface *TravaPonteiro::superficie() const {
    QWindow *w = m_janela->window()->windowHandle();
    QPlatformNativeInterface *nativo = QGuiApplication::platformNativeInterface();
    if (!w || !nativo) return nullptr;
    return static_cast<wl_surface *>(nativo->nativeResourceForWindow("surface", w));
}

// Retorna true se pediu a trava agora (o clique que a pediu não deve ir para a placa).
bool TravaPonteiro::travar() {
    if (m_preso) return false;  // já pedida (e o compositor ainda não confirmou ou recusou)
    if (!iniciar()) return false;
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    wl_surface *s = superficie();
    if (!s) return false;
    m_preso = zwp_pointer_constraints_v1_lock_pointer(m_restricoes, s, wayland->pointer(), nullptr,
                                                       ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_ONESHOT);
    zwp_locked_pointer_v1_add_listener(m_preso, &ouvinteTrava, this);
    wl_display_flush(m_display);
    return true;
}

void TravaPonteiro::soltar() {
    if (m_preso) {
        zwp_locked_pointer_v1_destroy(m_preso);
        m_preso = nullptr;
        wl_display_flush(m_display);
    }
    if (m_travado) {
        m_travado = false;
        emit mudou(false);
    }
}

void TravaPonteiro::_travou() {
    m_travado = true;
    emit mudou(true);
}

void TravaPonteiro::_destravou() {
    // O compositor soltou (ex.: Alt+Tab para outra janela). A trava "oneshot" acabou.
    soltar();
}

void TravaPonteiro::_relativo(double dx, double dy) {
    if (m_travado) emit movimento(dx, dy);
}
