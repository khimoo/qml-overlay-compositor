// SPDX-License-Identifier: GPL-3.0-or-later
#include "outputidentity.h"

#include <QJsonObject>

namespace qoc {

QJsonValue OutputIdentity::toJson() const
{
    return QJsonObject{
        {QStringLiteral("manufacturer"), manufacturer},
        {QStringLiteral("model"), model},
        {QStringLiteral("serial"), serial},
        {QStringLiteral("port"), port},
    };
}

OutputIdentity OutputIdentity::fromJson(const QJsonValue &value)
{
    if (value.isString())
        return {.port = value.toString()};
    const QJsonObject o = value.toObject();
    return {
        .manufacturer = o.value(QLatin1StringView("manufacturer")).toString(),
        .model = o.value(QLatin1StringView("model")).toString(),
        .serial = o.value(QLatin1StringView("serial")).toString(),
        .port = o.value(QLatin1StringView("port")).toString(),
    };
}

qsizetype matchOutput(const OutputIdentity &wanted, const QList<OutputIdentity> &connected)
{
    qsizetype samePort = -1;
    qsizetype firstEdidMatch = -1;
    for (qsizetype i = 0; i < connected.size(); ++i) {
        const OutputIdentity &c = connected[i];
        const bool portMatches = !wanted.port.isEmpty() && c.port == wanted.port;
        if (wanted.hasEdid() && c.hasEdid()) {
            if (!wanted.sameEdid(c))
                continue;
            if (portMatches)
                return i;
            if (firstEdidMatch < 0)
                firstEdidMatch = i;
        } else if (portMatches && samePort < 0) {
            samePort = i;
        }
    }
    return firstEdidMatch >= 0 ? firstEdidMatch : samePort;
}

} // namespace qoc
