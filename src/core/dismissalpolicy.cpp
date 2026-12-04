// SPDX-License-Identifier: GPL-3.0-or-later
#include "dismissalpolicy.h"

namespace qoc {

bool shouldDismissForKey(QKeyCombination key, bool autoRepeat, bool focusInCard,
                         std::optional<QKeyCombination> emergencyShortcut)
{
    if (autoRepeat)
        return false;
    return emergencyShortcut == key || (!focusInCard && key == QKeyCombination(Qt::Key_Escape));
}

void BackgroundClick::press(QPointF position, bool onBackground, bool cardInteracting)
{
    if (onBackground && !cardInteracting)
        m_press = position;
    else
        cancel();
}

void BackgroundClick::move(QPointF position, qreal dragDistance)
{
    if (m_press && (position - *m_press).manhattanLength() >= dragDistance)
        cancel();
}

bool BackgroundClick::release(QPointF position, qreal dragDistance, bool onBackground, bool cardInteracting)
{
    move(position, dragDistance);
    const bool dismiss = pending() && onBackground && !cardInteracting;
    cancel();
    return dismiss;
}

} // namespace qoc
