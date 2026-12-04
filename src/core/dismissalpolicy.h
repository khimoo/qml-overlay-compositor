// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPointF>
#include <Qt>
#include <optional>

namespace qoc {

bool shouldDismissForKey(QKeyCombination key, bool autoRepeat, bool focusInCard,
                         std::optional<QKeyCombination> emergencyShortcut = std::nullopt);

// Tracks a single primary-button gesture in one overlay window. The caller supplies
// hit-test results and cancels on loss of the gesture or the start of a card interaction.
class BackgroundClick
{
public:
    void press(QPointF position, bool onBackground, bool cardInteracting);
    void move(QPointF position, qreal dragDistance);
    bool release(QPointF position, qreal dragDistance, bool onBackground, bool cardInteracting);
    void cancel() { m_press.reset(); }
    bool pending() const { return m_press.has_value(); }

private:
    std::optional<QPointF> m_press;
};

} // namespace qoc
