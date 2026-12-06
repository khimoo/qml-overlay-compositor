// SPDX-License-Identifier: GPL-3.0-or-later
#include "overlayruntime.h"

#include "cardgeometry.h"
#include "controlserver.h"
#include "managedprocess.h"

#include <LayerShellQt/Window>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLocalSocket>
#include <QLoggingCategory>
#include <QWindow>

Q_LOGGING_CATEGORY(lcRuntime, "qoc.runtime")

namespace {
OverlayRuntime *s_instance = nullptr;
constexpr int kSaveDelayMs = 300;

qoc::OutputIdentity identityOf(const QScreen *screen)
{
    return {screen->manufacturer(), screen->model(), screen->serialNumber(), screen->name()};
}

qoc::OutputIdentity identityFromVariant(const QVariant &value)
{
    return qoc::OutputIdentity::fromJson(QJsonValue::fromVariant(value));
}

QScreen *reclaimTarget()
{
    if (QScreen *primary = QGuiApplication::primaryScreen())
        return primary;
    const QList<QScreen *> screens = QGuiApplication::screens();
    return screens.isEmpty() ? nullptr : screens.first();
}

QByteArray niriRequest(const QString &path, const QByteArray &payload)
{
    constexpr int timeoutMs = 50;
    QLocalSocket socket;
    socket.connectToServer(path);
    if (socket.state() != QLocalSocket::ConnectedState && !socket.waitForConnected(timeoutMs))
        return {};
    socket.write(payload);
    if (socket.bytesToWrite() > 0 && !socket.waitForBytesWritten(timeoutMs))
        return {};
    QByteArray reply;
    while (!reply.contains('\n')) {
        if (!socket.waitForReadyRead(timeoutMs))
            break;
        reply.append(socket.readAll());
    }
    return reply;
}

void focusNiriOutput(const QScreen &screen, const QString &display)
{
    const QString path = qEnvironmentVariable("NIRI_SOCKET");
    // Do not send actions to a parent Niri when running under a different nested compositor.
    if (display.isEmpty() || !QFileInfo(path).fileName().startsWith(
            QStringLiteral("niri.") + QFileInfo(display).fileName() + u'.'))
        return;
    // Niri's FocusMonitor always warps the cursor to output center; skip it when already focused.
    const QByteArray focusedReply = niriRequest(path, QByteArrayLiteral("\"FocusedOutput\"\n"));
    const QJsonObject focused = QJsonDocument::fromJson(focusedReply).object()
                                    .value(QStringLiteral("Ok")).toObject()
                                    .value(QStringLiteral("FocusedOutput")).toObject();
    if (focused.value(QStringLiteral("name")).toString() == screen.name())
        return;
    const QJsonObject request{{QStringLiteral("Action"), QJsonObject{
        {QStringLiteral("FocusMonitor"), QJsonObject{{QStringLiteral("output"), screen.name()}}},
    }}};
    niriRequest(path, QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
}
} // namespace

ScreenModel::ScreenModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_screens(QGuiApplication::screens())
{
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *screen) {
        beginInsertRows({}, int(m_screens.size()), int(m_screens.size()));
        m_screens.append(screen);
        endInsertRows();
    });
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *screen) {
        const int row = int(m_screens.indexOf(screen));
        if (row < 0)
            return;
        beginRemoveRows({}, row, row);
        m_screens.removeAt(row);
        endRemoveRows();
    });
}

int ScreenModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_screens.size());
}

QVariant ScreenModel::data(const QModelIndex &index, int role) const
{
    if (role != Qt::UserRole || !index.isValid())
        return {};
    return QVariant::fromValue(m_screens.at(index.row()));
}

QHash<int, QByteArray> ScreenModel::roleNames() const
{
    return {{Qt::UserRole, "targetScreen"}};
}

