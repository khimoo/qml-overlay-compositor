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
    readonly property alias xdgShell: xdgShell

    onPersistLayoutChanged: Overlay.persistLayout = persistLayout

    onSurfaceActivationRequested: surface => {
        const card = focusableCards().find(c => c.xdgSurface?.surface === surface);
        if (!card)
            return;
        Overlay.visible = true;
        Overlay.useCard(card);
        focusCard(card);
    }

    function topmostCard(canvas, scenePosition) {
        let top = null;
        for (const card of cards) {
            if (card.parent !== canvas || !card.visible)
                continue;
            if (scenePosition !== undefined
                && (!card.enabled || !card.containsPointer(scenePosition)))
                continue;
            if (!top || card.z >= top.z)
                top = card;
        }
        return top;
    }

    function raise(card) {
        if (card.stackOrder === topZ && topZ > 0)
            return;
        card.stackOrder = ++topZ;
        card.save();
    }

    function focusableCards() {
        return cards.filter(card => card.placedScreen && card.visible && card.enabled);
    }

    function focusCard(card) {
        focusCursor = card;
        raise(card);
        card.focusForKeyboard();
        Overlay.focusOverlayWindow(card.Window.window);
    }

    function focusCardFromPointer(card) {
        focusCursor = card;
        raise(card);
        card.focusForKeyboard();
        Overlay.focusOverlayWindowFromPointer(card.Window.window);
    }

    function focusDefaultCard() {
        if (!Overlay.visible || focusCursor || Overlay.defaultFocusAppId === "")
            return;
        const card = focusableCards().find(c => c.appId === Overlay.defaultFocusAppId);
        if (card) {
            Overlay.useCard(card);
            focusCard(card);
        }
    }

    function stepFocus(direction, wasVisible) {
        const candidates = focusableCards();
        let current = null;
        if (wasVisible)
            current = candidates.includes(focusCursor) ? focusCursor : candidates.find(c => c.activeFocus) ?? null;
        const card = Overlay.stepFocus(candidates, direction, current);
        if (card)
            focusCard(card);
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
        card.stackOrder = card.z;
        card.captureInitial();
        const saved = Overlay.placement(card.cardId);
        if (saved !== undefined) {
            card.applyPlacement(saved);
            if (card.transientDepth > 0)
                card.stackOrder = card.initialPlacement.z;
        }
        card.z = Qt.binding(() => card.transientDepth === 0 ? card.stackOrder
            : card.transientDepth * (topZ + 1) + Math.max(0, card.stackOrder));
        topZ = Math.max(topZ, card.stackOrder);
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
        if (!focusCursor && card.placedScreen) {
            Overlay.useCard(card);
            card.focusForKeyboard();
        }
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
                shell.topZ = Math.max(shell.topZ, card.stackOrder);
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
        id: xdgShell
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
                    readonly property alias popupPlane: popupPlane

                    Item {
                        id: popupPlane
                        z: Number.MAX_VALUE
                    }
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
