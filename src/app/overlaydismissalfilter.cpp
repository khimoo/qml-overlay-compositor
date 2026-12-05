// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlaydismissalfilter.h"

#include "overlayruntime.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleHints>
#include <QWaylandQuickItem>
#include <algorithm>

namespace {
bool focusInCard(const QQuickWindow &window, const QQuickItem &canvas)
{
    // Cards are the direct children of the canvas, including cards hosting client surfaces.
    for (auto *item = window.activeFocusItem(); item && item != &canvas; item = item->parentItem()) {
        if (item->parentItem() == &canvas)
            return true;
    }
    return false;
}

bool hitsCard(const QQuickItem &item, const QPointF &scenePosition)
{
    if (!item.isVisible())
        return false;
    const QPointF local = item.mapFromScene(scenePosition);
    if (item.clip() && !item.clipRect().contains(local))
        return false;
    if (item.contains(local))
        return true;
    // Resize handles and client popups can extend outside the card frame.
    return std::ranges::any_of(item.childItems(), [&](const auto *child) { return hitsCard(*child, scenePosition); });
}

bool onBackground(const QQuickItem &canvas, const QPointF &scenePosition)
{
    return canvas.contains(canvas.mapFromScene(scenePosition))
        && std::ranges::none_of(canvas.childItems(), [&](const auto *card) { return hitsCard(*card, scenePosition); });
}
} // namespace

OverlayDismissalFilter::OverlayDismissalFilter(OverlayRuntime &runtime)
    : m_runtime(runtime)
{
    connect(&runtime, &OverlayRuntime::visibleChanged, this, &OverlayDismissalFilter::cancelClick);
    qApp->installEventFilter(this);
}

void OverlayDismissalFilter::watchWindow(QQuickWindow *window, QQuickItem *canvas)
{
    m_canvases.insert(window, canvas);
    connect(window, &QObject::destroyed, this, [this, window] { m_canvases.remove(window); });
}

void OverlayDismissalFilter::setCardInteracting(QObject *card, bool active)
{
    if (active) {
        m_interactingCards.insert(card);
        connect(card, &QObject::destroyed, this, &OverlayDismissalFilter::forgetCard, Qt::UniqueConnection);
        cancelClick();
    } else {
        forgetCard(card);
        disconnect(card, &QObject::destroyed, this, &OverlayDismissalFilter::forgetCard);
    }
}

void OverlayDismissalFilter::forgetCard(QObject *card)
{
    m_interactingCards.remove(card);
}

void OverlayDismissalFilter::cancelClick()
{
    m_click.cancel();
    m_pressWindow.clear();
    m_pressDevice = nullptr;
}

bool OverlayDismissalFilter::handleMouse(QQuickWindow *window, QQuickItem *canvas, const QMouseEvent &event)
{
    const auto type = event.type();
    const QPointF position = event.position();
    if (type == QEvent::MouseButtonPress) {
        cancelClick();
        if (canvas)
            m_runtime.releaseOverlayFocusUnless(window);
        if (canvas && event.button() == Qt::LeftButton && event.buttons() == Qt::LeftButton) {
            m_click.press(position, onBackground(*canvas, position), !m_interactingCards.isEmpty());
            if (m_click.pending()) {
                m_pressWindow = window;
                m_pressDevice = event.pointingDevice();
            }
        }
        return false;
    }
    if (!m_click.pending())
        return false;
    if (!canvas || m_pressWindow != window || m_pressDevice != event.pointingDevice()) {
        cancelClick();
        return false;
    }
    const int dragDistance = QGuiApplication::styleHints()->startDragDistance();
    if (type == QEvent::MouseMove) {
        if (event.buttons() == Qt::LeftButton)
            m_click.move(position, dragDistance);
        else
            cancelClick();
        return false;
    }
    const bool dismiss = event.button() == Qt::LeftButton && event.buttons() == Qt::NoButton
        && m_click.release(position, dragDistance, onBackground(*canvas, position), !m_interactingCards.isEmpty());
    cancelClick();
    return dismiss;
}

bool OverlayDismissalFilter::eventFilter(QObject *watched, QEvent *event)
{
    const auto type = event->type();
    // Qt Quick can synthesize hover at frame time even with a card's DragHandler grabbing
    // the pointer. Filter at delivery to the Wayland item (including popups and subsurfaces),
    // not at the window, so the card handlers still see movement.
    if (!m_interactingCards.isEmpty()
        && (type == QEvent::MouseMove || type == QEvent::HoverEnter || type == QEvent::HoverMove)
        && qobject_cast<QWaylandQuickItem *>(watched)) {
        event->accept();
        return true;
    }

    auto *window = qobject_cast<QQuickWindow *>(watched);
    auto *canvas = window ? m_canvases.value(window).data() : nullptr;
    if (window && window == m_pressWindow && (type == QEvent::UngrabMouse || type == QEvent::Hide
                                              || type == QEvent::WindowDeactivate || type == QEvent::Leave)) {
        cancelClick();
    }
    if (!m_runtime.isVisible())
        return false;

    bool dismiss = false;
    switch (type) {
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress: {
        if (!canvas)
            return false;
        const auto &key = *static_cast<QKeyEvent *>(event);
        if (!qoc::shouldDismissForKey(key.keyCombination(), key.isAutoRepeat(), focusInCard(*window, *canvas),
                                     m_runtime.emergencyKey())) {
            return false;
        }
        // Reserve dismissal keys before Qt's shortcut map can take them; only hide on KeyPress.
        dismiss = type == QEvent::KeyPress;
        break;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease:
        // Only window-level events, not copies delivered to individual Quick items.
        if (!window || !handleMouse(window, canvas, *static_cast<QMouseEvent *>(event)))
            return false;
        dismiss = true;
        break;
    default:
        return false;
    }
    event->accept();
    if (dismiss)
        m_runtime.setVisible(false);
    return true;
}
