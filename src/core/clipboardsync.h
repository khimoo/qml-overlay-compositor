// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QStringList>
#include <memory>

class QMimeData;

namespace qoc {

QStringList syncedMimeTypes();

// A copy holding only the formats in syncedMimeTypes(); nullptr when none of them are present.
// Text always carries text/plain;charset=utf-8, which Qt's Wayland clipboard folds into
// text/plain when it reads the outer selection.
std::unique_ptr<QMimeData> copySyncable(const QMimeData &source);
// Equal for selections whose copySyncable() copies are equal.
QByteArray clipboardFingerprint(const QMimeData &data);

// Breaks the outer <-> inner echo by remembering the content both sides already hold.
// Each write is reported back by the side it went to, by a Wayland outer clipboard even twice.
class ClipboardLoopGuard
{
public:
    // A side reported a selection with this fingerprint. True when it should be copied to the
    // other side.
    bool shouldForward(const QByteArray &fingerprint);

private:
    QByteArray m_synced;
};

} // namespace qoc
