// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dismissalpolicy.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>

class OverlayRuntime;
class QMouseEvent;
class QPointingDevice;
class QQuickItem;
class QQuickWindow;

// Applies the dismissal policy to window events and shields Wayland items during card gestures.
class OverlayDismissalFilter : public QObject
{
public:
    explicit OverlayDismissalFilter(OverlayRuntime &runtime);

    void watchWindow(QQuickWindow *window, QQuickItem *canvas);
    void setCardInteracting(QObject *card, bool active);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool handleMouse(QQuickWindow *window, QQuickItem *canvas, const QMouseEvent &event);
    void cancelClick();
    void forgetCard(QObject *card);

    OverlayRuntime &m_runtime;
    QHash<QQuickWindow *, QPointer<QQuickItem>> m_canvases;
    QSet<QObject *> m_interactingCards;
    QPointer<QQuickWindow> m_pressWindow;
    const QPointingDevice *m_pressDevice = nullptr;
    qoc::BackgroundClick m_click;
};
