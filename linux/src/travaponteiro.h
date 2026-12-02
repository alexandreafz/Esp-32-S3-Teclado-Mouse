// Esp-32-S3-Teclado-Mouse — app para Linux
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// Prende o cursor do PC na janela (Wayland) e entrega o movimento "puro" do mouse, sem bordas:
// é o que os jogos e as máquinas virtuais fazem. Usa os protocolos pointer-constraints e
// relative-pointer do compositor (KWin, Mutter e outros).
#pragma once

#include <QObject>

class QTimer;
class QWidget;
struct wl_display;
struct wl_event_queue;
struct wl_registry;
struct wl_surface;
struct zwp_pointer_constraints_v1;
struct zwp_relative_pointer_manager_v1;
struct zwp_relative_pointer_v1;
struct zwp_locked_pointer_v1;

class TravaPonteiro : public QObject {
    Q_OBJECT

public:
    explicit TravaPonteiro(QWidget *janela, QObject *pai = nullptr);
    ~TravaPonteiro() override;

    /** O compositor permite prender o cursor? (false no X11 ou sem os protocolos) */
    bool disponivel() const;
    bool travado() const { return m_travado; }

    bool travar();
    void soltar();

signals:
    /** Movimento do mouse enquanto preso (sem a aceleração do PC). */
    void movimento(double dx, double dy);
    void mudou(bool travado);

    // ---- uso interno (chamados pelos listeners do Wayland) ----
public:
    void _global(wl_registry *r, uint32_t nome, const char *interface, uint32_t versao);
    void _travou();
    void _destravou();
    void _relativo(double dx, double dy);

private:
    bool iniciar();
    wl_surface *superficie() const;

    QWidget *m_janela;
    bool m_iniciado = false;
    bool m_travado = false;
    wl_display *m_display = nullptr;
    wl_event_queue *m_fila = nullptr;
    wl_registry *m_registro = nullptr;
    zwp_pointer_constraints_v1 *m_restricoes = nullptr;
    zwp_relative_pointer_manager_v1 *m_gerenteRelativo = nullptr;
    zwp_relative_pointer_v1 *m_relativo = nullptr;
    zwp_locked_pointer_v1 *m_preso = nullptr;
    QTimer *m_despacho = nullptr;
};
