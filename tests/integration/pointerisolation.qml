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

    ManagedApp {
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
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
            if (finished === 2) {
                console.log("PASS");
                Qt.exit(0);
            } else {
                console.error("FAIL: only " + finished + " of 2 pointer isolation cases passed");
                Qt.exit(1);
            }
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
