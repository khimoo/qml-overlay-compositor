// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import QmlOverlay

// Frame for anything placed on the overlay: title bar drag, edge resize, click to raise,
// rounded clipping. Children go into the area below the title bar.
FocusScope {
    id: card

    readonly property bool isDesktopCard: true
    // Key in layout.json. Cards without one are not persisted.
    property string cardId
    // Output to show on: a port name ("DP-1"), an identity map from layout.json, or
    // undefined for the primary screen.
    property var output
    property string title
    property color color: "#ee1e1f26"
    property color titleColor: "#e8e8ef"
    property color accentColor: "#7c8cff"
    property real radius: 12
    property int titleBarHeight: 30
    property int resizeMargin: 6
    property int minimumWidth: 160
    property int minimumHeight: 100
    property bool resizable: true
    property bool closable: false

    default property alias content: body.data
    readonly property alias body: body
    // Unclipped layer above the card, for things that may extend past its edges.
    readonly property alias popupLayer: popupLayer
    readonly property bool interacting: movePointer.active || resizeActive

    // Set by OverlayShell.
    property real stackOrder: 0
    property int transientDepth: 0
    property QtObject shell
    property var placedScreen: null

    property bool resizeActive: false
    // Pressed point in card coordinates while the title bar is dragged.
    property point grabOffset
    property var initialPlacement

    signal resizeStarted()
    signal resizing(int bodyWidth, int bodyHeight)
    signal resizeFinished(int bodyWidth, int bodyHeight)
    signal closeRequested()

    function focusForKeyboard() {
        shell.clearClientKeyboardFocus();
        forceActiveFocus(Qt.ShortcutFocusReason);
    }

    function raise() {
        if (shell)
            shell.raise(card);
    }

    function focusFromPress() {
        if (!shell)
            return;
        Overlay.useCard(card);
        shell.focusCard(card);
    }

    function containsPointer(scenePosition) {
        const point = mapFromItem(null, scenePosition);
        const margin = resizable ? resizeMargin : 0;
        return point.x >= -margin && point.x < width + margin
            && point.y >= -margin && point.y < height + margin;
    }

    function captureInitial() {
        initialPlacement = { output: output, x: x, y: y, w: width, h: height, z: stackOrder };
    }

    function applyPlacement(p) {
        output = p.output;
        x = p.x;
        y = p.y;
        width = p.w;
        height = p.h;
        stackOrder = p.z;
    }

    function save() {
        if (cardId === "" || !placedScreen)
            return;
        Overlay.storePlacement(cardId, {
            output: Overlay.outputIdentity(placedScreen),
            x: Math.round(x), y: Math.round(y), w: Math.round(width), h: Math.round(height), z: stackOrder,
        });
    }

    function dragTo(global) {
        const step = Overlay.dragCard(placedScreen, global, grabOffset, Qt.size(width, height), titleBarHeight);
        if (!step.screen)
            return;
        if (step.screen !== placedScreen) {
            output = Overlay.outputIdentity(step.screen);
            shell.placeCard(card);
        }
        x = step.x;
        y = step.y;
    }

    function resizeFrom(edges, start, dx, dy) {
        let nx = start.x, ny = start.y, nw = start.width, nh = start.height;
        if (edges & Qt.LeftEdge) {
            nw = Math.max(minimumWidth, start.width - dx);
            nx = start.x + start.width - nw;
        } else if (edges & Qt.RightEdge) {
            nw = Math.max(minimumWidth, start.width + dx);
        }
        if (edges & Qt.TopEdge) {
            nh = Math.max(minimumHeight, start.height - dy);
            ny = start.y + start.height - nh;
        } else if (edges & Qt.BottomEdge) {
            nh = Math.max(minimumHeight, start.height + dy);
        }
        x = nx;
        y = ny;
        width = nw;
        height = nh;
        resizing(body.width, body.height);
    }

    onInteractingChanged: {
        Overlay.setCardInteracting(card, interacting);
        if (interacting && shell)
            shell.clearClientMouseFocus();
    }

    Connections {
        target: Overlay
        function onVisibleChanged() {
            if (!Overlay.visible && movePointer.active) {
                movePointer.stop();
                card.save();
            }
        }
    }

    PointerTracker {
        id: movePointer
        onMoved: global => card.dragTo(global)
        onReleased: global => {
            card.dragTo(global);
            card.save();
        }
    }

    // Rendering the frame into a layer and masking it is what rounds the corners of a live
    // client surface; Item.clip only clips to rectangles.
    Item {
        id: frame
        // Qt allows descendant handlers to take over the fallback's protected grab.
        parent: cardPressFallback
        anchors.fill: parent
        layer.enabled: card.radius > 0 && GraphicsInfo.api !== GraphicsInfo.Software
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: frameMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        Rectangle {
            anchors.fill: parent
            color: card.color
            radius: card.radius
        }

        DecorationDragArea {
            id: titleBar
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: card.titleBarHeight
            containmentMask: QtObject {
                function contains(point: point): bool {
                    const margin = card.resizable ? card.resizeMargin : 0;
                    return point.x >= margin && point.x < titleBar.width - margin
                        && point.y >= margin && point.y < titleBar.height;
                }
            }

            Text {
                anchors {
                    left: parent.left
                    right: closeButton.visible ? closeButton.left : parent.right
                    verticalCenter: parent.verticalCenter
                    leftMargin: 12
                    rightMargin: 8
                }
                text: card.title
                color: card.titleColor
                elide: Text.ElideRight
                font.pixelSize: 13
                font.bold: true
            }

            MouseArea {
                id: closeButton
                anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: card.resizeMargin + 2 }
                width: height
                height: Math.min(parent.height, 22)
                visible: card.closable
                hoverEnabled: true
                preventStealing: true
                cursorShape: Qt.PointingHandCursor

                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Close window")
                Accessible.onPressAction: card.closeRequested()
                onClicked: card.closeRequested()

                Rectangle {
                    anchors.fill: parent
                    radius: 4
                    color: closeButton.pressed ? Qt.rgba(1, 1, 1, 0.2)
                        : closeButton.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                }

                Text {
                    anchors.centerIn: parent
                    text: "×"
                    color: card.titleColor
                    font.pixelSize: 16
                }
            }

            onDraggingChanged: {
                if (dragging && card.placedScreen) {
                    card.grabOffset = card.mapFromItem(null, pressScene);
                    movePointer.start();
                }
            }
        }

        Item {
            id: body
            anchors { left: parent.left; right: parent.right; top: titleBar.bottom; bottom: parent.bottom }
            clip: true
        }
    }

    Item {
        id: frameMask
        anchors.fill: parent
        layer.enabled: true
        visible: false
        Rectangle {
            anchors.fill: parent
            radius: card.radius
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: card.radius
        color: "transparent"
        border.width: 1
        border.color: card.activeFocus || (card.shell && card.shell.topmostCard(card.parent) === card) ? card.accentColor : Qt.rgba(1, 1, 1, 0.12)
    }

    Item {
        id: popupLayer
        parent: card.shell && card.parent ? card.parent.popupPlane : card
        x: parent === card ? 0 : card.x
        y: parent === card ? 0 : card.y
        z: card.z
        visible: card.visible && card.parent !== null
        enabled: card.enabled
    }

    MouseArea {
        id: cardPressFallback
        anchors.fill: parent
        z: -1
        acceptedButtons: Qt.AllButtons
        preventStealing: true
        onWheel: wheel => wheel.accepted = true
    }

    Item {
        id: cardPressObserver
        anchors.fill: parent
        z: 20
        PointHandler {
            onActiveChanged: {
                if (active && card.shell?.topmostCard(card.parent, point.scenePosition) === card)
                    card.focusFromPress();
            }
        }
    }

    component DecorationDragArea: MouseArea {
        id: decoration
        property point pressScene
        property bool dragging: false
        acceptedButtons: Qt.AllButtons
        preventStealing: true
        onPressed: mouse => {
            if (mouse.button === Qt.LeftButton)
                pressScene = mapToItem(null, mouse.x, mouse.y);
        }
        onPositionChanged: mouse => {
            if (!Overlay.visible || !(pressedButtons & Qt.LeftButton))
                return;
            const position = mapToItem(null, mouse.x, mouse.y);
            if (!dragging && Math.max(Math.abs(position.x - pressScene.x), Math.abs(position.y - pressScene.y)) > drag.threshold)
                dragging = true;
        }
        onReleased: mouse => {
            if (mouse.button === Qt.LeftButton)
                dragging = false;
        }
        onCanceled: dragging = false
        onWheel: wheel => wheel.accepted = true
    }

    component ResizeEdge: Item {
        id: edge
        required property int edges
        property rect start

        z: 30
        visible: card.resizable
        containmentMask: QtObject {
            function contains(point: point): bool {
                if (point.x < 0 || point.x >= edge.width || point.y < 0 || point.y >= edge.height)
                    return false;
                if (closeButton.visible && closeButton.contains(closeButton.mapFromItem(edge, point)))
                    return false;
                return !card.shell || card.shell.topmostCard(card.parent, edge.mapToItem(null, point)) === card;
            }
        }

        HoverHandler {
            cursorShape: (edge.edges === (Qt.LeftEdge | Qt.TopEdge) || edge.edges === (Qt.RightEdge | Qt.BottomEdge)) ? Qt.SizeFDiagCursor
                : (edge.edges === (Qt.RightEdge | Qt.TopEdge) || edge.edges === (Qt.LeftEdge | Qt.BottomEdge)) ? Qt.SizeBDiagCursor
                : (edge.edges & (Qt.LeftEdge | Qt.RightEdge)) ? Qt.SizeHorCursor : Qt.SizeVerCursor
        }
        MouseArea {
            parent: cardPressFallback
            x: edge.x
            y: edge.y
            width: edge.width
            height: edge.height
            z: -1
            visible: edge.visible
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            containmentMask: QtObject {
                function contains(point: point): bool {
                    return edge.contains(point) && !card.contains(card.mapFromItem(edge, point));
                }
            }
            onPressed: mouse => {
                if (mouse.button === Qt.LeftButton)
                    card.focusFromPress();
            }
            onWheel: wheel => wheel.accepted = true

            Item {
                anchors.fill: parent
                // Qt must deliver the press to the client or fallback before the DragHandler sees it.
                z: -1
                containmentMask: edge.containmentMask

                DragHandler {
                    enabled: Overlay.visible
                    target: null
                    grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.ApprovesCancellation

                    function resize() {
                        card.resizeFrom(edge.edges, edge.start,
                                        centroid.scenePosition.x - centroid.scenePressPosition.x,
                                        centroid.scenePosition.y - centroid.scenePressPosition.y);
                    }

                    onActiveChanged: {
                        if (active) {
                            edge.start = Qt.rect(card.x, card.y, card.width, card.height);
                            card.resizeActive = true;
                            card.resizeStarted();
                            resize();
                        } else {
                            card.resizeActive = false;
                            card.resizeFinished(body.width, body.height);
                            card.save();
                        }
                    }
                    onCentroidChanged: {
                        if (active)
                            resize();
                    }
                }
            }
        }
    }

    ResizeEdge { edges: Qt.LeftEdge; x: -card.resizeMargin; y: card.resizeMargin; width: 2 * card.resizeMargin; height: card.height - 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.RightEdge; x: card.width - card.resizeMargin; y: card.resizeMargin; width: 2 * card.resizeMargin; height: card.height - 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.TopEdge; x: card.resizeMargin; y: -card.resizeMargin; width: card.width - 2 * card.resizeMargin; height: 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.BottomEdge; x: card.resizeMargin; y: card.height - card.resizeMargin; width: card.width - 2 * card.resizeMargin; height: 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.LeftEdge | Qt.TopEdge; x: -card.resizeMargin; y: -card.resizeMargin; width: 2 * card.resizeMargin; height: 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.RightEdge | Qt.TopEdge; x: card.width - card.resizeMargin; y: -card.resizeMargin; width: 2 * card.resizeMargin; height: 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.LeftEdge | Qt.BottomEdge; x: -card.resizeMargin; y: card.height - card.resizeMargin; width: 2 * card.resizeMargin; height: 2 * card.resizeMargin }
    ResizeEdge { edges: Qt.RightEdge | Qt.BottomEdge; x: card.width - card.resizeMargin; y: card.height - card.resizeMargin; width: 2 * card.resizeMargin; height: 2 * card.resizeMargin }
}
