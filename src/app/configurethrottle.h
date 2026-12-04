// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "resizethrottle.h"

#include <QElapsedTimer>
#include <QQmlEngine>
#include <QTimer>

// QML face of qoc::ResizeThrottle: call request() on every pointer move of a resize drag and
// finish() on release; `configure` fires at the throttled rate, `finished` once at the end.
class ConfigureThrottle : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged)

public:
    explicit ConfigureThrottle(QObject *parent = nullptr);

    int interval() const { return m_interval; }
    void setInterval(int ms);

    Q_INVOKABLE void request(int width, int height);
    Q_INVOKABLE void finish();

signals:
    void intervalChanged();
    void configure(QSize size);
    void finished(QSize size);

private:
    void schedule();

    int m_interval = 50;
    qoc::ResizeThrottle m_throttle{50};
    QElapsedTimer m_clock;
    QTimer m_timer;
};
