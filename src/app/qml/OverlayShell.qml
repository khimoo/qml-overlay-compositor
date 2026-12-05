// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell
import QmlOverlay

// One overlay window per connected screen, hosting the mapped Wayland windows and QML widgets.
OverlayCompositor {
    id: shell

    socketName: Overlay.socketName

    property bool persistLayout: true
    property color backdropColor: Qt.rgba(0.04, 0.04, 0.07, 0.55)
    property int topZ: 0
    property list<Item> cards
    // Remember the selection even while the host compositor is changing the active window.
    property Item focusCursor: null

    onPersistLayoutChanged: Overlay.persistLayout = persistLayout

    function raise(card) {
        if (card.z === topZ && topZ > 0)
            return;
        card.z = ++topZ;
        card.save();
    }

    function focusableCards() {
        // Keep registration order: raising a card must not change the next/previous targets.
        return cards.filter(card => card.placedScreen && card.visible && card.enabled);
    }

    function focusCard(card) {
        focusCursor = card;
        raise(card);
        card.focusForKeyboard();
        Overlay.focusOverlayWindow(card.Window.window);
    }

    function focusDefaultCard() {
        if (!Overlay.visible || focusCursor || Overlay.defaultFocusAppId === "")
            return;
        const card = focusableCards().find(c => c.appId === Overlay.defaultFocusAppId);
        if (card)
            focusCard(card);
    }

    function stepFocus(direction, wasVisible) {
        const candidates = focusableCards();
        if (candidates.length === 0)
            return;
        let current = wasVisible ? candidates.indexOf(focusCursor) : -1;
        if (wasVisible && current < 0)
            current = candidates.findIndex(c => c.activeFocus);
        const start = direction > 0 ? 0 : candidates.length - 1;
        const next = current < 0 ? start : (current + direction + candidates.length) % candidates.length;
        focusCard(candidates[next]);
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
        return saved === undefined;
    }

    function addWindowCard(toplevel, xdgSurface) {
        const offset = 40 * (cards.length % 8);
        // Keep ownership with the shell when the visual parent changes across outputs.
        const card = toplevelCard.createObject(shell, {
            parent: canvasFor(Overlay.resolveScreen(undefined)),
            toplevel: toplevel, xdgSurface: xdgSurface,
            cardId: Overlay.windowCardId(toplevel.appId, toplevel.title, cards.map(c => c.cardId)),
            x: 120 + offset, y: 120 + offset, width: 720, height: 480, z: topZ + 1,
        });
        if (registerCard(card))
            card.save();
        card.sendCurrentSize();
        if (!focusCursor && card.placedScreen)
            card.focusForKeyboard();
        return card;
    }

    function removeWindowCard(card) {
        if (focusCursor === card)
            focusCursor = null;
        cards = cards.filter(c => c !== card);
        card.placedScreen = null;
        card.parent = null;
        card.destroy();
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
        function onVisibleChanged() {
            if (Overlay.visible) {
                // Allow the overlay windows to become visible. An IPC focus step can select
                // a card first, in which case focusDefaultCard leaves it alone.
                Qt.callLater(shell.focusDefaultCard);
            } else {
                shell.focusCursor = null;
                shell.clearClientKeyboardFocus();
            }
        }
        function onFocusStepRequested(direction, wasVisible) {
            shell.stepFocus(direction, wasVisible);
        }
        function onResetLayoutRequested() {
            shell.topZ = 0;
            for (const card of shell.cards) {
                card.applyPlacement(card.initialPlacement);
                shell.topZ = Math.max(shell.topZ, card.z);
            }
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
        onToplevelCreated: (toplevel, xdgSurface) => windowMapping.createObject(shell, {
            toplevel: toplevel, xdgSurface: xdgSurface,
        })
    }

    Component {
        id: windowMapping
        QtObject {
            id: mapping
            required property XdgToplevel toplevel
            required property XdgSurface xdgSurface
            readonly property WaylandSurface surface: xdgSurface ? xdgSurface.surface : null
            property Item card: null
            property bool finished: false

            function sync() {
                // app_id and title can arrive after toplevelCreated but before the first buffer.
                if (toplevel && surface && surface.hasContent) {
                    if (!card)
                        card = shell.addWindowCard(toplevel, xdgSurface);
                } else {
                    unmap();
                }
            }

            function unmap() {
                if (card) {
                    shell.removeWindowCard(card);
                    card = null;
                }
            }

            function finish() {
                if (finished)
                    return;
                finished = true;
                unmap();
                destroy();
            }

            property Connections surfaceEvents: Connections {
                target: mapping.surface
                enabled: !mapping.finished
                function onHasContentChanged() { mapping.sync() }
                function onSurfaceDestroyed() { mapping.finish() }
            }
            onToplevelChanged: if (toplevel === null) finish()
            Component.onCompleted: sync()
        }
    }

    Component {
        id: toplevelCard
        ToplevelCard {}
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
