// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSize>
#include <optional>

namespace qoc {

// Decides which sizes of an interactive resize become xdg_toplevel.configure events.
// At most one configure per interval; the newest size wins; the final size is never lost.
// Time is passed in so the policy can be tested without a clock.
class ResizeThrottle
{
public:
    explicit ResizeThrottle(qint64 intervalMs) : m_intervalMs(intervalMs) {}

    // Size to send now, or nullopt if it was held back for later.
    std::optional<QSize> request(QSize size, qint64 nowMs);
    // A held-back size whose turn has come.
    std::optional<QSize> poll(qint64 nowMs);
    // End of the interaction: the newest requested size, which the closing configure
    // (without the resizing state) must carry. nullopt if nothing was requested.
    std::optional<QSize> finish();

    // When poll() will next return a size; nullopt when nothing is held back.
    std::optional<qint64> nextDueMs() const;

private:
    std::optional<QSize> sendNow(QSize size, qint64 nowMs);

    qint64 m_intervalMs;
    std::optional<qint64> m_lastSentMs;
    std::optional<QSize> m_lastSent;
    std::optional<QSize> m_pending;
};

} // namespace qoc
