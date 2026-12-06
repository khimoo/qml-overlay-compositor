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

    DesktopCard {
        id: hub
        output: "LEFT-1"
        TextInput { id: clipboardSource }
    }

    ManagedApp {
        id: client
        autoStart: false
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        name: "ime"
        when: Overlay.visible && hub.parent !== null
        property int passed: 0

        function startClient(environment) {
            shell.focusCard(hub);
            tryVerify(() => hub.Window.window.active);
            client.environment = environment;
            client.start();
            tryVerify(() => shell.embedded !== null);
            const card = shell.embedded;
            card.output = "BELOW-1";
            shell.placeCard(card);
            verify(!card.Window.window.active);
            return card;
        }

        function cleanup() {
            client.stop();
            tryCompare(shell, "embedded", null);
        }

        function test_focusForKeyboardOffersSelection() {
            const card = startClient({ QOC_TEST_PASTE: "initial keyboard focus" });
            clipboardSource.text = "initial keyboard focus";
            clipboardSource.selectAll();
            clipboardSource.copy();
            card.focusForKeyboard();
            verify(!card.Window.window.active);
            if (shell.focusedSurface !== card.xdgSurface.surface)
                console.error("FAIL: focusForKeyboard did not set the seat focus");
            compare(shell.focusedSurface, card.xdgSurface.surface);
            tryVerify(() => {
                shell.processWaylandEvents();
                return !client.running;
            });
            compare(client.lastError, "");
            ++passed;
        }

        function test_enabledBeforeWindowFocus() {
            const card = startClient({ QOC_TEST_IME: "1" });
            const surfaceItem = card.body.children[0];
            card.focusForKeyboard();
            tryVerify(() => {
                shell.processWaylandEvents();
                return card.title === "IME enabled";
            });
            verify(!surfaceItem.activeFocus);
            verify(!Qt.inputMethod.visible);
            Overlay.focusOverlayWindow(card.Window.window);
            tryVerify(() => surfaceItem.activeFocus);
            if (!Qt.inputMethod.visible)
                console.error("FAIL: activating an enabled IME surface did not show the input panel");
            tryCompare(Qt.inputMethod, "visible", true);
            ++passed;
        }

        function test_enabledAfterWindowFocus() {
            const card = startClient({ QOC_TEST_IME: "1" });
            const surfaceItem = card.body.children[0];
            // Focus the card and activate its overlay window before the client replies to enter
            // with text-input-v3 enable + commit (the normal async Wayland sequence).
            shell.focusCard(card);
            tryVerify(() => surfaceItem.activeFocus && card.Window.window.active);
            tryVerify(() => {
                shell.processWaylandEvents();
                return card.title === "IME enabled";
            });
            tryCompare(Qt.inputMethod, "visible", true);
            ++passed;
        }

        function cleanupTestCase() {
            if (passed === 3)
                console.log("PASS");
            Qt.exit(passed === 3 ? 0 : 1);
        }
    }
}
