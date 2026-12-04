// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QProcess>
#include <QQmlEngine>
#include <QTimer>

// A child process started with the overlay's Wayland display, optionally restarted when it
// crashes. A clean exit (status 0) is taken as the user closing the app and is not restarted.
class ManagedProcess : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QStringList command READ command WRITE setCommand NOTIFY commandChanged)
    Q_PROPERTY(QVariantMap environment READ environment WRITE setEnvironment NOTIFY environmentChanged)
    Q_PROPERTY(bool restartOnCrash MEMBER m_restartOnCrash NOTIFY restartOnCrashChanged)
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit ManagedProcess(QObject *parent = nullptr);
    ~ManagedProcess() override;

    QStringList command() const { return m_command; }
    void setCommand(const QStringList &command);
    QVariantMap environment() const { return m_environment; }
    void setEnvironment(const QVariantMap &environment);
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    // True when a Wayland client with this pid belongs to the process (or one it spawned).
    Q_INVOKABLE bool ownsPid(qint64 pid) const;

signals:
    void commandChanged();
    void environmentChanged();
    void restartOnCrashChanged();
    void runningChanged();
    void lastErrorChanged();

private:
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void setLastError(const QString &error);

    QStringList m_command;
    QVariantMap m_environment;
    bool m_restartOnCrash = true;
    bool m_stopping = false;
    int m_restartDelayMs;
    QString m_lastError;
    QProcess m_process;
    QElapsedTimer m_uptime;
    QTimer m_restartTimer;
};
