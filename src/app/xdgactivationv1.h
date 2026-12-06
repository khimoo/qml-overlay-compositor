// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWaylandCompositorExtensionTemplate>

#include "qwayland-server-xdg-activation-v1.h"

class QWaylandCompositor;
class QWaylandSurface;

class XdgActivationV1 : public QWaylandCompositorExtensionTemplate<XdgActivationV1>,
                        public QtWaylandServer::xdg_activation_v1
{
    Q_OBJECT

public:
    explicit XdgActivationV1(QWaylandCompositor *compositor);
    void initialize() override;

signals:
    void activationRequested(QWaylandSurface *surface);

protected:
    void xdg_activation_v1_destroy(Resource *resource) override;
    void xdg_activation_v1_get_activation_token(Resource *resource, uint32_t id) override;
    void xdg_activation_v1_activate(Resource *, const QString &token, wl_resource *surface) override;

private:
    const QString m_unmappedTokenPrefix;
};
