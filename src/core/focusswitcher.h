// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QEvent>
#include <QList>
#include <optional>

namespace qoc {

// Identifies a card; the caller picks the values.
using CardKey = quintptr;

// Whether an input event in an overlay window ends a focus cycle: releasing Super, clicking,
// or pressing any key that is not a modifier. Modifier presses must not end it, since
// Super+Shift+Tab reaches the overlay as a Shift press between two steps.
bool endsFocusCycle(QEvent::Type type, int key, bool autoRepeat);

// Alt+Tab-style switching between cards in most-recently-used order. Steps only move a
// selection; the selected card moves to the front when the cycle is committed, so repeated
// steps walk further back instead of toggling between the two most recent cards.
// Time is passed in so the idle commit can be tested without a clock.
class FocusSwitcher
{
public:
    // Commits a cycle with no step for this long. The Super release that normally ends a cycle
    // can be consumed by the outer compositor.
    static constexpr qint64 kIdleCommitMs = 1500;

    // `live` in registration order, which also orders the cards never used so far.
    QList<CardKey> order(const QList<CardKey> &live) const;

    // Starts or continues a cycle from `current`, the focused card, or from outside the list
    // when nullopt: forward then selects the most recent card and backward the least recent.
    std::optional<CardKey> step(const QList<CardKey> &live, int direction, std::optional<CardKey> current,
                                qint64 nowMs);
    // Moves the selected card to the front and ends the cycle. No-op without a cycle.
    void commit();
    // Commits once kIdleCommitMs have passed since the last step. True if it committed.
    bool poll(qint64 nowMs);
    std::optional<qint64> commitDueMs() const;
    bool cycling() const { return m_selected.has_value(); }

    // The user chose `card` directly (click, default focus, new window): ends any cycle, then
    // moves `card` to the front.
    void use(CardKey card);
    void forget(CardKey card);

private:
    QList<CardKey> m_recent; // most recent first
    std::optional<CardKey> m_selected;
    qint64 m_lastStepMs = 0;
};

} // namespace qoc
