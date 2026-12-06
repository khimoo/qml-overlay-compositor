// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "controlprotocol.h"
#include "focusswitcher.h"
#include "layoutfile.h"
#include "overlaydismissalfilter.h"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QUrl>

class ControlServer;
class ManagedProcess;

// One row per connected screen; rows are inserted and removed in place so the overlay window
// of an unaffected screen survives hotplug of another.
class ScreenModel : public QAbstractListModel
{
    Q_OBJECT
public:
    explicit ScreenModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QList<QScreen *> m_screens;
};

struct RuntimeOptions {
    QString socketName;
    QString outerWaylandDisplay;
    QString wrapperBinDir;
    QString layoutPath;
    QString controlSocketPath;
    QUrl configUrl;
    bool startVisible = false;
};

// Process-wide state shared by QML and C++, exposed to QML as the `Overlay` singleton.
class OverlayRuntime : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Overlay)
    QML_SINGLETON

    Q_PROPERTY(bool visible READ isVisible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(bool persistLayout READ persistLayout WRITE setPersistLayout NOTIFY persistLayoutChanged)
    Q_PROPERTY(QString emergencyShortcut READ emergencyShortcut WRITE setEmergencyShortcut NOTIFY emergencyShortcutChanged)
    Q_PROPERTY(QString defaultFocusAppId READ defaultFocusAppId WRITE setDefaultFocusAppId NOTIFY defaultFocusAppIdChanged)
    Q_PROPERTY(QString socketName READ socketName CONSTANT)
    Q_PROPERTY(QString outerWaylandDisplay READ outerWaylandDisplay CONSTANT)
    Q_PROPERTY(QUrl configUrl READ configUrl CONSTANT)
    Q_PROPERTY(QAbstractItemModel *screens READ screens CONSTANT)

public:
    explicit OverlayRuntime(RuntimeOptions options, QObject *parent = nullptr);
    ~OverlayRuntime() override;

    static OverlayRuntime *instance();
    static OverlayRuntime *create(QQmlEngine *, QJSEngine *);

    bool startControlServer(QString *error);

    bool isVisible() const { return m_visible; }
    void setVisible(bool visible);
    bool persistLayout() const { return m_persistLayout; }
    void setPersistLayout(bool persist);
    QString emergencyShortcut() const { return m_emergencyShortcut; }
    void setEmergencyShortcut(const QString &shortcut);
    std::optional<QKeyCombination> emergencyKey() const { return m_emergencyKey; }
    QString defaultFocusAppId() const { return m_defaultFocusAppId; }
    void setDefaultFocusAppId(const QString &appId);
    QString socketName() const { return m_options.socketName; }
    QString outerWaylandDisplay() const { return m_options.outerWaylandDisplay; }
    QUrl configUrl() const { return m_options.configUrl; }
    QAbstractItemModel *screens() { return &m_screens; }

    // Environment for processes that should show up inside the overlay.
    QProcessEnvironment childEnvironment() const;
    // True once the compositor listens on socketName(); children started earlier could not connect.
    bool isNestedDisplayReady() const { return m_nestedDisplayReady; }
    void setNestedDisplayReady();
    // Every ManagedProcess registers itself; only named ones are visible to `apps` and `toggle-app`.
    void registerProcess(ManagedProcess *process) { m_processes.append(process); }
    void unregisterProcess(ManagedProcess *process) { m_processes.removeOne(process); }

    Q_INVOKABLE bool isAppDisabled(const QString &name) const;
    Q_INVOKABLE void toggle() { setVisible(!m_visible); }

    // Turns a window into a full-screen layer-shell overlay on `screen`. Call before it is shown.
    Q_INVOKABLE void configureOverlayWindow(QQuickWindow *window, QScreen *screen, QQuickItem *canvas);
    Q_INVOKABLE void focusOverlayWindow(QQuickWindow *window);
    Q_INVOKABLE void focusOverlayWindowFromPointer(QQuickWindow *window);
    void releaseOverlayFocusUnless(QQuickWindow *window);
    Q_INVOKABLE void setCardInteracting(QQuickItem *card, bool active);
    // One focus-next/prev step over `candidates` (registration order); see qoc::FocusSwitcher.
    // `current` is the focused card, or null to start from outside the list.
    Q_INVOKABLE QObject *stepFocus(const QList<QObject *> &candidates, int direction, QObject *current);
    // The user focused `card` other than by stepping; it becomes the most recently used card.
    Q_INVOKABLE void useCard(QObject *card);
    // The screen `window` was configured for, or null for other windows.
    QScreen *overlayScreen(const QWindow *window) const { return m_overlayScreens.value(window); }

    Q_INVOKABLE QVariantMap outputIdentity(QScreen *screen) const;
    // `output` is a port name string, an identity map, or empty for the primary screen.
    // Null when the output is not connected.
    Q_INVOKABLE QScreen *resolveScreen(const QVariant &output) const;

    // {output, x, y, w, h, z} saved for the card, or undefined.
    Q_INVOKABLE QVariant placement(const QString &cardId) const;
    Q_INVOKABLE void storePlacement(const QString &cardId, const QVariantMap &placement);
    Q_INVOKABLE QString windowCardId(const QString &appId, const QString &title, const QStringList &inUse) const;

    // {screen, x, y} for a card dragged on `current` with the pointer at `global`; see qoc::dragCard.
    Q_INVOKABLE QVariantMap dragCard(QScreen *current, QPointF global, QPointF grabOffset, QSizeF card,
                                     int titleBarHeight) const;
    // {output, x, y, w, h} that moves a card on a disconnected output onto the reclaim target,
    // or undefined when the card is on a connected output.
    Q_INVOKABLE QVariant reclaimPlacement(const QVariant &output, int x, int y, int w, int h) const;

signals:
    void visibleChanged();
    void persistLayoutChanged();
    void emergencyShortcutChanged();
    void defaultFocusAppIdChanged();
    void focusStepRequested(int direction, bool wasVisible);
    void nestedDisplayReady();
    void resetLayoutRequested();
    // Handled synchronously by OverlayShell, which moves its cards with reclaimPlacement().
    void reclaimRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    qoc::CardKey trackCard(QObject *card);
    void commitFocusCycle();
    void syncFocusCycle();
    QString handleCommand(const qoc::ControlRequest &request);
    QString listApps() const;
    QString toggleApp(const QString &name);
    void resetLayout();
    QString reclaim();
    void releaseOverlayFocus();
    void saveNow();

    RuntimeOptions m_options;
    bool m_visible;
    bool m_persistLayout = true;
    QString m_emergencyShortcut;
    QString m_defaultFocusAppId;
    std::optional<QKeyCombination> m_emergencyKey;
    qoc::Layout m_layout;
    QSet<QString> m_disabledApps;
    QTimer m_saveTimer;
    ScreenModel m_screens;
    // QWindow::screen() is not used: Qt reassigns it from the window geometry on some platforms.
    QHash<const QWindow *, QPointer<QScreen>> m_overlayScreens;
    QPointer<QQuickWindow> m_exclusiveFocusWindow;
    OverlayDismissalFilter m_dismissalFilter;
    ControlServer *m_control = nullptr;
    QList<ManagedProcess *> m_processes;
    bool m_nestedDisplayReady = false;
    qoc::FocusSwitcher m_focusSwitcher;
    QSet<QObject *> m_trackedCards;
    QTimer m_focusCommitTimer;
    QElapsedTimer m_clock;
};
