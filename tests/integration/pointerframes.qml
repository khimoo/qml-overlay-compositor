// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item embedded: cards.find(card => card.appId === "org.example.QocClient") ?? null

    ManagedApp {
        id: client
        command: ["sh", "-c", "QOC_TEST_TITLE='Wheel probe' QOC_TEST_POINTER=1 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        name: "pointerFrames"
        when: Overlay.visible
        property bool finished: false

        function test_wheelFrame() {
            tryVerify(() => shell.embedded || client.lastError !== "");
            compare(client.lastError, "");
            const body = shell.embedded.body;
            tryVerify(() => body.Window.window && body.Window.window.visible);
            mouseMove(body, 100, 100);
            mouseWheel(body, 100, 100, 0, 120);
            tryVerify(() => {
                shell.processWaylandEvents();
                return shell.embedded.title === "Wheel frame received";
            });
            compare(client.lastError, "");
            finished = true;
        }

        function cleanupTestCase() {
            if (finished)
                console.log("PASS");
            Qt.exit(finished ? 0 : 1);
        }
    }
}
