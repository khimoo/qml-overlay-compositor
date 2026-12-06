// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtTest
import QtWayland.Compositor
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item embedded: cards.find(card => card.appId === "org.example.QocClient") ?? null
    property WaylandSurface focusedSurface: null

    Connections {
        target: shell.defaultSeat
        function onKeyboardFocusChanged(surface) { shell.focusedSurface = surface }
    }

    DesktopCard { id: front }

    ManagedApp {
        id: client
        command: ["sh", "-c", "QOC_TEST_ACTIVATION=545 exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        name: "activation"
        when: shell.embedded !== null && front.parent !== null
        property bool finished: false

        function test_activateWhileHidden() {
            const card = shell.embedded;
            verify(!Overlay.visible);
            front.raise();
            verify(front.z > card.z);
            card.width = 545;
            tryVerify(() => {
                shell.processWaylandEvents();
                return Overlay.visible || client.lastError !== "";
            });
            compare(client.lastError, "");
            verify(Overlay.visible);
            verify(card.z > front.z);
            compare(shell.focusCursor, card);
            compare(shell.focusedSurface, card.xdgSurface.surface);
            tryVerify(() => card.Window.window.active && card.body.children[0].activeFocus);
            finished = true;
        }

        function cleanupTestCase() {
            if (finished)
                console.log("PASS");
            Qt.exit(finished ? 0 : 1);
        }
    }
}
