// SPDX-License-Identifier: GPL-3.0-or-later
#include "textinputmanagerv3.h"

#include <QInputMethodEvent>
#include <QWaylandClient>
#include <QWaylandCompositor>

namespace {
constexpr int kProtocolVersion = 1;
}

TextInputV3::TextInputV3(TextInputManagerV3 *manager, wl_client *client, uint32_t id, int version)
    : zwp_text_input_v3(client, int(id), version)
    , m_manager(manager)
{
}

void TextInputV3::enter(QWaylandSurface *surface)
{
    if (m_entered == surface)
        return;
    leave();
    m_entered = surface;
    send_enter(surface->resource());
}

void TextInputV3::leave()
{
    if (!m_entered)
        return;
    QWaylandSurface *old = m_entered;
    send_leave(old->resource());
    m_entered = nullptr;
    const bool wasEnabled = m_model.current().enabled;
    m_model.leave();
    m_shownPreedit.clear();
    if (wasEnabled && m_manager)
        emit m_manager->stateCommitted(old, true);
}

void TextInputV3::sendInputMethodEvent(const QInputMethodEvent &event)
{
    const qoc::TextInputV3Events out = qoc::translateInputMethodEvent(event, m_model.current(), m_shownPreedit);
    if (out.deleteSurrounding)
        send_delete_surrounding_text(out.deleteSurrounding->first, out.deleteSurrounding->second);
    if (out.commitString)
        send_commit_string(*out.commitString);
    if (out.preedit)
        send_preedit_string(out.preedit->text, out.preedit->cursorBegin, out.preedit->cursorEnd);
    m_shownPreedit = out.preedit ? out.preedit->text : QString();
    if (out.needsDone)
        send_done(m_model.serial());
}

void TextInputV3::zwp_text_input_v3_destroy_resource(Resource *)
{
    if (m_manager)
        m_manager->forget(this);
    delete this;
}

void TextInputV3::zwp_text_input_v3_destroy(Resource *resource)
{
    wl_resource_destroy(resource->handle);
}

void TextInputV3::zwp_text_input_v3_enable(Resource *)
{
    m_model.enable();
}

void TextInputV3::zwp_text_input_v3_disable(Resource *)
{
    m_model.disable();
}

void TextInputV3::zwp_text_input_v3_set_surrounding_text(Resource *, const QString &text, int32_t cursor, int32_t anchor)
{
    m_model.setSurroundingText(text, cursor, anchor);
}

void TextInputV3::zwp_text_input_v3_set_text_change_cause(Resource *, uint32_t cause)
{
    m_model.setTextChangeCause(cause);
}

void TextInputV3::zwp_text_input_v3_set_content_type(Resource *, uint32_t hint, uint32_t purpose)
{
    m_model.setContentType(hint, purpose);
}

void TextInputV3::zwp_text_input_v3_set_cursor_rectangle(Resource *, int32_t x, int32_t y, int32_t width, int32_t height)
{
    m_model.setCursorRectangle(QRect(x, y, width, height));
}

void TextInputV3::zwp_text_input_v3_commit(Resource *)
{
    const auto result = m_model.commit();
    if (m_manager)
        m_manager->notifyCommitted(this, result.enabledChanged);
}

TextInputManagerV3::TextInputManagerV3(QWaylandCompositor *compositor)
    : QWaylandCompositorExtensionTemplate<TextInputManagerV3>(compositor)
{
}

TextInputManagerV3::~TextInputManagerV3()
{
    // Client objects can outlive the global during compositor teardown.
    for (TextInputV3 *input : std::as_const(m_inputs))
        input->detachManager();
}

void TextInputManagerV3::initialize()
{
    QWaylandCompositorExtensionTemplate::initialize();
    auto *compositor = static_cast<QWaylandCompositor *>(extensionContainer());
    init(compositor->display(), kProtocolVersion);
}

void TextInputManagerV3::setFocus(QWaylandSurface *surface)
{
    m_focus = surface;
    for (TextInputV3 *input : std::as_const(m_inputs)) {
        if (surface && surface->client() && surface->client()->client() == input->client())
            input->enter(surface);
        else
            input->leave();
    }
}

TextInputV3 *TextInputManagerV3::activeFor(const QWaylandSurface *surface) const
{
    for (TextInputV3 *input : m_inputs) {
        if (surface && input->enteredSurface() == surface && input->state().enabled)
            return input;
    }
    return nullptr;
}

void TextInputManagerV3::notifyCommitted(TextInputV3 *input, bool enabledChanged)
{
    if (QWaylandSurface *surface = input->enteredSurface())
        emit stateCommitted(surface, enabledChanged);
}

void TextInputManagerV3::forget(TextInputV3 *input)
{
    m_inputs.removeOne(input);
    if (QWaylandSurface *surface = input->enteredSurface(); surface && input->state().enabled)
        emit stateCommitted(surface, true);
}

void TextInputManagerV3::zwp_text_input_manager_v3_get_text_input(Resource *resource, uint32_t id, struct ::wl_resource *)
{
    auto *input = new TextInputV3(this, resource->client(), id, resource->version());
    m_inputs.append(input);
    if (m_focus && m_focus->client() && m_focus->client()->client() == input->client())
        input->enter(m_focus);
}