OverlayRuntime::OverlayRuntime(RuntimeOptions options, QObject *parent)
    : QObject(parent)
    , m_options(std::move(options))
    , m_visible(m_options.startVisible)
    , m_dismissalFilter(*this)
{
    Q_ASSERT(!s_instance);
    s_instance = this;

    const auto loaded = qoc::layoutfile::load(m_options.layoutPath);
    if (loaded.corrupt)
        qCWarning(lcRuntime) << "unreadable layout file moved to" << loaded.quarantinedTo;
    m_layout = loaded.layout;
    m_disabledApps = QSet<QString>(loaded.disabledApps.cbegin(), loaded.disabledApps.cend());

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(kSaveDelayMs);
    connect(&m_saveTimer, &QTimer::timeout, this, &OverlayRuntime::saveNow);
    m_clock.start();
    m_focusCommitTimer.setSingleShot(true);
    connect(&m_focusCommitTimer, &QTimer::timeout, this, &OverlayRuntime::syncFocusCycle);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_saveTimer.isActive())
            saveNow();
    });
}

OverlayRuntime::~OverlayRuntime()
{
    s_instance = nullptr;
}

OverlayRuntime *OverlayRuntime::instance()
{
    return s_instance;
}

OverlayRuntime *OverlayRuntime::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool OverlayRuntime::startControlServer(QString *error)
{
    m_control = new ControlServer(m_options.controlSocketPath, [this](const qoc::ControlRequest &r) { return handleCommand(r); }, this);
    return m_control->listen(error);
}

QString OverlayRuntime::handleCommand(const qoc::ControlRequest &request)
{
    const qoc::ControlCommand command = request.command;
    switch (command) {
    case qoc::ControlCommand::Toggle:
        toggle();
        break;
    case qoc::ControlCommand::Show:
        setVisible(true);
        break;
    case qoc::ControlCommand::Hide:
        setVisible(false);
        break;
    case qoc::ControlCommand::Status:
        break;
    case qoc::ControlCommand::ResetLayout:
        resetLayout();
        break;
    case qoc::ControlCommand::Reclaim:
        return reclaim();
    case qoc::ControlCommand::FocusNext:
    case qoc::ControlCommand::FocusPrev: {
        const bool wasVisible = m_visible;
        setVisible(true);
        emit focusStepRequested(command == qoc::ControlCommand::FocusNext ? 1 : -1, wasVisible);
        break;
    }
    case qoc::ControlCommand::Apps:
        return listApps();
    case qoc::ControlCommand::ToggleApp:
        return toggleApp(request.argument);
    }
    return qoc::visibilityReply(m_visible);
}

QString OverlayRuntime::listApps() const
{
    QList<qoc::AppStatus> apps;
    for (const ManagedProcess *process : m_processes) {
        if (!process->name().isEmpty())
            apps.append({process->name(), process->label(), process->isRunning()});
    }
    return qoc::appsReply(apps);
}

QString OverlayRuntime::toggleApp(const QString &name)
{
    const auto it = std::find_if(m_processes.cbegin(), m_processes.cend(),
                                 [&name](const ManagedProcess *process) { return process->name() == name; });
    if (it == m_processes.cend())
        return qoc::errorReply(QStringLiteral("no app named '%1'").arg(name));
    ManagedProcess *process = *it;
    if (process->isRunning()) {
        if (m_persistLayout && !name.isEmpty()) {
            m_disabledApps.insert(name);
            saveNow();
        }
        process->stop();
        return QStringLiteral("stopping");
    }
    if (m_disabledApps.remove(name) && m_persistLayout)
        saveNow();
    process->start();
    return process->lastError().isEmpty() ? QStringLiteral("starting") : qoc::errorReply(process->lastError());
}

bool OverlayRuntime::isAppDisabled(const QString &name) const
{
    return m_persistLayout && !name.isEmpty() && m_disabledApps.contains(name);
}

void OverlayRuntime::setVisible(bool visible)
{
    if (m_visible == visible)
        return;
    m_visible = visible;
    if (!m_visible) {
        commitFocusCycle();
        releaseOverlayFocus();
    }
    emit visibleChanged();
}

void OverlayRuntime::setPersistLayout(bool persist)
{
    if (m_persistLayout == persist)
        return;
    m_persistLayout = persist;
    emit persistLayoutChanged();
}

