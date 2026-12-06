// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtTest
import QtWayland.Compositor
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property string appId: "org.example.QocClient"
    readonly property Item embedded: cards.find(c => c.cardId === appId) ?? null
    property WaylandSurface focusedSurface: null

    Connections {
        target: shell.defaultSeat
        function onKeyboardFocusChanged(surface) { shell.focusedSurface = surface }
    }

    DesktopCard {
        id: first
        output: "LEFT-1"
        x: 60; y: 60; width: 300; height: 200
        TextInput { id: input; anchors.fill: parent; focus: true }
    }
    DesktopCard { output: "MISSING-1"; width: 300; height: 200 }
    DesktopCard {
        id: second
        output: "BELOW-1"
        x: 60; y: 60; width: 300; height: 200
        TextInput { id: otherInput; anchors.fill: parent; focus: true }
    }
    ManagedApp {
        id: client
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }
    ManagedApp {
        id: ctl
        autoStart: false
        restartOnCrash: false
    }

    TestCase {
        name: "focus"
        when: first.parent !== null && second.parent !== null && shell.embedded !== null
        property bool finished: false

        function command(name, reply) {
            ctl.command = ["sh", "-c", 'test "$("$QOC_TEST_CTL" "$1")" = "$2"', "ctl", name, reply];
            ctl.start();
            tryCompare(ctl, "running", false);
            compare(ctl.lastError, "");
            compare(Overlay.visible, reply === "visible");
        }

        function verifyFocus(card, item) {
            const window = card.Window.window;
            tryCompare(window, "active", true);
            compare(window.activeFocusItem, item);
            verify(item.activeFocus);
            compare(card.z, shell.topZ);
            tryCompare(shell, "focusedSurface", card === shell.embedded ? card.xdgSurface.surface : null);
        }

        function test_defaultAndCycle() {
            const embedded = shell.embedded;
            embedded.output = "BELOW-1";
            shell.placeCard(embedded);
            const surfaceItem = embedded.body.children[0];
            compare(surfaceItem.shellSurface, embedded.xdgSurface);
            compare(Overlay.defaultFocusAppId, "");
            const initialZ = embedded.z;
            Overlay.defaultFocusAppId = "org.example.Missing";
            command("show", "visible");
            compare(embedded.z, initialZ);
            command("hide", "hidden");
            Overlay.defaultFocusAppId = shell.appId;
            command("show", "visible");
            verifyFocus(embedded, surfaceItem);

            // Cards never used follow the used ones in registration order.
            command("focus-next", "visible");
            verifyFocus(first, input);
            // Typing ends the cycle: first becomes the most recent card.
            keyClick(Qt.Key_A);
            compare(input.text, "a");
            command("focus-next", "visible");
            verifyFocus(embedded, surfaceItem);
            // Without a commit, further steps walk back instead of returning to first.
            command("focus-next", "visible");
            verifyFocus(second, otherInput);
            command("focus-prev", "visible");
            verifyFocus(embedded, surfaceItem);
            // The nested compositor maps keys through its keymap, which has Super_L but no Meta.
            keyRelease(Qt.Key_Super_L);
            command("focus-next", "visible");
            verifyFocus(first, input);

            // A click ends the cycle on first, then makes the clicked card the most recent.
            mouseClick(second);
            compare(shell.focusCursor, second);
            verifyFocus(second, otherInput);
            command("focus-next", "visible");
            verifyFocus(first, input);
            // Idle for longer than the commit timeout: first becomes the most recent card.
            wait(1800);
            command("focus-next", "visible");
            verifyFocus(second, otherInput);

            // Hiding ends the cycle; showing again starts from the most or least recent card.
            command("hide", "hidden");
            command("focus-next", "visible");
            verifyFocus(second, otherInput);
            command("hide", "hidden");
            command("focus-prev", "visible");
            verifyFocus(embedded, surfaceItem);
            keyRelease(Qt.Key_Super_L);
            client.stop();
            tryCompare(shell, "embedded", null);
            command("focus-next", "visible");
            verifyFocus(second, otherInput);
            finished = true;
        }

        // TestCase calls Qt.quit() after this, which replaces the exit code; ctest matches PASS.
        function cleanupTestCase() {
            if (finished)
                console.log("PASS");
            Qt.exit(finished ? 0 : 1);
        }
    }
}
