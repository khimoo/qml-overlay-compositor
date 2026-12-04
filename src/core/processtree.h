// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtGlobal>
#include <functional>

namespace qoc {

// Parent pid of `pid`, or 0 when unknown.
using ParentLookup = std::function<qint64(qint64)>;
qint64 procParentPid(qint64 pid);

// True when `pid` is `ancestor` or was started (directly or not) by it. Launchers such as
// Electron's zygote or shell wrappers make the window owner a child of the launched process.
bool isSameOrDescendant(qint64 pid, qint64 ancestor, const ParentLookup &parentOf = procParentPid);

} // namespace qoc
