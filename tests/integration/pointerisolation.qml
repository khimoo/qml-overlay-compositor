// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item embedded: cards.find(c => c.appId === "org.example.QocClient") ?? null

    DesktopCard {
        id: front
        output: "LEFT-1"
        x: 100; y: 100; width: 300; height: 200
    }

    Component {
        id: draggableWidget
        Item {
            width: parent.width
            height: parent.height
            DragHandler {}
        }
    }

    Component {
        id: flickableWidget
        Flickable {
            anchors.fill: parent
            contentWidth: width + 300
            contentX: 50
            acceptedButtons: Qt.LeftButton
            boundsBehavior: Flickable.StopAtBounds
        }
    }

    ManagedApp {
        command: ["sh", "-c", "QOC_TEST_REPORT_POINTER=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    ManagedApp {
        id: transientClient
        autoStart: false
        command: ["sh", "-c", "QOC_TEST_TITLE='Dialog parent' QOC_TEST_TRANSIENTS=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    ManagedApp {
        id: wheelTargetClient
        autoStart: false
        command: ["sh", "-c", "QOC_TEST_TITLE='Wheel target' QOC_TEST_REPORT_POINTER=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    ManagedApp {
        id: vanishingClient
        autoStart: false
        command: ["sh", "-c", "QOC_TEST_TITLE='Vanishing' QOC_TEST_DESTROY_ON_PRESS=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        id: suite
        name: "pointerIsolation"
        when: front.parent !== null && front.Window.window.visible
              && shell.embedded !== null && shell.embedded.parent !== null
        property var mouseFocus: null
        property int focusEntries: 0
        property int finished: 0

        Connections {
            target: shell.defaultSeat
            function onMouseFocusChanged(view) {
                suite.mouseFocus = view;
                if (view)
                    ++suite.focusEntries;
            }
        }

        function cleanupTestCase() {
            if (finished === 25) {
                console.log("PASS");
                Qt.exit(0);
            } else {
                console.error("FAIL: only " + finished + " of 25 pointer isolation cases passed");
                Qt.exit(1);
            }
        }

        function test_clickOverlap_data() {
            return [
                { tag: "plain body", draggable: false, touch: false },
                { tag: "body with a drag handler", draggable: true, touch: false },
                { tag: "touch drag on body", draggable: true, touch: true },
            ];
        }

        function test_clickOverlap(data) {
            const embedded = shell.embedded;
            embedded.output = front.output;
            shell.placeCard(embedded);
            embedded.x = front.x;
            embedded.y = front.y;
            front.raise();
            const rearZ = embedded.z;
            const y = front.y + front.titleBarHeight + 40;
            const x = front.x + 60;
            if (data.draggable) {
                const widget = createTemporaryObject(draggableWidget, front.body);
                const rearWidget = createTemporaryObject(draggableWidget, embedded.body);
                verify(widget && rearWidget);
                const canvas = front.parent;
                let focusedOnPress;
                if (data.touch) {
                    const touch = touchEvent(canvas);
                    touch.press(0, canvas, x, y).commit();
                    focusedOnPress = shell.focusCursor;
                    touch.move(0, canvas, x + 32, y).commit();
                    touch.move(0, canvas, x + 52, y).commit();
                    touch.release(0, canvas, x + 52, y).commit();
                } else {
                    mousePress(canvas, x, y);
                    focusedOnPress = shell.focusCursor;
                    mouseMove(canvas, x + 32, y);
                    mouseMove(canvas, x + 52, y);
                    mouseRelease(canvas, x + 52, y);
                }
                if (widget.x === 0)
                    console.error("FAIL: " + data.tag + " did not move the front widget");
                compare(focusedOnPress, front);
                verify(widget.x > 0, "The front body widget should move");
                compare(rearWidget.x, 0);
            } else {
                mouseClick(front.parent, x, y);
            }
            compare(shell.focusCursor, front);
            compare(embedded.z, rearZ);
            verify(!embedded.activeFocus);
            ++finished;
        }

        function test_dragOverlap_data() {
            return [
                { tag: "title over body", x: 150, y: 112, rearY: 65, resize: false },
                { tag: "title over title", x: 150, y: 112, rearY: 100, resize: false },
                { tag: "inner resize edge", x: 397, y: 200, rearY: 100, resize: true },
                { tag: "outer resize edge", x: 403, y: 200, rearY: 100, resize: true },
            ];
        }

        function test_dragOverlap(data) {
            const rear = shell.embedded;
            const canvas = front.parent;
            rear.output = front.output;
            shell.placeCard(rear);
            rear.x = 100;
            rear.y = data.rearY;
            rear.width = 400;
            rear.height = 250;
            front.x = 100;
            front.y = 100;
            front.width = 300;
            front.height = 200;
            front.raise();
            const rearZ = rear.z;
            const nextX = data.x + 32;
            const endX = data.x + 52;

            mousePress(canvas, data.x, data.y);
            const focusedOnPress = shell.focusCursor;
            const rearZOnPress = rear.z;
            mouseMove(canvas, nextX, data.y);
            const interactingOnMove = front.interacting;
            const resizingOnMove = front.resizeActive;
            mouseMove(canvas, endX, data.y);
            mouseRelease(canvas, endX, data.y);

            compare(focusedOnPress, front);
            compare(rearZOnPress, rearZ);
            compare(shell.focusCursor, front);
            compare(rear.z, rearZ);
            verify(front.z > rear.z);
            verify(interactingOnMove);
            compare(resizingOnMove, data.resize);
            verify(data.resize ? front.width > 300 : front.x > 100);
            ++finished;
        }

        function test_innerEdgeOverDraggableBody_data() {
            return [
                { tag: "DragHandler", flickable: false, touch: false },
                { tag: "Flickable mouse", flickable: true, touch: false },
                { tag: "Flickable touch", flickable: true, touch: true },
            ];
        }

        function test_innerEdgeOverDraggableBody(data) {
            const canvas = front.parent;
            const widget = createTemporaryObject(data.flickable ? flickableWidget : draggableWidget, front.body);
            verify(widget);
            front.x = 100;
            front.y = 100;
            front.width = 300;
            front.height = 200;
            front.raise();

            if (data.touch) {
                const touch = touchEvent(canvas);
                touch.press(0, canvas, 103, 200).commit();
                try {
                    touch.move(0, canvas, 135, 200).commit();
                    tryCompare(front, "width", 268);
                    touch.move(0, canvas, 155, 200).commit();
                    tryCompare(front, "width", 248);
                } finally {
                    touch.release(0, canvas, 155, 200).commit();
                }
            } else {
                mousePress(canvas, 103, 200);
                mouseMove(canvas, 135, 200);
                mouseMove(canvas, 155, 200);
                mouseRelease(canvas, 155, 200);
            }

            const bodyX = data.flickable ? widget.contentX : widget.x;
            const initialBodyX = data.flickable ? 50 : 0;
            if (front.width !== 248 || bodyX !== initialBodyX)
                console.error("FAIL: " + data.tag + " inner-edge drag left card width " + front.width + " and body x=" + bodyX);
            compare(front.width, 248, "The inner-edge drag should resize the QML card");
            compare(bodyX, initialBodyX, "The inner-edge drag should leave the body widget in place");
            ++finished;
        }

        function test_transientStacking() {
            transientClient.start();
            const findCard = title => shell.cards.find(card => card.title === title);
            tryVerify(() => findCard("Test dialog") && findCard("Dialog parent"));
            const dialog = findCard("Test dialog");
            const owner = findCard("Dialog parent");
            for (const card of [dialog, owner]) {
                card.output = front.output;
                shell.placeCard(card);
            }
            dialog.applyPlacement({output: front.output, x: 220, y: 160, w: 250, h: 180, z: -10});
            owner.x = 120;
            owner.y = 140;
            front.x = 200;
            front.y = 140;
            front.raise();
            verify(dialog.z > front.z);

            const canvas = front.parent;
            mouseClick(canvas, owner.x + 20, owner.y + owner.titleBarHeight + 20);
            compare(shell.focusCursor, owner);
            verify(dialog.z > owner.z);

            const anchor = owner.popupLayer.children[0];
            tryVerify(() => anchor.children.length > 0);
            const popup = anchor.children[0];
            tryVerify(() => popup.width > 0 && popup.height > 0);
            const point = popup.mapToItem(canvas, popup.width / 2, popup.height / 2);
            front.x = point.x - 50;
            front.y = point.y - 50;
            front.raise();
            verify(waitForRendering(canvas));
            compare(grabImage(canvas).pixel(Math.round(point.x), Math.round(point.y)), Qt.rgba(0, 128 / 255, 128 / 255, 1));
            mouseMove(canvas, point.x, point.y);
            tryVerify(() => mouseFocus && mouseFocus.surface === popup.surface);
            ++finished;
        }

        function test_hoverThroughCard_data() {
            return [
                { tag: "title drag", x: 150, y: 110, resize: false },
                { tag: "edge resize", x: 400, y: 200, resize: true },
                { tag: "touch resize", x: 400, y: 200, resize: true, touch: true },
            ];
        }

        function test_hoverThroughCard(data) {
            const canvas = front.parent;
            const embedded = shell.embedded;
            embedded.output = front.output;
            shell.placeCard(embedded);
            // The press lands outside the client; the move that activates the gesture
            // and the subsequent moves land over its surface.
            embedded.x = data.x + 15;
            embedded.y = 60;
            embedded.width = 600 - embedded.x;
            embedded.height = 300;
            front.x = 100;
            front.y = 100;
            front.width = 300;
            front.raise();

            // Establish a real Wayland hover before pressing the card decoration.
            mouseMove(canvas, 500, 330);
            tryVerify(() => mouseFocus && mouseFocus.surface === embedded.xdgSurface.surface);
            const touch = data.touch ? touchEvent(canvas) : null;
            if (touch) {
                touch.press(0, canvas, data.x, data.y).commit();
                touch.move(0, canvas, data.x + 30, data.y).commit();
                if (!front.interacting)
                    waitForRendering(canvas);
            } else {
                mousePress(canvas, data.x, data.y);
                mouseMove(canvas, data.x + 30, data.y);
            }
            try {
                verify(front.interacting);
                compare(front.resizeActive, data.resize);
                compare(mouseFocus, null);

                const entries = focusEntries;
                if (touch) {
                    touch.move(0, canvas, 500, data.y).commit();
                    touch.move(0, canvas, 530, data.y).commit();
                } else {
                    mouseMove(canvas, 500, data.y);
                    mouseMove(canvas, 530, data.y);
                }
                mouseWheel(canvas, 500, 330, 0, 120, touch ? Qt.NoButton : Qt.LeftButton);
                verify(waitForRendering(canvas));
                compare(mouseFocus, null);
                compare(focusEntries, entries);
            } finally {
                if (touch)
                    touch.release(0, canvas, 530, data.y).commit();
                else
                    mouseRelease(canvas, 530, data.y);
            }
            compare(front.interacting, false);
            // Hover an exposed part of the same client after the drop.
            mouseMove(canvas, 470, 330);
            tryVerify(() => mouseFocus && mouseFocus.surface === embedded.xdgSurface.surface);
            ++finished;
        }

        function test_innerEdgeClientInput_data() {
            return [
                { tag: "left click", x: 103, y: 200, wheel: false },
                { tag: "right click", x: 397, y: 200, wheel: false },
                { tag: "bottom click", x: 250, y: 297, wheel: false },
                { tag: "left wheel", x: 103, y: 200, wheel: true },
                { tag: "right wheel", x: 397, y: 200, wheel: true },
                { tag: "bottom wheel", x: 250, y: 297, wheel: true },
                { tag: "right wheel after hover", x: 397, y: 200, wheel: true, fromClient: true },
                { tag: "right drag", x: 397, y: 200, dx: 32 },
                { tag: "left inward drag", x: 103, y: 200, dx: 32 },
            ];
        }

        function test_innerEdgeClientInput(data) {
            const card = shell.embedded;
            const canvas = front.parent;
            front.x = 85;
            front.y = 85;
            front.width = 330;
            front.height = 230;
            card.x = 100;
            card.y = 100;
            card.width = 300;
            card.height = 200;
            shell.focusCard(card);
            const rearZ = front.z;
            tryCompare(card.body.children[0], "width", card.body.width);
            tryCompare(card.body.children[0], "height", card.body.height);
            const previousTitle = card.title;

            mouseMove(canvas, 250, 200);
            tryVerify(() => mouseFocus && mouseFocus.surface === card.xdgSurface.surface);
            if (!data.fromClient) {
                mouseMove(canvas, 500, 330);
                tryCompare(suite, "mouseFocus", null);
            }
            mouseMove(canvas, data.x, data.y);
            const drag = data.dx !== undefined;
            const widthAfterDrag = data.x < 250 ? 268 : 332;
            if (drag) {
                mousePress(canvas, data.x, data.y);
                mouseMove(canvas, data.x + data.dx, data.y);
                const resized = card.resizeActive && card.width === widthAfterDrag;
                mouseRelease(canvas, data.x + data.dx, data.y);
                verify(resized, "The front Wayland card should resize");
                verify(!card.resizeActive);
            } else if (data.wheel) {
                mouseWheel(canvas, data.x, data.y, 0, 120);
            } else {
                mouseClick(canvas, data.x, data.y);
            }

            const prefix = drag ? "Release " : data.wheel ? "Wheel " : "Click ";
            const suffix = data.wheel ? " at " + (data.x - card.x) + "," + (data.y - card.y - card.titleBarHeight) : "";
            const received = () => card.title !== previousTitle && card.title.startsWith(prefix) && card.title.endsWith(suffix);
            try {
                tryVerify(() => {
                    shell.processWaylandEvents();
                    return received();
                }, 2000);
            } finally {
                if (!received()) {
                    console.error("FAIL: " + data.tag + " expected " + prefix.trim() + ", got " + card.title);
                }
            }
            compare(card.width, drag ? widthAfterDrag : 300);
            compare(card.height, 200);
            compare(shell.focusCursor, card);
            compare(front.z, rearZ);
            verify(!front.activeFocus);
            ++finished;
        }

        function test_wheelWhileClientButtonHeld() {
            const pressed = shell.embedded;
            wheelTargetClient.start();
            const findTarget = () => shell.cards.find(card => card.title === "Wheel target");
            tryVerify(() => findTarget());
            const target = findTarget();
            const canvas = front.parent;
            for (const card of [pressed, target]) {
                card.output = front.output;
                shell.placeCard(card);
                card.y = 100;
                card.width = 200;
                card.height = 200;
                card.raise();
                tryCompare(card.body.children[0], "width", card.body.width);
            }
            pressed.x = 80;
            target.x = 550;
            mouseMove(canvas, 150, 200);
            tryVerify(() => mouseFocus && mouseFocus.surface === pressed.xdgSurface.surface);
            const previousTitle = pressed.title;
            const entries = focusEntries;
            mousePress(canvas, 150, 200);
            let wheelTitle = "";
            let focusAfterWheel;
            try {
                mouseWheel(canvas, 620, 200, 0, 120, Qt.LeftButton);
                focusAfterWheel = mouseFocus?.surface;
                tryVerify(() => {
                    shell.processWaylandEvents();
                    return pressed.title !== previousTitle || target.title !== "Wheel target";
                });
                wheelTitle = pressed.title;
            } finally {
                mouseRelease(canvas, 620, 200);
                if (!wheelTitle.startsWith("Wheel "))
                    console.error("FAIL: wheel with button held reported " + pressed.title + " on the pressed client and " + target.title + " on the other client");
            }
            compare(target.title, "Wheel target", "The other client should receive no axis event");
            compare(focusAfterWheel, pressed.xdgSurface.surface);
            compare(focusEntries, entries, "The other client should receive no enter event");
            verify(wheelTitle.startsWith("Wheel "), "The pressed client should receive the wheel");
            tryVerify(() => {
                shell.processWaylandEvents();
                return pressed.title.startsWith("Click ");
            }, 2000, "The pressed client should receive the button release");
            ++finished;
        }
    
        function test_clickAfterPressedSurfaceVanishesAndCardMoves() {
            const clicked = shell.embedded;
            const canvas = front.parent;
            vanishingClient.start();
            const findVanishing = () => shell.cards.find(card => card.title === "Vanishing");
            tryVerify(() => findVanishing());
            const vanishing = findVanishing();
            for (const card of [clicked, vanishing]) {
                card.output = front.output;
                shell.placeCard(card);
                card.y = 100;
                card.width = 200;
                card.height = 200;
                card.raise();
                tryCompare(card.body.children[0], "width", card.body.width);
            }
            clicked.x = 80;
            vanishing.x = 550;
            front.x = 100;
            front.y = 350;
            front.width = 300;
            front.height = 200;
            front.raise();

            mouseMove(canvas, 620, 200);
            tryVerify(() => mouseFocus && mouseFocus.surface === vanishing.xdgSurface.surface);
            mousePress(canvas, 620, 200);
            tryVerify(() => {
                shell.processWaylandEvents();
                return !findVanishing();
            });
            mouseRelease(canvas, 620, 200);

            mousePress(canvas, 150, 362);
            mouseMove(canvas, 182, 362);
            mouseMove(canvas, 202, 362);
            mouseRelease(canvas, 202, 362);
            verify(front.x > 100);

            clicked.raise();
            const previousTitle = clicked.title;
            mouseMove(canvas, 150, 200);
            tryVerify(() => mouseFocus && mouseFocus.surface === clicked.xdgSurface.surface);
            mouseClick(canvas, 150, 200);
            tryVerify(() => {
                shell.processWaylandEvents();
                return clicked.title !== previousTitle && clicked.title.startsWith("Click ");
            }, 2000, "The next client click should complete after a pressed surface vanished");
            ++finished;
        }
    }
}
