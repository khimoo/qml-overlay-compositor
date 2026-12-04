// SPDX-License-Identifier: GPL-3.0-or-later
#include "cardgeometry.h"

#include <algorithm>

namespace qoc {

qsizetype outputAt(const QList<QRect> &outputs, QPoint global)
{
    for (qsizetype i = 0; i < outputs.size(); ++i) {
        if (outputs[i].contains(global))
            return i;
    }
    return -1;
}

QPoint clampToGrabbable(QPoint topLeft, QSize card, QSize area, int titleBarHeight)
{
    // std::clamp needs lo <= hi, which fails for outputs narrower than kGrabbableWidth.
    const int x = std::max(kGrabbableWidth - card.width(), std::min(topLeft.x(), area.width() - kGrabbableWidth));
    const int y = std::max(0, std::min(topLeft.y(), area.height() - titleBarHeight));
    return {x, y};
}

CardDragStep dragCard(const QList<QRect> &outputs, qsizetype current, QPoint global, QPoint grabOffset,
                      QSize card, int titleBarHeight)
{
    const qsizetype under = outputAt(outputs, global);
    const qsizetype output = under >= 0 ? under : current;
    const QRect geometry = outputs.value(output);
    const QPoint wanted = global - geometry.topLeft() - grabOffset;
    return {output, clampToGrabbable(wanted, card, geometry.size(), titleBarHeight)};
}

QRect fitInside(QRect rect, QSize area)
{
    const QSize size = rect.size().boundedTo(area);
    const int x = std::clamp(rect.x(), 0, area.width() - size.width());
    const int y = std::clamp(rect.y(), 0, area.height() - size.height());
    return {QPoint(x, y), size};
}

std::optional<CardPlacement> reclaimPlacement(const CardPlacement &placement, const QList<OutputIdentity> &connected,
                                              const OutputIdentity &target, QSize targetArea)
{
    const bool followsPrimary = !placement.output.hasEdid() && placement.output.port.isEmpty();
    if (followsPrimary || matchOutput(placement.output, connected) >= 0)
        return std::nullopt;
    const QRect fitted = fitInside({placement.x, placement.y, placement.w, placement.h}, targetArea);
    CardPlacement moved = placement;
    moved.output = target;
    moved.x = fitted.x();
    moved.y = fitted.y();
    moved.w = fitted.width();
    moved.h = fitted.height();
    return moved;
}

} // namespace qoc
