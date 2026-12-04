// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "outputidentity.h"

#include <QMap>
#include <QProcessEnvironment>
#include <QString>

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

namespace layoutfile {

QString defaultPath(const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment());

QByteArray serialize(const Layout &layout);
// nullopt when the bytes are not a layout document; entries with missing fields are skipped.
std::optional<Layout> parse(const QByteArray &bytes);

struct LoadResult {
    Layout layout;
    bool corrupt = false;
    // Where a corrupt file was moved; empty if the move failed.
    QString quarantinedTo;
};
LoadResult load(const QString &path);

// Writes through a temporary file and rename, so readers see either the old or the new file.
bool save(const QString &path, const Layout &layout, QString *error = nullptr);

} // namespace layoutfile
} // namespace qoc
