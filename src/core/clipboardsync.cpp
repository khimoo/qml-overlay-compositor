// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboardsync.h"

#include <QCryptographicHash>
#include <QMimeData>

namespace qoc {

QStringList syncedMimeTypes()
{
    return {
        QStringLiteral("text/plain;charset=utf-8"),
        QStringLiteral("text/plain"),
        QStringLiteral("text/html"),
        QStringLiteral("text/uri-list"),
        QStringLiteral("image/png"),
    };
}

std::unique_ptr<QMimeData> copySyncable(const QMimeData &source)
{
    auto copy = std::make_unique<QMimeData>();
    bool any = false;
    for (const QString &mime : syncedMimeTypes()) {
        if (!source.hasFormat(mime))
            continue;
        copy->setData(mime, source.data(mime));
        any = true;
    }
    return any ? std::move(copy) : nullptr;
}

QByteArray clipboardFingerprint(const QMimeData &data)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QString &mime : syncedMimeTypes()) {
        if (!data.hasFormat(mime))
            continue;
        const QByteArray bytes = data.data(mime);
        hash.addData(mime.toUtf8());
        hash.addData(QByteArray::number(bytes.size()));
        hash.addData(bytes);
    }
    return hash.result();
}

bool ClipboardLoopGuard::shouldForward(ClipboardSide from, const QByteArray &fingerprint)
{
    QByteArray &written = m_written[int(from)];
    const bool echo = !written.isEmpty() && written == fingerprint;
    // An echo arrives at most once; a later identical copy by the user is a real change.
    written.clear();
    return !echo;
}

void ClipboardLoopGuard::wrote(ClipboardSide to, const QByteArray &fingerprint)
{
    m_written[int(to)] = fingerprint;
}

} // namespace qoc
