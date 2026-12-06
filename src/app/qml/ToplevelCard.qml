// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtWayland.Compositor.XdgShell
import QmlOverlay

DesktopCard {
    id: card

    required property XdgSurface xdgSurface
    required property XdgToplevel toplevel

    title: toplevel ? (toplevel.title || toplevel.appId || qsTr("Untitled window")) : ""
    closable: true
    readonly property string appId: toplevel ? toplevel.appId : ""
    onCloseRequested: toplevel?.sendClose()

    transientDepth: {
        let depth = 0;
        for (let ancestor = toplevel?.parentToplevel; ancestor; ancestor = ancestor.parentToplevel)
            ++depth;
        return depth;
    }

    function focusForKeyboard() {
        if (Overlay.visible)
            surfaceItem.takeFocus();
        else
            surfaceItem.forceActiveFocus(Qt.ShortcutFocusReason);
    }

    function sendSize(size) {
        if (toplevel && size.width > 0 && size.height > 0)
            toplevel.sendConfigure(size, [XdgToplevel.ActivatedState]);
    }

    function sendCurrentSize() {
        if (!resizeActive)
            sendSize(Qt.size(body.width, body.height));
    }

    onResizing: (w, h) => throttle.request(w, h)
    onResizeFinished: (w, h) => throttle.finish()

    Connections {
        target: card.body
        enabled: !card.resizeActive
        function onWidthChanged() { Qt.callLater(card.sendCurrentSize) }
        function onHeightChanged() { Qt.callLater(card.sendCurrentSize) }
    }

    ConfigureThrottle {
        id: throttle
        onConfigure: size => {
            if (card.toplevel)
                card.toplevel.sendResizing(size);
        }
        onFinished: size => card.sendSize(size)
    }

    ImeSurfaceItem {
        id: surfaceItem
        shellSurface: card.xdgSurface
        // Client-side shadows lie outside the window geometry; keep them outside the card.
        x: card.xdgSurface ? -card.xdgSurface.windowGeometry.x : 0
        y: card.xdgSurface ? -card.xdgSurface.windowGeometry.y : 0
        moveItem: card
        popupHost: popupAnchor
    }

    Item {
        id: popupAnchor
        parent: card.popupLayer
        x: card.body.x + surfaceItem.x
        y: card.body.y + surfaceItem.y
    }
}
