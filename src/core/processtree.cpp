// SPDX-License-Identifier: GPL-3.0-or-later
#include "processtree.h"

#include <QFile>

namespace qoc {

qint64 procParentPid(qint64 pid)
{
    QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!stat.open(QIODevice::ReadOnly))
        return 0;
    // Field 2 (comm) may contain spaces and parentheses; the fields after the last ')' are fixed.
    const QByteArray line = stat.readAll();
    const qsizetype close = line.lastIndexOf(')');
    if (close < 0)
        return 0;
    const QList<QByteArray> fields = line.mid(close + 2).split(' ');
    return fields.size() > 1 ? fields[1].toLongLong() : 0;
}

bool isSameOrDescendant(qint64 pid, qint64 ancestor, const ParentLookup &parentOf)
{
    if (ancestor <= 0)
        return false;
    for (int depth = 0; pid > 1 && depth < 64; ++depth) {
        if (pid == ancestor)
            return true;
        pid = parentOf(pid);
    }
    return false;
}

} // namespace qoc
