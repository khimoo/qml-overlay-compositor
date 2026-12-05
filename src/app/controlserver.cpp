// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlserver.h"

#include <QDir>
#include <QFileInfo>
#include <QLocalSocket>
#include <QTimer>

ControlServer::ControlServer(QString path, Handler handler, QObject *parent)
    : QObject(parent)
    , m_path(std::move(path))
    , m_handler(std::move(handler))
{
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server.nextPendingConnection())
            serve(socket);
    });
}

bool ControlServer::listen(QString *error)
{
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!QDir().mkpath(dir) || !QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        *error = QStringLiteral("cannot create %1").arg(dir);
        return false;
    }
    QLocalSocket probe;
    probe.connectToServer(m_path);
    if (probe.waitForConnected(200)) {
        *error = QStringLiteral("another instance is listening on %1").arg(m_path);
        return false;
    }
    // A socket file nobody answers on is left over from a crash.
    QLocalServer::removeServer(m_path);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(m_path)) {
        *error = m_server.errorString();
        return false;
    }
    return true;
}

void ControlServer::serve(QLocalSocket *socket)
{
    connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
    QTimer::singleShot(2000, socket, [socket] { socket->abort(); });
    connect(socket, &QLocalSocket::readyRead, socket, [this, socket] {
        if (!socket->canReadLine())
            return;
        const QString line = QString::fromUtf8(socket->readLine());
        const auto request = qoc::parseControlRequest(line);
        const QString reply = request ? m_handler(*request)
                                      : qoc::errorReply(QStringLiteral("unknown command '%1'").arg(line.trimmed()));
        socket->write(reply.toUtf8() + '\n');
        socket->disconnectFromServer();
    });
}
