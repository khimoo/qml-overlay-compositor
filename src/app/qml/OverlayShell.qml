// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import QmlOverlay

// Root object of a shell.qml. Cards (DesktopCard, ManagedApp) declared inside it are shown
// on the overlay window of their output; one overlay window exists per connected screen.
OverlayCompositor {
    id: shell

    socketName: Overlay.socketName

    property bool persistLayout: true
    property color backdropColor: Qt.rgba(0.04, 0.04, 0.07, 0.55)
    // Card for toplevels no ManagedApp claims, e.g. dialogs or apps started from a terminal
    // inside the overlay. Set to null to leave them unmapped.
    property Component unmanagedCard: Component {
        ManagedApp {}
    }

    property int topZ: 0
    property list<Item> cards

    onPersistLayoutChanged: Overlay.persistLayout = persistLayout

    function raise(card) {
        if (card.z === topZ && topZ > 0)
            return;
        card.z = ++topZ;
    }

    function canvasFor(screen) {
        for (let i = 0; i < outputs.count; ++i) {
            const output = outputs.objectAt(i);
            if (output && output.targetScreen === screen)
                return output.window.canvas;
        }
        return null;
    }

    function placeCard(card) {
        const screen = Overlay.resolveScreen(card.output);
        const canvas = screen ? canvasFor(screen) : null;
        card.placedScreen = canvas ? screen : null;
        // A null parent keeps the card and its client alive but unrendered until its output returns.
        card.parent = canvas;
    }

    function placeCards() {
        for (const card of cards)
            placeCard(card);
    }

    function registerCard(card) {
        card.shell = shell;
        card.captureInitial();
        const saved = Overlay.placement(card.cardId);
        if (saved !== undefined)
            card.applyPlacement(saved);
        topZ = Math.max(topZ, card.z);
        cards.push(card);
        placeCard(card);
    }

    function adoptToplevel(toplevel, xdgSurface) {
        const pid = xdgSurface.surface.client.processId;
        for (const card of cards) {
            if (card.claimToplevel && card.claimToplevel(xdgSurface, pid))
                return;
        }
        // app_id arrives after the toplevel is created; give appId-based claims one more try.
        toplevel.appIdChanged.connect(function retry() {
            toplevel.appIdChanged.disconnect(retry);
            if (!xdgSurface.surface || cards.some(c => c.xdgSurface === xdgSurface))
                return;
            for (const card of cards) {
                if (card.claimToplevel && card.claimToplevel(xdgSurface, pid))
                    return;
            }
            showUnmanaged(xdgSurface);
        });
        Qt.callLater(function () {
            if (toplevel.appId === "" && xdgSurface.surface && !cards.some(c => c.xdgSurface === xdgSurface))
                showUnmanaged(xdgSurface);
        });
    }

    function showUnmanaged(xdgSurface) {
        if (!unmanagedCard)
            return;
        const offset = 40 * (cards.length % 8);
        // The QObject parent keeps the card alive across output hotplug; the visual parent is
        // set up front only to avoid Qt warning about an item outside any scene.
        const card = unmanagedCard.createObject(shell, {
            parent: canvasFor(Overlay.resolveScreen(undefined)),
            ephemeral: true,
            x: 120 + offset, y: 120 + offset, width: 720, height: 480,
        });
        registerCard(card);
        card.claimToplevel(xdgSurface, -1);
        raise(card);
    }

    function forgetCard(card) {
        cards = cards.filter(c => c !== card);
    }

    Component.onCompleted: {
        Overlay.persistLayout = persistLayout;
        for (let i = 0; i < data.length; ++i) {
            if (data[i].isDesktopCard === true)
                registerCard(data[i]);
        }
    }

    Connections {
        target: Overlay
        function onResetLayoutRequested() {
            for (const card of shell.cards)
                card.resetToInitial();
            shell.placeCards();
        }
        function onReclaimRequested() {
            for (const card of shell.cards) {
                const p = Overlay.reclaimPlacement(card.output, card.x, card.y, card.width, card.height);
                if (p === undefined)
                    continue;
                card.output = p.output;
                card.x = p.x;
                card.y = p.y;
                card.width = p.w;
                card.height = p.h;
                shell.placeCard(card);
                card.save();
            }
        }
    }

    XdgShell {
        onToplevelCreated: (toplevel, xdgSurface) => shell.adoptToplevel(toplevel, xdgSurface)
    }

    // Asking for server-side decorations makes clients drop their own title bars; the
    // card's frame is the only decoration.
    XdgDecorationManagerV1 {
        preferredMode: XdgToplevel.ServerSideDecoration
    }

    Instantiator {
        id: outputs
        model: Overlay.screens

        delegate: WaylandOutput {
            id: output
            required property QtObject targetScreen

            compositor: shell
            sizeFollowsWindow: true

            window: Window {
                id: overlayWindow
                property bool configured: false
                readonly property alias canvas: canvas

                // The screen itself is set in configureOverlayWindow; QML's Window.screen takes
                // a different type than the QScreen the model holds.
                width: output.targetScreen.geometry.width
                height: output.targetScreen.geometry.height
                color: "transparent"
                flags: Qt.FramelessWindowHint
                // Shown only after the layer-shell role is set; a window shown first would be
                // mapped as an ordinary toplevel.
                visible: configured && Overlay.visible

                Rectangle {
                    anchors.fill: parent
                    color: shell.backdropColor
                }
                Item {
                    id: canvas
                    anchors.fill: parent
                }

                Component.onCompleted: {
                    Overlay.configureOverlayWindow(overlayWindow, output.targetScreen, canvas);
                    configured = true;
                }
            }
        }

        onObjectAdded: Qt.callLater(shell.placeCards)
        onObjectRemoved: (index, output) => {
            for (const card of shell.cards) {
                if (card.parent === output.window.canvas) {
                    card.parent = null;
                    card.placedScreen = null;
                }
            }
            Qt.callLater(shell.placeCards);
        }
    }
}
