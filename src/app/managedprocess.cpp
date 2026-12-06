// SPDX-License-Identifier: GPL-3.0-or-later
#include "managedprocess.h"

#include "overlayruntime.h"

#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcProcess, "qoc.process")

namespace {
constexpr int kInitialRestartDelayMs = 1000;
constexpr int kMaxRestartDelayMs = 30000;
// A process that ran this long before crashing gets the short delay again.
constexpr qint64 kStableUptimeMs = 30000;
constexpr int kKillDelayMs = 3000;
} // namespace

ManagedProcess::ManagedProcess(QObject *parent)
    : QObject(parent)
    , m_restartDelayMs(kInitialRestartDelayMs)
{
    m_restartTimer.setSingleShot(true);
    connect(&m_restartTimer, &QTimer::timeout, this, &ManagedProcess::start);
    m_killTimer.setSingleShot(true);
    connect(&m_killTimer, &QTimer::timeout, &m_process, &QProcess::kill);
    connect(&m_process, &QProcess::stateChanged, this, &ManagedProcess::runningChanged);
    connect(&m_process, &QProcess::finished, this, &ManagedProcess::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            setLastError(m_process.errorString());
    });
    m_process.setProcessChannelMode(QProcess::ForwardedChannels);
    if (OverlayRuntime *runtime = OverlayRuntime::instance()) {
        runtime->registerProcess(this);
        connect(runtime, &OverlayRuntime::nestedDisplayReady, this, [this] {
            if (m_startPending)
                start();
        });
    }
}

ManagedProcess::~ManagedProcess()
{
    if (OverlayRuntime *runtime = OverlayRuntime::instance())
        runtime->unregisterProcess(this);
    stop();
    if (isRunning() && !m_process.waitForFinished(kKillDelayMs))
        m_process.kill();
}

void ManagedProcess::setCommand(const QStringList &command)
{
    if (m_command == command)
        return;
    m_command = command;
    emit commandChanged();
}

void ManagedProcess::setEnvironment(const QVariantMap &environment)
{
    if (m_environment == environment)
        return;
    m_environment = environment;
    emit environmentChanged();
}

void ManagedProcess::start()
{
    if (isRunning() || m_command.isEmpty())
        return;
    m_stopping = false;
    OverlayRuntime *runtime = OverlayRuntime::instance();
    m_startPending = !runtime->isNestedDisplayReady();
    if (m_startPending)
        return;
    QProcessEnvironment env = runtime->childEnvironment();
    for (auto it = m_environment.cbegin(); it != m_environment.cend(); ++it)
        env.insert(it.key(), it.value().toString());
    m_process.setProcessEnvironment(env);
    m_process.setProgram(m_command.first());
    m_process.setArguments(m_command.mid(1));
    setLastError({});
    m_uptime.start();
    m_process.start();
}

void ManagedProcess::stop()
{
    m_stopping = true;
    m_startPending = false;
    m_restartTimer.stop();
    if (!isRunning())
        return;
    // Waiting here would freeze the compositor while the app shuts down.
    m_process.terminate();
    m_killTimer.start(kKillDelayMs);
}

void ManagedProcess::onFinished(int exitCode, QProcess::ExitStatus status)
{
    m_killTimer.stop();
    const bool crashed = status == QProcess::CrashExit || exitCode != 0;
    if (crashed)
        setLastError(QStringLiteral("%1 exited (%2)").arg(m_command.value(0),
            status == QProcess::CrashExit ? QStringLiteral("crash") : QString::number(exitCode)));
    if (m_stopping || !crashed || !m_restartOnCrash)
        return;
    if (m_uptime.elapsed() >= kStableUptimeMs)
        m_restartDelayMs = kInitialRestartDelayMs;
    qCInfo(lcProcess) << m_command.value(0) << "restarting in" << m_restartDelayMs << "ms";
    m_restartTimer.start(m_restartDelayMs);
    m_restartDelayMs = qMin(m_restartDelayMs * 2, kMaxRestartDelayMs);
}

void ManagedProcess::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    if (!error.isEmpty() && !m_stopping)
        qCWarning(lcProcess).noquote() << error;
    emit lastErrorChanged();
}
