// SPDX-License-Identifier: GPL-3.0-or-later
#include "xdgactivationv1.h"

#include <QPointer>
#include <QUuid>
#include <QWaylandCompositor>
#include <QWaylandSurface>

#include <optional>

namespace {
class ActivationToken : public QtWaylandServer::xdg_activation_token_v1
{
public:
    ActivationToken(wl_client *client, uint32_t id, int version, const QString &unmappedTokenPrefix)
        : xdg_activation_token_v1(client, id, version)
        , m_unmappedTokenPrefix(unmappedTokenPrefix)
    {
    }

protected:
    void xdg_activation_token_v1_destroy(Resource *resource) override
    {
        wl_resource_destroy(resource->handle);
    }

    void xdg_activation_token_v1_destroy_resource(Resource *) override
    {
        delete this;
    }

    void xdg_activation_token_v1_set_serial(Resource *resource, uint32_t, wl_resource *) override
    {
        acceptsSetup(resource);
    }

    void xdg_activation_token_v1_set_app_id(Resource *resource, const QString &) override
    {
        acceptsSetup(resource);
    }

    void xdg_activation_token_v1_set_surface(Resource *resource, wl_resource *surface) override
    {
        if (acceptsSetup(resource))
            m_source = QWaylandSurface::fromResource(surface);
    }

    void xdg_activation_token_v1_commit(Resource *resource) override
    {
        if (!acceptsSetup(resource))
            return;
        m_committed = true;
        QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
        // Qt requests a token on show before the first buffer and may activate after mapping.
        if (m_source && (!*m_source || !m_source.value()->hasContent()))
            token.prepend(m_unmappedTokenPrefix);
        send_done(token);
    }

private:
    bool acceptsSetup(Resource *resource) const
    {
        if (!m_committed)
            return true;
        wl_resource_post_error(resource->handle, error_already_used, "activation token already committed");
        return false;
    }

    const QString m_unmappedTokenPrefix;
    std::optional<QPointer<QWaylandSurface>> m_source;
    bool m_committed = false;
};
} // namespace

XdgActivationV1::XdgActivationV1(QWaylandCompositor *compositor)
    : QWaylandCompositorExtensionTemplate<XdgActivationV1>(compositor)
    , m_unmappedTokenPrefix(QUuid::createUuid().toString(QUuid::WithoutBraces) + u':')
{
}

void XdgActivationV1::initialize()
{
    QWaylandCompositorExtensionTemplate::initialize();
    auto *compositor = static_cast<QWaylandCompositor *>(extensionContainer());
    init(compositor->display(), 1);
}

void XdgActivationV1::xdg_activation_v1_destroy(Resource *resource)
{
    wl_resource_destroy(resource->handle);
}

void XdgActivationV1::xdg_activation_v1_get_activation_token(Resource *resource, uint32_t id)
{
    new ActivationToken(resource->client(), id, resource->version(), m_unmappedTokenPrefix);
}

void XdgActivationV1::xdg_activation_v1_activate(Resource *, const QString &token, wl_resource *resource)
{
    if (token.startsWith(m_unmappedTokenPrefix))
        return;
    // D-Bus notification actions can arrive without a compositor-issued token.
    if (auto *surface = QWaylandSurface::fromResource(resource); surface && surface->hasContent())
        emit activationRequested(surface);
}
