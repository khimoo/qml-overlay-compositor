// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"

#include <QCoreApplication>
#include <QLocalSocket>
#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    const auto request = !args.isEmpty() && args.size() <= 2 ? qoc::parseControlRequest(args.join(u' ')) : std::nullopt;
    if (!request) {
        std::fprintf(stderr, "usage: qml-overlay-ctl {%s}\n", qPrintable(qoc::controlCommandUsages().join(u'|')));
        return 2;
    }

    const QString path = qoc::controlSocketPath();
    QLocalSocket socket;
    socket.connectToServer(path);
    if (!socket.waitForConnected(1000)) {
        std::fprintf(stderr, "qml-overlay-ctl: cannot connect to %s: %s\n", qPrintable(path), qPrintable(socket.errorString()));
        return 1;
    }
    socket.write(qoc::controlRequestLine(*request).toUtf8() + '\n');
    socket.flush();
    QByteArray reply;
    while (!reply.contains('\n') && socket.waitForReadyRead(2000))
        reply += socket.readAll();
    reply = reply.trimmed();
    if (reply.isEmpty()) {
        std::fprintf(stderr, "qml-overlay-ctl: no reply\n");
        return 1;
    }
    const bool failed = qoc::isErrorReply(QString::fromUtf8(reply));
    std::fprintf(failed ? stderr : stdout, "%s\n", reply.constData());
    return failed ? 1 : 0;
}
