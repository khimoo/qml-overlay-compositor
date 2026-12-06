// SPDX-License-Identifier: GPL-3.0-or-later
#include "layoutfile.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

QString qoc::windowCardId(const QString &appId, const QString &title, const QStringList &inUse)
{
    const QString base = !appId.isEmpty() ? appId : !title.isEmpty() ? title : QStringLiteral("window");
    QString id = base;
    for (qsizetype slot = 2; inUse.contains(id); ++slot)
        id = base + u'#' + QString::number(slot);
    return id;
}

namespace qoc::layoutfile {

namespace {
constexpr int kVersion = 1;
const QLatin1StringView kCards("cards");
const QLatin1StringView kDisabledApps("disabledApps");
const QLatin1StringView kVersionKey("version");

QStringList normalizeDisabledApps(const QStringList &apps)
{
    QSet<QString> unique;
    for (const QString &app : apps) {
        if (!app.isEmpty())
            unique.insert(app);
    }
    QStringList sorted(unique.cbegin(), unique.cend());
    sorted.sort();
    return sorted;
}
} // namespace

QString defaultPath(const QProcessEnvironment &env)
{
    QString base = env.value(QStringLiteral("XDG_STATE_HOME"));
    // The XDG spec says relative values are invalid and must be ignored.
    if (base.isEmpty() || QDir::isRelativePath(base))
        base = env.value(QStringLiteral("HOME")) + QStringLiteral("/.local/state");
    return base + QStringLiteral("/qml-overlay-compositor/layout.json");
}

QByteArray serialize(const Layout &layout, const QStringList &disabledApps)
{
    QJsonObject cards;
    for (auto it = layout.cbegin(); it != layout.cend(); ++it) {
        const CardPlacement &p = it.value();
        cards.insert(it.key(), QJsonObject{
            {QStringLiteral("output"), p.output.toJson()},
            {QStringLiteral("x"), p.x},
            {QStringLiteral("y"), p.y},
            {QStringLiteral("w"), p.w},
            {QStringLiteral("h"), p.h},
            {QStringLiteral("z"), p.z},
        });
    }
    QJsonObject root{{kVersionKey, kVersion}, {kCards, cards}};
    const QStringList normalized = normalizeDisabledApps(disabledApps);
    if (!normalized.isEmpty()) {
        QJsonArray arr;
        for (const QString &name : normalized)
            arr.append(name);
        root.insert(kDisabledApps, arr);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

std::optional<Layout> parse(const QByteArray &bytes, QStringList *disabledApps)
{
    if (disabledApps)
        disabledApps->clear();
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;
    const QJsonObject root = doc.object();
    if (root.value(kVersionKey).toInt() != kVersion || !root.value(kCards).isObject())
        return std::nullopt;

    Layout layout;
    const QJsonObject cards = root.value(kCards).toObject();
    for (auto it = cards.begin(); it != cards.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        const bool complete = o.contains(QLatin1StringView("x")) && o.contains(QLatin1StringView("y"))
            && o.value(QLatin1StringView("w")).toInt() > 0 && o.value(QLatin1StringView("h")).toInt() > 0;
        if (!complete)
            continue;
        layout.insert(it.key(), CardPlacement{
            .output = OutputIdentity::fromJson(o.value(QLatin1StringView("output"))),
            .x = o.value(QLatin1StringView("x")).toInt(),
            .y = o.value(QLatin1StringView("y")).toInt(),
            .w = o.value(QLatin1StringView("w")).toInt(),
            .h = o.value(QLatin1StringView("h")).toInt(),
            .z = o.value(QLatin1StringView("z")).toInt(),
        });
    }
    if (disabledApps && root.value(kDisabledApps).isArray()) {
        QStringList parsed;
        for (const QJsonValue &v : root.value(kDisabledApps).toArray()) {
            if (v.isString())
                parsed.append(v.toString());
        }
        *disabledApps = normalizeDisabledApps(parsed);
    }
    return layout;
}

LoadResult load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QStringList disabledApps;
    if (auto layout = parse(file.readAll(), &disabledApps))
        return {.layout = *layout, .disabledApps = disabledApps};
    file.close();
    // Keep the unreadable file for the user instead of overwriting it on the next save.
    const QString aside = path + QStringLiteral(".corrupt-")
        + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddThhmmss"));
    return {.corrupt = true, .quarantinedTo = QFile::rename(path, aside) ? aside : QString()};
}

bool save(const QString &path, const Layout &layout, QString *error, const QStringList &disabledApps)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error)
            *error = QStringLiteral("cannot create directory for %1").arg(path);
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.write(serialize(layout, disabledApps));
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

} // namespace qoc::layoutfile
