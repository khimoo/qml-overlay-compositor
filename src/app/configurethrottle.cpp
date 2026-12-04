// SPDX-License-Identifier: GPL-3.0-or-later
#include "configurethrottle.h"

ConfigureThrottle::ConfigureThrottle(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        if (const auto size = m_throttle.poll(m_clock.elapsed()))
            emit configure(*size);
        schedule();
    });
}

void ConfigureThrottle::setInterval(int ms)
{
    if (m_interval == ms)
        return;
    m_interval = ms;
    m_throttle = qoc::ResizeThrottle(ms);
    emit intervalChanged();
}

void ConfigureThrottle::request(int width, int height)
{
    if (const auto size = m_throttle.request(QSize(width, height), m_clock.elapsed()))
        emit configure(*size);
    schedule();
}

void ConfigureThrottle::finish()
{
    m_timer.stop();
    if (const auto size = m_throttle.finish())
        emit finished(*size);
}

void ConfigureThrottle::schedule()
{
    if (const auto due = m_throttle.nextDueMs())
        m_timer.start(int(qMax<qint64>(0, *due - m_clock.elapsed())));
}
