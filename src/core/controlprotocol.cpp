// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <array>

namespace qoc {

namespace {
struct CommandSpec {
    ControlCommand command;
    QLatin1StringView name;
    // Usage placeholder, or empty when the command takes no argument.
    QLatin1StringView argument;
};

constexpr std::array<CommandSpec, 10> kCommands{{
    {ControlCommand::Toggle, QLatin1StringView("toggle"), {}},
    {ControlCommand::Show, QLatin1StringView("show"), {}},
    {ControlCommand::Hide, QLatin1StringView("hide"), {}},
    {ControlCommand::Status, QLatin1StringView("status"), {}},
    {ControlCommand::ResetLayout, QLatin1StringView("reset-layout"), {}},
    {ControlCommand::Reclaim, QLatin1StringView("reclaim"), {}},
    {ControlCommand::FocusNext, QLatin1StringView("focus-next"), {}},
    {ControlCommand::FocusPrev, QLatin1StringView("focus-prev"), {}},
    {ControlCommand::Apps, QLatin1StringView("apps"), {}},
    {ControlCommand::ToggleApp, QLatin1StringView("toggle-app"), QLatin1StringView("<name>")},
}};

const CommandSpec &specOf(ControlCommand command)
{
    for (const CommandSpec &spec : kCommands) {
        if (spec.command == command)
            return spec;
    }
    Q_UNREACHABLE();
}
} // namespace

std::optional<ControlRequest> parseControlRequest(QStringView line)
{
    const QStringView text = line.trimmed();
    qsizetype space = 0;
    while (space < text.size() && !text.at(space).isSpace())
        ++space;
    const QStringView word = text.first(space);
    const QStringView argument = text.sliced(space).trimmed();
    for (const CommandSpec &spec : kCommands) {
        if (word != spec.name)
            continue;
        const bool wantsArgument = !spec.argument.isEmpty();
        if (wantsArgument != !argument.isEmpty())
            return std::nullopt;
        for (QChar c : argument) {
            if (c.isSpace())
                return std::nullopt;
        }
        return ControlRequest{spec.command, argument.toString()};
    }
    return std::nullopt;
}

QString controlRequestLine(const ControlRequest &request)
{
    const QString name = specOf(request.command).name;
    return request.argument.isEmpty() ? name : name + u' ' + request.argument;
}

QStringList controlCommandUsages()
{
    QStringList usages;
    for (const CommandSpec &spec : kCommands)
        usages << (spec.argument.isEmpty() ? QString(spec.name) : spec.name + u' ' + spec.argument);
    return usages;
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

QString appsReply(const QList<AppStatus> &apps)
{
    QJsonArray array;
    for (const AppStatus &app : apps) {
        array.append(QJsonObject{
            {QStringLiteral("name"), app.name},
            {QStringLiteral("label"), app.label.isEmpty() ? app.name : app.label},
            {QStringLiteral("running"), app.running},
        });
    }
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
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
