// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "controlprotocol.h"

#include <QLocalServer>
#include <functional>

class ControlServer : public QObject
{
    Q_OBJECT
public:
    using Handler = std::function<QString(const qoc::ControlRequest &)>;

    ControlServer(QString path, Handler handler, QObject *parent = nullptr);

    // Fails when another instance answers on the socket.
    bool listen(QString *error);

private:
    void serve(class QLocalSocket *socket);

    QString m_path;
    Handler m_handler;
    QLocalServer m_server;
};
