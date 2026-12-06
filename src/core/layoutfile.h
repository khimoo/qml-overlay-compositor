// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "outputidentity.h"

#include <QMap>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace qoc {

struct CardPlacement {
    OutputIdentity output;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int z = 0;

    friend bool operator==(const CardPlacement &, const CardPlacement &) = default;
};

// Card id -> placement. Ordered so the file diffs cleanly between saves.
using Layout = QMap<QString, CardPlacement>;

// Take the lowest free slot; never renumber existing cards when one closes.
QString windowCardId(const QString &appId, const QString &title, const QStringList &inUse);

namespace layoutfile {

QString defaultPath(const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment());

QByteArray serialize(const Layout &layout, const QStringList &disabledApps = {});
// nullopt when the bytes are not a layout document; entries with missing fields are skipped.
std::optional<Layout> parse(const QByteArray &bytes, QStringList *disabledApps = nullptr);

struct LoadResult {
    Layout layout;
    QStringList disabledApps;
    bool corrupt = false;
    // Where a corrupt file was moved; empty if the move failed.
    QString quarantinedTo;
};
LoadResult load(const QString &path);

// Writes through a temporary file and rename, so readers see either the old or the new file.
bool save(const QString &path, const Layout &layout, QString *error = nullptr,
          const QStringList &disabledApps = {});

} // namespace layoutfile
} // namespace qoc
