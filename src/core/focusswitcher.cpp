// SPDX-License-Identifier: GPL-3.0-or-later
#include "focusswitcher.h"

namespace qoc {

namespace {
bool isModifierKey(int key)
{
    switch (key) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Meta:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
    case Qt::Key_Hyper_L:
    case Qt::Key_Hyper_R:
        return true;
    default:
        return false;
    }
}

bool isSuperKey(int key)
{
    return key == Qt::Key_Meta || key == Qt::Key_Super_L || key == Qt::Key_Super_R;
}
} // namespace

bool endsFocusCycle(QEvent::Type type, int key, bool autoRepeat)
{
    switch (type) {
    case QEvent::MouseButtonPress:
        return true;
    case QEvent::KeyPress:
        return !autoRepeat && !isModifierKey(key);
    case QEvent::KeyRelease:
        return !autoRepeat && isSuperKey(key);
    default:
        return false;
    }
}

QList<CardKey> FocusSwitcher::order(const QList<CardKey> &live) const
{
    QList<CardKey> result;
    for (CardKey card : m_recent) {
        if (live.contains(card))
            result << card;
    }
    for (CardKey card : live) {
        if (!result.contains(card))
            result << card;
    }
    return result;
}

std::optional<CardKey> FocusSwitcher::step(const QList<CardKey> &live, int direction,
                                           std::optional<CardKey> current, qint64 nowMs)
{
    poll(nowMs);
    const QList<CardKey> cards = order(live);
    if (cards.isEmpty())
        return std::nullopt;
    const qsizetype n = cards.size();
    const qsizetype at = current ? cards.indexOf(*current) : -1;
    const qsizetype next = at < 0 ? (direction > 0 ? 0 : n - 1) : ((at + (direction > 0 ? 1 : -1)) % n + n) % n;
    m_selected = cards.at(next);
    m_lastStepMs = nowMs;
    return m_selected;
}

void FocusSwitcher::commit()
{
    if (!m_selected)
        return;
    const CardKey card = *m_selected;
    m_selected.reset();
    use(card);
}

bool FocusSwitcher::poll(qint64 nowMs)
{
    const auto due = commitDueMs();
    if (!due || nowMs < *due)
        return false;
    commit();
    return true;
}

std::optional<qint64> FocusSwitcher::commitDueMs() const
{
    if (!m_selected)
        return std::nullopt;
    return m_lastStepMs + kIdleCommitMs;
}

void FocusSwitcher::use(CardKey card)
{
    commit();
    m_recent.removeAll(card);
    m_recent.prepend(card);
}

void FocusSwitcher::forget(CardKey card)
{
    m_recent.removeAll(card);
    if (m_selected == card)
        m_selected.reset();
}

} // namespace qoc
