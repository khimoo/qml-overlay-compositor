// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "layoutfile.h"

#include <QList>
#include <QRect>
#include <optional>

namespace qoc {

// Outputs are given as their QScreen::geometry() on the virtual desktop. Each overlay window
// covers its whole output, so window coordinates are output-local.

// Index of the output that contains `global`, or -1 in a gap between outputs or past all of them.
qsizetype outputAt(const QList<QRect> &outputs, QPoint global);

// Width of the title bar that stays on screen, so a card dragged to an edge can be grabbed again.
inline constexpr int kGrabbableWidth = 60;

// `topLeft` limited so the title bar of a card of size `card` stays reachable on an output of size `area`.
QPoint clampToGrabbable(QPoint topLeft, QSize card, QSize area, int titleBarHeight);

struct CardDragStep {
    qsizetype output = -1;
    QPoint topLeft;

    friend bool operator==(const CardDragStep &, const CardDragStep &) = default;
};

// Where a dragged card goes with the pointer at `global`. `grabOffset` is the pressed point in
// card coordinates. The card follows the pointer onto whichever output it enters, and stays on
// `current` while the pointer is over no output.
CardDragStep dragCard(const QList<QRect> &outputs, qsizetype current, QPoint global, QPoint grabOffset,
                      QSize card, int titleBarHeight);

// `rect` moved, and shrunk where it is larger than `area`, to lie wholly inside an output of size `area`.
QRect fitInside(QRect rect, QSize area);

// The placement that brings a card on a disconnected output onto `target`, or nullopt when its
// output is connected. A placement without any output identity follows the primary output and
// so counts as connected.
std::optional<CardPlacement> reclaimPlacement(const CardPlacement &placement, const QList<OutputIdentity> &connected,
                                              const OutputIdentity &target, QSize targetArea);

} // namespace qoc
