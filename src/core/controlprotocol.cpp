// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"

#include <QDir>
#include <array>
#include <utility>

namespace qoc {

namespace {
constexpr std::array<std::pair<ControlCommand, QLatin1StringView>, 8> kNames{{
    {ControlCommand::Toggle, QLatin1StringView("toggle")},
    {ControlCommand::Show, QLatin1StringView("show")},
    {ControlCommand::Hide, QLatin1StringView("hide")},
    {ControlCommand::Status, QLatin1StringView("status")},
    {ControlCommand::ResetLayout, QLatin1StringView("reset-layout")},
    {ControlCommand::Reclaim, QLatin1StringView("reclaim")},
    {ControlCommand::FocusNext, QLatin1StringView("focus-next")},
    {ControlCommand::FocusPrev, QLatin1StringView("focus-prev")},
}};
} // namespace

std::optional<ControlCommand> parseControlCommand(QStringView line)
{
    const QStringView word = line.trimmed();
    for (const auto &[command, name] : kNames) {
        if (word == name)
            return command;
    }
    return std::nullopt;
}

QString controlCommandName(ControlCommand command)
{
    for (const auto &[c, name] : kNames) {
        if (c == command)
            return name;
    }
    Q_UNREACHABLE_RETURN({});
}

QStringList controlCommandNames()
{
    QStringList names;
    for (const auto &[command, name] : kNames)
        names << name;
    return names;
}

QString controlSocketPath(const QProcessEnvironment &env)
{
    QString runtime = env.value(QStringLiteral("XDG_RUNTIME_DIR"));
    if (runtime.isEmpty())
        runtime = QDir::tempPath();
    return runtime + QStringLiteral("/qml-overlay-compositor/control.sock");
}

QString visibilityReply(bool visible)
{
    return visible ? QStringLiteral("visible") : QStringLiteral("hidden");
}

QString errorReply(const QString &message)
{
    return QStringLiteral("error: ") + message;
}

bool isErrorReply(QStringView reply)
{
    return reply.startsWith(QLatin1StringView("error"));
}

} // namespace qoc
