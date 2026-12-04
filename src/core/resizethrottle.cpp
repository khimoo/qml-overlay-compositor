// SPDX-License-Identifier: GPL-3.0-or-later
#include "resizethrottle.h"

namespace qoc {

std::optional<QSize> ResizeThrottle::sendNow(QSize size, qint64 nowMs)
{
    m_pending.reset();
    m_lastSentMs = nowMs;
    m_lastSent = size;
    return size;
}

std::optional<QSize> ResizeThrottle::request(QSize size, qint64 nowMs)
{
    if (size == m_lastSent && !m_pending)
        return std::nullopt;
    if (!m_lastSentMs || nowMs - *m_lastSentMs >= m_intervalMs)
        return sendNow(size, nowMs);
    m_pending = size;
    return std::nullopt;
}

std::optional<QSize> ResizeThrottle::poll(qint64 nowMs)
{
    if (!m_pending || nowMs - *m_lastSentMs < m_intervalMs)
        return std::nullopt;
    return sendNow(*m_pending, nowMs);
}

std::optional<QSize> ResizeThrottle::finish()
{
    const std::optional<QSize> last = m_pending ? m_pending : m_lastSent;
    *this = ResizeThrottle(m_intervalMs);
    return last;
}

std::optional<qint64> ResizeThrottle::nextDueMs() const
{
    if (!m_pending)
        return std::nullopt;
    return *m_lastSentMs + m_intervalMs;
}

} // namespace qoc
