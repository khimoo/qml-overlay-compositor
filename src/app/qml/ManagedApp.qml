// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import QmlOverlay

// A card that runs `command` inside the overlay and shows the window it opens.
DesktopCard {
    id: app

    property var command: []
    property var environment: ({})
    // Claims toplevels with this xdg app_id too, for apps whose window is not opened by a
    // descendant of the launched process (single-instance launchers, D-Bus activation).
    property string appId
    property bool restartOnCrash: true
    property bool autoStart: true
    // Created by OverlayShell for an unclaimed toplevel; destroyed when that toplevel goes away.
    property bool ephemeral: false
    property alias configureInterval: throttle.interval

    property XdgSurface xdgSurface: null
    readonly property XdgToplevel toplevel: xdgSurface ? xdgSurface.toplevel : null
    readonly property alias process: proc

    title: toplevel && toplevel.title !== "" ? toplevel.title : (command.length > 0 ? command[0] : "")
    closable: toplevel !== null

    function claimToplevel(surface, pid) {
        if (xdgSurface !== null)
            return false;
        const mine = pid < 0 || proc.ownsPid(pid) || (appId !== "" && surface.toplevel.appId === appId);
        if (!mine)
            return false;
        xdgSurface = surface;
        sendSize(Qt.size(body.width, body.height));
        raise();
        surfaceItem.forceActiveFocus();
        return true;
    }

    function sendSize(size) {
        if (toplevel && size.width > 0 && size.height > 0)
            toplevel.sendConfigure(size, [XdgToplevel.ActivatedState]);
    }

    onXdgSurfaceChanged: {
        if (xdgSurface === null && ephemeral && shell) {
            shell.forgetCard(app);
            app.destroy();
        }
    }
    onCloseRequested: if (toplevel) toplevel.sendClose()
    onResizing: (w, h) => throttle.request(w, h)
    onResizeFinished: (w, h) => throttle.finish()

    Connections {
        target: app.body
        enabled: !app.resizeActive
        function onWidthChanged() { Qt.callLater(app.sendCurrentSize) }
        function onHeightChanged() { Qt.callLater(app.sendCurrentSize) }
    }
    function sendCurrentSize() {
        if (!resizeActive)
            sendSize(Qt.size(body.width, body.height));
    }

    ConfigureThrottle {
        id: throttle
        onConfigure: size => {
            if (app.toplevel)
                app.toplevel.sendResizing(size);
        }
        onFinished: size => app.sendSize(size)
    }

    ManagedProcess {
        id: proc
        command: app.command
        environment: app.environment
        restartOnCrash: app.restartOnCrash
    }

    Component.onCompleted: {
        if (autoStart && command.length > 0)
            proc.start();
    }

    ImeSurfaceItem {
        id: surfaceItem
        shellSurface: app.xdgSurface
        visible: app.xdgSurface !== null
        // Client-side shadows lie outside the window geometry; keep them outside the card.
        x: app.xdgSurface ? -app.xdgSurface.windowGeometry.x : 0
        y: app.xdgSurface ? -app.xdgSurface.windowGeometry.y : 0
        moveItem: app
        popupHost: popupAnchor
    }

    Text {
        anchors.centerIn: parent
        visible: app.xdgSurface === null
        width: parent.width - 32
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Qt.rgba(1, 1, 1, 0.6)
        text: proc.lastError !== "" ? proc.lastError
            : proc.running ? qsTr("Waiting for window…")
            : app.command.length > 0 ? qsTr("Not running") : ""
    }

    Item {
        id: popupAnchor
        parent: app.popupLayer
        x: app.body.x + surfaceItem.x
        y: app.body.y + surfaceItem.y
    }
}
