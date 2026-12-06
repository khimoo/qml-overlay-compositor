// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item embedded: cards.find(card => card.title === "Test dialog") ?? null

    DesktopCard {
        id: rear
        x: 100; y: 100; width: 320; height: 240
    }

    ManagedApp {
        id: client
        command: ["sh", "-c", "QOC_TEST_TRANSIENTS=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        name: "closeCard"
        when: Overlay.visible && rear.parent !== null && shell.embedded !== null
        property bool finished: false

        function test_closeSecondaryWindow() {
            const card = shell.embedded;
            const owner = shell.cards.find(c => c.title === "qoc-test-client");
            card.x = rear.x;
            card.y = rear.y;
            card.width = rear.width;
            card.height = rear.height;
            const rearZ = rear.z;
            const rearStackOrder = rear.stackOrder;
            const x = card.width - 19;
            const y = card.titleBarHeight / 2;
            verify(card.z > rearZ);

            mousePress(card, x, y);
            mouseMove(card, x - 40, y);
            const startedDrag = card.interacting;
            mouseRelease(card, x - 40, y);

            mouseClick(card, x, y);
            tryVerify(() => {
                shell.processWaylandEvents();
                return shell.embedded === null;
            });
            compare(rear.z, rearZ);
            compare(rear.stackOrder, rearStackOrder);
            verify(!startedDrag);
            verify(shell.focusCursor !== rear);
            verify(shell.cards.includes(owner));
            verify(client.running);
            finished = true;
        }

        function cleanupTestCase() {
            if (finished)
                console.log("PASS");
            else
                console.error("FAIL: clicking the title bar close button did not close only the secondary window");
            Qt.exit(finished ? 0 : 1);
        }
    }
}
