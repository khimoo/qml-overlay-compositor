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
            anchors.fill: parent
            DragHandler { target: null }
        }
    }

    ManagedApp {
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    ManagedApp {
        id: transientClient
        autoStart: false
        command: ["sh", "-c", "QOC_TEST_TITLE='Dialog parent' QOC_TEST_TRANSIENTS=1 exec \"$QOC_TEST_CLIENT\""]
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
            if (finished === 9) {
                console.log("PASS");
                Qt.exit(0);
            } else {
                console.error("FAIL: only " + finished + " of 9 pointer isolation cases passed");
                Qt.exit(1);
            }
        }

        function test_clickOverlap_data() {
            return [
                { tag: "plain body", draggable: false },
                { tag: "body with a drag handler", draggable: true },
            ];
        }

        function test_clickOverlap(data) {
            if (data.draggable)
                verify(createTemporaryObject(draggableWidget, front.body));
            const embedded = shell.embedded;
            embedded.output = front.output;
            shell.placeCard(embedded);
            embedded.x = front.x;
            embedded.y = front.y;
            front.raise();
            const rearZ = embedded.z;
            const y = front.y + front.titleBarHeight + 40;
            mouseClick(front.parent, front.x + 60, y);
            compare(shell.focusCursor, front);
            compare(embedded.z, rearZ);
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
            mousePress(canvas, data.x, data.y);
            mouseMove(canvas, data.x + 30, data.y);
            verify(front.interacting);
            compare(front.resizeActive, data.resize);
            compare(mouseFocus, null);

            // Move across the underlying surface while the grab is active. Qt Quick can
            // also synthesize hover during a frame even though a DragHandler has the grab.
            const entries = focusEntries;
            mouseMove(canvas, 500, data.y);
            mouseMove(canvas, 530, data.y);
            verify(waitForRendering(canvas));
            compare(mouseFocus, null);
            compare(focusEntries, entries);

            mouseRelease(canvas, 530, data.y);
            compare(front.interacting, false);
            // Hover an exposed part of the same client after the drop.
            mouseMove(canvas, 470, 330);
            tryVerify(() => mouseFocus && mouseFocus.surface === embedded.xdgSurface.surface);
            ++finished;
        }
    }
}
