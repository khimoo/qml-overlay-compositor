// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQmlEngine>
#include <QPointer>
#include <QPointerEvent>
#include <QtQuick/private/qquickdraghandler_p.h>

class ResizeDragHandler : public QQuickDragHandler
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickItem *resizeBody MEMBER m_resizeBody REQUIRED)

public:
    using QQuickDragHandler::QQuickDragHandler;

protected:
    bool approveGrabTransition(QPointerEvent *event, const QEventPoint &point, QObject *proposedGrabber) override
    {
        if (proposedGrabber == this && m_resizeBody && grabPermissions().testFlag(CanTakeOverFromItems)) {
            auto *grabber = qobject_cast<QQuickItem *>(event->exclusiveGrabber(point));
            if (grabber && (grabber == m_resizeBody || m_resizeBody->isAncestorOf(grabber)))
                return true;
        }
        return QQuickDragHandler::approveGrabTransition(event, point, proposedGrabber);
    }

    void handlePointerEventImpl(QPointerEvent *event) override
    {
        const bool mousePress = event->type() == QEvent::MouseButtonPress;
        const bool accepted = mousePress && event->point(0).isAccepted();
        QQuickDragHandler::handlePointerEventImpl(event);
        // Qt marks the press point accepted before the drag threshold, which skips the card body.
        if (mousePress)
            event->point(0).setAccepted(accepted);
    }

private:
    QPointer<QQuickItem> m_resizeBody;
};
