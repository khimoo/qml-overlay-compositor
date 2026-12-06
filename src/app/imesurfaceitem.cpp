// SPDX-License-Identifier: GPL-3.0-or-later
#include "imesurfaceitem.h"

#include "textinputmanagerv3.h"

#include <QGuiApplication>
#include <QInputMethod>
#include <QQuickWindow>
#include <QWaylandSeat>
#include <QWaylandXdgShell>
#include <QWheelEvent>
#include <private/qguiapplication_p.h>
#include <qpa/qplatforminputcontext.h>
#include <qpa/qplatformintegration.h>

ImeSurfaceItem::ImeSurfaceItem(QQuickItem *parent)
    : QWaylandQuickShellSurfaceItem(parent)
{
    setAutoCreatePopupItems(false);
    connect(this, &QWaylandQuickItem::surfaceChanged, this, [this] {
        watchTextInput();
        applyTextInputState(surface(), true);
    });
    connect(this, &QWaylandQuickShellSurfaceItem::shellSurfaceChanged, this, &ImeSurfaceItem::watchPopups);
    const auto refreshInput = [this] { applyTextInputState(surface(), true); };
    connect(this, &QQuickItem::activeFocusChanged, this, refreshInput);
    connect(this, &QQuickItem::windowChanged, this, [this, refreshInput](QQuickWindow *window) {
        disconnect(m_windowActiveConnection);
        if (window)
            m_windowActiveConnection = connect(window, &QWindow::activeChanged, this, refreshInput);
        refreshInput();
    });
}

void ImeSurfaceItem::setPopupHost(QQuickItem *host)
{
    if (m_popupHost == host)
        return;
    m_popupHost = host;
    emit popupHostChanged();
}

TextInputV3 *ImeSurfaceItem::activeTextInput() const
{
    return m_textInput ? m_textInput->activeFor(surface()) : nullptr;
}

void ImeSurfaceItem::watchTextInput()
{
    TextInputManagerV3 *manager = surface() ? TextInputManagerV3::findIn(surface()->compositor()) : nullptr;
    if (manager == m_textInput)
        return;
    if (m_textInput)
        disconnect(m_textInput, nullptr, this, nullptr);
    m_textInput = manager;
    if (m_textInput)
        connect(m_textInput, &TextInputManagerV3::stateCommitted, this, &ImeSurfaceItem::applyTextInputState);
}

void ImeSurfaceItem::applyTextInputState(QWaylandSurface *changed, bool enabledChanged)
{
    if (!changed || changed != surface())
        return;
    const bool enabled = activeTextInput() != nullptr;
    // QWaylandQuickItem resets this flag from Qt's own text-input implementations, which we
    // do not install, so it is set again after every change.
    setFlag(ItemAcceptsInputMethod, enabled);
    if (!hasActiveFocus() || !window() || !window()->isActive())
        return;
    // QWaylandQuickItem::updateInputMethod would clear the flag again; call the QQuickItem one.
    QQuickItem::updateInputMethod(Qt::ImQueryAll);
    if (enabledChanged) {
        // QWaylandInputContext only calls enableSurface/disableSurface inside setFocusObject()
        // and returns early when m_focusObject is unchanged. Nested clients enable text-input-v3
        // asynchronously after enter, so bounce setFocusObject to sync the host surface state.
        if (QGuiApplication::focusObject() == this) {
            if (auto *platform = QGuiApplicationPrivate::platformIntegration()) {
                if (auto *ic = platform->inputContext()) {
                    ic->setFocusObject(nullptr);
                    ic->setFocusObject(this);
                }
            }
        }
        if (enabled)
            QGuiApplication::inputMethod()->show();
        else
            QGuiApplication::inputMethod()->reset();
    }
}

QVariant ImeSurfaceItem::inputMethodQuery(Qt::InputMethodQuery query) const
{
    TextInputV3 *input = activeTextInput();
    if (!input)
        return QWaylandQuickShellSurfaceItem::inputMethodQuery(query);
    if (query == Qt::ImCursorRectangle) {
        const auto &rect = input->state().cursorRectangle;
        if (!rect)
            // QWaylandTextInputv3::updateState() only sends commit() when a queried field differs
            // from its empty default, so return a 1x1 fallback to ensure enable() is committed.
            return QRectF(0, 0, 1, 1);
        return QRectF(mapFromSurface(rect->topLeft()), mapFromSurface(QPointF(rect->x() + rect->width(), rect->y() + rect->height())));
    }
    return qoc::answerInputMethodQuery(input->state(), query);
}

void ImeSurfaceItem::inputMethodEvent(QInputMethodEvent *event)
{
    if (TextInputV3 *input = activeTextInput()) {
        input->sendInputMethodEvent(*event);
        event->accept();
        return;
    }
    QWaylandQuickShellSurfaceItem::inputMethodEvent(event);
}

void ImeSurfaceItem::wheelEvent(QWheelEvent *event)
{
    if (event->buttons() == Qt::NoButton && surface() && inputEventsEnabled() && inputRegionContains(event->position())) {
        auto *seat = compositor()->seatFor(event);
        // The resize cursor can claim hover delivery before the surface receives any motion.
        if (seat->mouseFocus() != view())
            seat->sendMouseMoveEvent(view(), mapToSurface(event->position()), mapToScene(event->position()));
    }
    QWaylandQuickShellSurfaceItem::wheelEvent(event);
}

void ImeSurfaceItem::watchPopups()
{
    disconnect(m_popupConnection);
    auto *xdgSurface = qobject_cast<QWaylandXdgSurface *>(shellSurface());
    if (!xdgSurface)
        return;
    m_popupConnection = connect(xdgSurface->shell(), &QWaylandXdgShell::popupCreated, this,
                                [this, xdgSurface](QWaylandXdgPopup *popup, QWaylandXdgSurface *popupSurface) {
                                    if (popup->parentXdgSurface() == xdgSurface)
                                        createPopupItem(popup, popupSurface);
                                });
}

void ImeSurfaceItem::createPopupItem(QWaylandXdgPopup *, QWaylandXdgSurface *xdgSurface)
{
    auto *item = new ImeSurfaceItem(m_popupHost ? m_popupHost.data() : this);
    item->setShellSurface(xdgSurface);
    connect(item, &QWaylandQuickItem::surfaceDestroyed, item, &QObject::deleteLater);
}
