// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointF>
#include <QQmlEngine>

// Follows the pressed pointer on the virtual desktop until it is released, whichever overlay
// window the events arrive at.
//
// A card dragged onto another output is reparented into that output's window, which cancels
// the DragHandler that started the drag. Wayland meanwhile keeps sending the rest of the drag
// to the window that saw the press, with coordinates past its edges, so the drag is followed
// from an application-wide event filter rather than from any item.
class PointerTracker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)

public:
    explicit PointerTracker(QObject *parent = nullptr);
    ~PointerTracker() override;

    bool isActive() const { return m_active; }
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

signals:
    void activeChanged();
    void moved(QPointF global);
    void released(QPointF global);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool m_active = false;
};
