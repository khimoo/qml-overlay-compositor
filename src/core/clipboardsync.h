// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QStringList>
#include <memory>

class QMimeData;

namespace qoc {

enum class ClipboardSide { Outer = 0, Inner = 1 };

QStringList syncedMimeTypes();

// A copy holding only the formats in syncedMimeTypes(); nullptr when none of them are present.
std::unique_ptr<QMimeData> copySyncable(const QMimeData &source);
QByteArray clipboardFingerprint(const QMimeData &data);

// Breaks the outer <-> inner echo: writing a selection into one side makes that side report
// a change, which must not be sent back.
class ClipboardLoopGuard
{
public:
    // A side reported a new selection. True when it should be copied to the other side.
    bool shouldForward(ClipboardSide from, const QByteArray &fingerprint);
    // We just wrote data with this fingerprint into `to`.
    void wrote(ClipboardSide to, const QByteArray &fingerprint);

private:
    QByteArray m_written[2];
};

} // namespace qoc