void OverlayRuntime::setEmergencyShortcut(const QString &shortcut)
{
    const QString text = shortcut.trimmed();
    if (m_emergencyShortcut == text)
        return;

    m_emergencyShortcut = text;
    m_emergencyKey.reset();
    if (!text.isEmpty()) {
        const auto sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
        if (sequence.count() == 1 && sequence[0].key() != 0 && sequence[0].key() != Qt::Key_unknown)
            m_emergencyKey = sequence[0];
        else
            qCWarning(lcRuntime) << "ignoring emergencyShortcut (expected a single key combination):" << text;
    }
    emit emergencyShortcutChanged();
}

void OverlayRuntime::setDefaultFocusAppId(const QString &appId)
{
    if (m_defaultFocusAppId == appId)
        return;
    m_defaultFocusAppId = appId;
    emit defaultFocusAppIdChanged();
}

QProcessEnvironment OverlayRuntime::childEnvironment() const
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("WAYLAND_DISPLAY"), m_options.socketName);
    env.insert(QStringLiteral("OUTER_WAYLAND_DISPLAY"), m_options.outerWaylandDisplay);
    if (!m_options.wrapperBinDir.isEmpty())
        env.insert(QStringLiteral("PATH"), m_options.wrapperBinDir + u':' + env.value(QStringLiteral("PATH")));
    // Toolkits that would otherwise pick X11 (and so appear outside the overlay) or a
    // different platform than the one we serve.
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("GDK_BACKEND"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("ELECTRON_OZONE_PLATFORM_HINT"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("MOZ_ENABLE_WAYLAND"), QStringLiteral("1"));
    env.insert(QStringLiteral("SDL_VIDEODRIVER"), QStringLiteral("wayland"));
    env.remove(QStringLiteral("QT_WAYLAND_SHELL_INTEGRATION"));
    // Without an X server Chromium's --ozone-platform=x11 fallback cannot open its window on
    // the outer XWayland, where it would take input meant for the overlay.
    env.remove(QStringLiteral("DISPLAY"));
    env.remove(QStringLiteral("XAUTHORITY"));
    return env;
}

void OverlayRuntime::setNestedDisplayReady()
{
    if (m_nestedDisplayReady)
        return;
    m_nestedDisplayReady = true;
    emit nestedDisplayReady();
}

void OverlayRuntime::configureOverlayWindow(QQuickWindow *window, QScreen *screen, QQuickItem *canvas)
{
    if (!window || !screen)
        return;
    window->setScreen(screen);
    m_dismissalFilter.watchWindow(window, canvas);
    m_overlayScreens.insert(window, screen);
    connect(window, &QObject::destroyed, this, [this, window] { m_overlayScreens.remove(window); });
    if (!QGuiApplication::platformName().startsWith(QLatin1StringView("wayland")))
        return;
    auto *layer = LayerShellQt::Window::get(window);
    layer->setLayer(LayerShellQt::Window::LayerOverlay);
    layer->setAnchors({LayerShellQt::Window::AnchorTop, LayerShellQt::Window::AnchorBottom,
                       LayerShellQt::Window::AnchorLeft, LayerShellQt::Window::AnchorRight});
    layer->setExclusiveZone(-1);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    layer->setScope(QStringLiteral("qml-overlay-compositor"));
    layer->setScreen(screen);
}

void OverlayRuntime::focusOverlayWindow(QQuickWindow *window)
{
    QScreen *screen = overlayScreen(window);
    if (!m_visible || !screen)
        return;
    if (!QGuiApplication::platformName().startsWith(QLatin1StringView("wayland"))) {
        window->requestActivate();
        return;
    }
    // IPC has no input serial for xdg-activation. Give only the target layer surface
    // exclusive keyboard interactivity and submit that change with the next frame.
    const bool newTarget = m_exclusiveFocusWindow != window;
    if (newTarget) {
        releaseOverlayFocus();
        m_exclusiveFocusWindow = window;
        LayerShellQt::Window::get(window)->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
        window->update();
    }
    // Niri only checks layer surfaces on the focused output.
    if (!window->isActive())
        focusNiriOutput(*screen, m_options.outerWaylandDisplay);
}

