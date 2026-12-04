// SPDX-License-Identifier: GPL-3.0-or-later
#include "pointertracker.h"

#include "overlayruntime.h"

#include <QCoreApplication>
#include <QPointerEvent>
#include <QWindow>

PointerTracker::PointerTracker(QObject *parent)
    : QObject(parent)
{
}

PointerTracker::~PointerTracker()
{
    if (m_active)
        qApp->removeEventFilter(this);
}

void PointerTracker::start()
{
    if (m_active)
        return;
    m_active = true;
    qApp->installEventFilter(this);
    emit activeChanged();
}

void PointerTracker::stop()
{
    if (!m_active)
        return;
    m_active = false;
    qApp->removeEventFilter(this);
    emit activeChanged();
}

bool PointerTracker::eventFilter(QObject *watched, QEvent *event)
{
    const bool move = event->type() == QEvent::MouseMove || event->type() == QEvent::TouchUpdate;
    const bool end = event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::TouchEnd
        || event->type() == QEvent::TouchCancel;
    if (!move && !end)
        return false;
    const auto *window = qobject_cast<QWindow *>(watched);
    QScreen *screen = window ? OverlayRuntime::instance()->overlayScreen(window) : nullptr;
    if (!screen)
        return false;
    auto *pointer = static_cast<QPointerEvent *>(event);
    if (pointer->pointCount() == 0)
        return false;
    if (event->type() == QEvent::MouseButtonRelease && static_cast<const QMouseEvent *>(event)->buttons() != Qt::NoButton)
        return false;

    // Overlay windows cover their whole screen, so window coordinates are screen-local.
    const QPointF global = screen->geometry().topLeft() + pointer->point(0).position();
    if (move) {
        emit moved(global);
    } else {
        stop();
        emit released(global);
    }
    return false;
}
