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
    const QString utf8Text = QStringLiteral("text/plain;charset=utf-8");
    const QString plainText = QStringLiteral("text/plain");
    if (!copy->hasFormat(utf8Text) && copy->hasFormat(plainText))
        copy->setData(utf8Text, copy->data(plainText));
    return any ? std::move(copy) : nullptr;
}

QByteArray clipboardFingerprint(const QMimeData &data)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (const auto copy = copySyncable(data)) {
        for (const QString &mime : syncedMimeTypes()) {
            if (!copy->hasFormat(mime))
                continue;
            const QByteArray bytes = copy->data(mime);
            hash.addData(mime.toUtf8());
            hash.addData(QByteArray::number(bytes.size()));
            hash.addData(bytes);
        }
    }
    return hash.result();
}

bool ClipboardLoopGuard::shouldForward(const QByteArray &fingerprint)
{
    if (fingerprint == m_synced)
        return false;
    m_synced = fingerprint;
    return true;
}

} // namespace qoc
