// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QProcessEnvironment>
#include <QString>
#include <optional>

namespace qoc {

// One request per connection: the client writes the command name and a newline,
// the server answers with one line and closes.
enum class ControlCommand { Toggle, Show, Hide, Status, ResetLayout, Reclaim, FocusNext, FocusPrev };

std::optional<ControlCommand> parseControlCommand(QStringView line);
QString controlCommandName(ControlCommand command);
QStringList controlCommandNames();

QString controlSocketPath(const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment());

// Reply lines. A client exits non-zero exactly when the reply starts with "error".
QString visibilityReply(bool visible);
QString errorReply(const QString &message);
bool isErrorReply(QStringView reply);

} // namespace qoc
