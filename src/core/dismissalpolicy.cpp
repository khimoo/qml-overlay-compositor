// SPDX-License-Identifier: GPL-3.0-or-later
#include "dismissalpolicy.h"

namespace qoc {

bool shouldDismissForKey(int key, Qt::KeyboardModifiers modifiers, bool autoRepeat, EscapeFocus focus)
{
    if (key != Qt::Key_Escape || autoRepeat)
        return false;
    // The emergency chord does not depend on focus or the current pointer operation.
    return modifiers == Qt::MetaModifier || (modifiers == Qt::NoModifier && focus == EscapeFocus::Other);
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
