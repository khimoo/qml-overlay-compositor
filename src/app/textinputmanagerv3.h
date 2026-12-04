// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "textinputv3.h"

#include <QPointer>
#include <QWaylandCompositorExtensionTemplate>
#include <QWaylandSurface>

#include "qwayland-server-text-input-unstable-v3.h"

class QInputMethodEvent;
class QWaylandCompositor;
class TextInputManagerV3;

// One zwp_text_input_v3 object of one client.
class TextInputV3 : public QtWaylandServer::zwp_text_input_v3
{
public:
    TextInputV3(TextInputManagerV3 *manager, wl_client *client, uint32_t id, int version);

    wl_client *client() const { return resource()->client(); }
    QWaylandSurface *enteredSurface() const { return m_entered; }
    const qoc::TextInputV3State &state() const { return m_model.current(); }

    void enter(QWaylandSurface *surface);
    void leave();
    void sendInputMethodEvent(const QInputMethodEvent &event);
    void detachManager() { m_manager = nullptr; }

protected:
    void zwp_text_input_v3_destroy_resource(Resource *) override;
    void zwp_text_input_v3_destroy(Resource *resource) override;
    void zwp_text_input_v3_enable(Resource *) override;
    void zwp_text_input_v3_disable(Resource *) override;
    void zwp_text_input_v3_set_surrounding_text(Resource *, const QString &text, int32_t cursor, int32_t anchor) override;
    void zwp_text_input_v3_set_text_change_cause(Resource *, uint32_t cause) override;
    void zwp_text_input_v3_set_content_type(Resource *, uint32_t hint, uint32_t purpose) override;
    void zwp_text_input_v3_set_cursor_rectangle(Resource *, int32_t x, int32_t y, int32_t width, int32_t height) override;
    void zwp_text_input_v3_commit(Resource *) override;

private:
    TextInputManagerV3 *m_manager;
    QPointer<QWaylandSurface> m_entered;
    qoc::TextInputV3Model m_model;
    QString m_shownPreedit;
};

// zwp_text_input_manager_v3 global. Tracks the seat's keyboard focus to send enter/leave,
// and tells surface items when a client's text input state changes.
class TextInputManagerV3 : public QWaylandCompositorExtensionTemplate<TextInputManagerV3>,
                           public QtWaylandServer::zwp_text_input_manager_v3
{
    Q_OBJECT
public:
    explicit TextInputManagerV3(QWaylandCompositor *compositor);
    ~TextInputManagerV3() override;

    void initialize() override;
    void setFocus(QWaylandSurface *surface);

    // The text input that is entered on `surface` and enabled, if any.
    TextInputV3 *activeFor(const QWaylandSurface *surface) const;

    void notifyCommitted(TextInputV3 *input, bool enabledChanged);
    void forget(TextInputV3 *input);

signals:
    void stateCommitted(QWaylandSurface *surface, bool enabledChanged);

protected:
    void zwp_text_input_manager_v3_get_text_input(Resource *resource, uint32_t id, struct ::wl_resource *seat) override;

private:
    QList<TextInputV3 *> m_inputs;
    QPointer<QWaylandSurface> m_focus;
};