void OverlayRuntime::focusOverlayWindowFromPointer(QQuickWindow *window)
{
    if (!m_visible || !overlayScreen(window))
        return;
    if (!QGuiApplication::platformName().startsWith(QLatin1StringView("wayland"))) {
        window->requestActivate();
        return;
    }
    // On Wayland, Niri already moves active output and on-demand layer focus on pointer press
    // without warping the cursor; sending FocusMonitor here would center the cursor.
    releaseOverlayFocusUnless(window);
}

void OverlayRuntime::releaseOverlayFocus()
{
    if (!m_exclusiveFocusWindow)
        return;
    LayerShellQt::Window::get(m_exclusiveFocusWindow)->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    m_exclusiveFocusWindow->update();
    m_exclusiveFocusWindow.clear();
}

void OverlayRuntime::releaseOverlayFocusUnless(QQuickWindow *window)
{
    if (m_exclusiveFocusWindow != window)
        releaseOverlayFocus();
}

void OverlayRuntime::setCardInteracting(QQuickItem *card, bool active)
{
    m_dismissalFilter.setCardInteracting(card, active);
}

qoc::CardKey OverlayRuntime::trackCard(QObject *card)
{
    const auto key = reinterpret_cast<qoc::CardKey>(card);
    if (!m_trackedCards.contains(card)) {
        m_trackedCards.insert(card);
        // A later card can get the same address.
        connect(card, &QObject::destroyed, this, [this, card, key] {
            m_trackedCards.remove(card);
            m_focusSwitcher.forget(key);
            syncFocusCycle();
        });
    }
    return key;
}

QObject *OverlayRuntime::stepFocus(const QList<QObject *> &candidates, int direction, QObject *current)
{
    QList<qoc::CardKey> live;
    QHash<qoc::CardKey, QObject *> cards;
    for (QObject *card : candidates) {
        if (!card)
            continue;
        const qoc::CardKey key = trackCard(card);
        live << key;
        cards.insert(key, card);
    }
    std::optional<qoc::CardKey> at;
    if (current && candidates.contains(current))
        at = trackCard(current);
    const auto selected = m_focusSwitcher.step(live, direction, at, m_clock.elapsed());
    syncFocusCycle();
    return selected ? cards.value(*selected) : nullptr;
}

void OverlayRuntime::useCard(QObject *card)
{
    if (!card)
        return;
    m_focusSwitcher.use(trackCard(card));
    syncFocusCycle();
}

void OverlayRuntime::commitFocusCycle()
{
    m_focusSwitcher.commit();
    syncFocusCycle();
}

// Follows the switcher's cycle state: the idle timer and the input filter run only while a
// cycle is open. Also the idle timer's handler.
void OverlayRuntime::syncFocusCycle()
{
    m_focusSwitcher.poll(m_clock.elapsed());
    if (const auto due = m_focusSwitcher.commitDueMs()) {
        m_focusCommitTimer.start(int(std::max<qint64>(0, *due - m_clock.elapsed())));
        qApp->installEventFilter(this);
    } else {
        m_focusCommitTimer.stop();
        qApp->removeEventFilter(this);
    }
}

bool OverlayRuntime::eventFilter(QObject *watched, QEvent *event)
{
    // Only window-level events, not copies delivered to individual Quick items.
    auto *window = qobject_cast<QWindow *>(watched);
    if (!window || !m_overlayScreens.contains(window))
        return false;
    int key = 0;
    bool autoRepeat = false;
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        const auto *keyEvent = static_cast<QKeyEvent *>(event);
        key = keyEvent->key();
        autoRepeat = keyEvent->isAutoRepeat();
    }
    if (qoc::endsFocusCycle(event->type(), key, autoRepeat))
        commitFocusCycle();
    return false;
}

QVariantMap OverlayRuntime::outputIdentity(QScreen *screen) const
{
    if (!screen)
        return {};
    return identityOf(screen).toJson().toObject().toVariantMap();
}

QScreen *OverlayRuntime::resolveScreen(const QVariant &output) const
{
    if (!output.isValid() || output.isNull() || (output.typeId() == QMetaType::QString && output.toString().isEmpty()))
        return QGuiApplication::primaryScreen();
    const QList<QScreen *> screens = QGuiApplication::screens();
    QList<qoc::OutputIdentity> connected;
    for (const QScreen *s : screens)
        connected << identityOf(s);
    const qsizetype i = qoc::matchOutput(identityFromVariant(output), connected);
    return i >= 0 ? screens.at(i) : nullptr;
}

