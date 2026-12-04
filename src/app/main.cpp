// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"
#include "layoutfile.h"
#include "overlayruntime.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QStandardPaths>

namespace {
const QUrl kBundledShell(QStringLiteral("qrc:/qml-overlay-compositor/shell.qml"));

QString initializeEnvironment()
{
    // Keep the outer session's display for links and portals, before Qt can change it.
    const QString outerDisplay = qEnvironmentVariable("WAYLAND_DISPLAY");
    // Qt selects its Wayland hardware integration during application startup.
    if (!qEnvironmentVariableIsSet("QT_WAYLAND_HARDWARE_INTEGRATION"))
        qputenv("QT_WAYLAND_HARDWARE_INTEGRATION", "linux-dmabuf-unstable-v1");
    return outerDisplay;
}

std::optional<QUrl> resolveConfig(const QString &requested, QString *error)
{
    if (!requested.isEmpty()) {
        if (!QFileInfo::exists(requested)) {
            *error = QStringLiteral("config file %1 does not exist").arg(requested);
            return std::nullopt;
        }
        return QUrl::fromLocalFile(QFileInfo(requested).absoluteFilePath());
    }
    const QString user = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/qml-overlay-compositor/shell.qml");
    return QFileInfo::exists(user) ? QUrl::fromLocalFile(user) : kBundledShell;
}
} // namespace

int main(int argc, char *argv[])
{
    const QString outerDisplay = initializeEnvironment();
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("qml-overlay-compositor"));
    app.setApplicationVersion(QStringLiteral(QOC_VERSION));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("QML overlay with a nested Wayland compositor"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption configOption(QStringLiteral("config"),
        QStringLiteral("Shell QML file (default: $XDG_CONFIG_HOME/qml-overlay-compositor/shell.qml, else the bundled example)."),
        QStringLiteral("path"));
    const QCommandLineOption socketOption(QStringLiteral("socket-name"),
        QStringLiteral("Wayland socket for nested clients."), QStringLiteral("name"), QStringLiteral("qml-overlay-0"));
    const QCommandLineOption showOption(QStringLiteral("show"), QStringLiteral("Start with the overlay shown."));
    parser.addOptions({configOption, socketOption, showOption});
    parser.process(app);

    QString error;
    const auto config = resolveConfig(parser.value(configOption), &error);
    if (!config) {
        qCritical().noquote() << error;
        return 2;
    }

    const QString wrapperDir = QDir(QCoreApplication::applicationDirPath())
        .absoluteFilePath(QStringLiteral("../libexec/qml-overlay-compositor/bin"));
    OverlayRuntime runtime(RuntimeOptions{
        .socketName = parser.value(socketOption),
        .outerWaylandDisplay = outerDisplay,
        .wrapperBinDir = QFileInfo::exists(wrapperDir) ? QDir::cleanPath(wrapperDir) : QString(),
        .layoutPath = qoc::layoutfile::defaultPath(),
        .controlSocketPath = qoc::controlSocketPath(),
        .configUrl = *config,
        .startVisible = parser.isSet(showOption),
    });
    if (!runtime.startControlServer(&error)) {
        qCritical().noquote() << error;
        return 1;
    }

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.load(*config);
    return app.exec();
}
