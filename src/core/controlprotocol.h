// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <optional>

namespace qoc {

// One request per connection: the client writes the command name, an argument when the
// command takes one, and a newline; the server answers with one line and closes.
enum class ControlCommand { Toggle, Show, Hide, Status, ResetLayout, Reclaim, FocusNext, FocusPrev, Apps, ToggleApp };

struct ControlRequest {
    ControlCommand command;
    // Set exactly when the command takes an argument; never contains whitespace.
    QString argument;
    bool operator==(const ControlRequest &) const = default;
};

std::optional<ControlRequest> parseControlRequest(QStringView line);
QString controlRequestLine(const ControlRequest &request);
// Command names with an argument placeholder, for usage text.
QStringList controlCommandUsages();

QString controlSocketPath(const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment());

struct AppStatus {
    QString name;
    QString label;
    bool running = false;
};

// Reply lines. A client exits non-zero exactly when the reply starts with "error".
QString visibilityReply(bool visible);
// A one-line JSON array of {name, label, running}; an empty label is replaced by the name.
QString appsReply(const QList<AppStatus> &apps);
QString errorReply(const QString &message);
bool isErrorReply(QStringView reply);

} // namespace qoc