QVariant OverlayRuntime::placement(const QString &cardId) const
{
    if (!m_persistLayout || !m_layout.contains(cardId))
        return {};
    const qoc::CardPlacement &p = m_layout.value(cardId);
    return QVariantMap{
        {QStringLiteral("output"), p.output.toJson().toObject().toVariantMap()},
        {QStringLiteral("x"), p.x},
        {QStringLiteral("y"), p.y},
        {QStringLiteral("w"), p.w},
        {QStringLiteral("h"), p.h},
        {QStringLiteral("z"), p.z},
    };
}

QString OverlayRuntime::windowCardId(const QString &appId, const QString &title, const QStringList &inUse) const
{
    return qoc::windowCardId(appId, title, inUse);
}

void OverlayRuntime::storePlacement(const QString &cardId, const QVariantMap &placement)
{
    if (!m_persistLayout || cardId.isEmpty())
        return;
    m_layout.insert(cardId, qoc::CardPlacement{
        .output = identityFromVariant(placement.value(QStringLiteral("output"))),
        .x = placement.value(QStringLiteral("x")).toInt(),
        .y = placement.value(QStringLiteral("y")).toInt(),
        .w = placement.value(QStringLiteral("w")).toInt(),
        .h = placement.value(QStringLiteral("h")).toInt(),
        .z = placement.value(QStringLiteral("z")).toInt(),
    });
    m_saveTimer.start();
}

void OverlayRuntime::resetLayout()
{
    m_layout.clear();
    m_saveTimer.stop();
    if (m_persistLayout)
        saveNow();
    emit resetLayoutRequested();
}

QVariantMap OverlayRuntime::dragCard(QScreen *current, QPointF global, QPointF grabOffset, QSizeF card,
                                     int titleBarHeight) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    QList<QRect> geometries;
    for (const QScreen *s : screens)
        geometries << s->geometry();
    const qoc::CardDragStep step = qoc::dragCard(geometries, screens.indexOf(current), global.toPoint(),
                                                 grabOffset.toPoint(), card.toSize(), titleBarHeight);
    return {
        {QStringLiteral("screen"), QVariant::fromValue(screens.value(step.output))},
        {QStringLiteral("x"), step.topLeft.x()},
        {QStringLiteral("y"), step.topLeft.y()},
    };
}

QVariant OverlayRuntime::reclaimPlacement(const QVariant &output, int x, int y, int w, int h) const
{
    QScreen *target = reclaimTarget();
    if (!target)
        return {};
    QList<qoc::OutputIdentity> connected;
    for (const QScreen *s : QGuiApplication::screens())
        connected << identityOf(s);
    const qoc::CardPlacement current{.output = identityFromVariant(output), .x = x, .y = y, .w = w, .h = h};
    const auto moved = qoc::reclaimPlacement(current, connected, identityOf(target), target->size());
    if (!moved)
        return {};
    return QVariantMap{
        {QStringLiteral("output"), moved->output.toJson().toObject().toVariantMap()},
        {QStringLiteral("x"), moved->x},
        {QStringLiteral("y"), moved->y},
        {QStringLiteral("w"), moved->w},
        {QStringLiteral("h"), moved->h},
    };
}

QString OverlayRuntime::reclaim()
{
    if (!reclaimTarget())
        return qoc::errorReply(QStringLiteral("no output connected"));
    emit reclaimRequested();
    // Write the moved cards before replying, so the caller can read layout.json right away.
    if (m_saveTimer.isActive()) {
        m_saveTimer.stop();
        saveNow();
    }
    return qoc::visibilityReply(m_visible);
}

void OverlayRuntime::saveNow()
{
    QString error;
    QStringList disabled(m_disabledApps.cbegin(), m_disabledApps.cend());
    disabled.sort();
    if (!qoc::layoutfile::save(m_options.layoutPath, m_layout, &error, disabled))
        qCWarning(lcRuntime) << "cannot save layout:" << error;
}
