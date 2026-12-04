// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonValue>
#include <QList>
#include <QString>

namespace qoc {

struct OutputIdentity {
    QString manufacturer;
    QString model;
    QString serial;
    QString port;

    bool hasEdid() const { return !manufacturer.isEmpty() || !model.isEmpty() || !serial.isEmpty(); }
    bool sameEdid(const OutputIdentity &other) const
    {
        return manufacturer == other.manufacturer && model == other.model && serial == other.serial;
    }

    QJsonValue toJson() const;
    // Accepts the object written by toJson() or a bare string, which is read as a port name
    // so shell.qml can say `output: "DP-1"`.
    static OutputIdentity fromJson(const QJsonValue &value);

    friend bool operator==(const OutputIdentity &, const OutputIdentity &) = default;
};

// Index into `connected` of the output that `wanted` refers to, or -1.
// EDID wins over the port name; the port only breaks ties between identical monitors,
// or stands in when either side has no EDID.
qsizetype matchOutput(const OutputIdentity &wanted, const QList<OutputIdentity> &connected);

} // namespace qoc
