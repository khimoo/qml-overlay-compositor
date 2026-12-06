// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import QtWayland.Compositor
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    property int toplevels: 0

    function card(title) {
        return cards.find(c => c.title === title) ?? null;
    }

    Connections {
        target: shell.xdgShell
        function onToplevelCreated() { ++shell.toplevels }
    }

    // Reads and writes the outer clipboard.
    TextInput { id: outer }
    // Takes the keyboard focus away from the clients.
    DesktopCard {
        id: widget
        title: "widget"
        TextInput { anchors.fill: parent; focus: true }
    }
    ManagedApp {
        id: copier
        autoStart: false
        restartOnCrash: false
    }
    ManagedApp {
        id: paster
        autoStart: false
        restartOnCrash: false
    }
    ManagedApp {
        id: clientPaster
        autoStart: false
        restartOnCrash: false
    }
    ManagedApp {
        id: clientCopier
        autoStart: false
        restartOnCrash: false
    }

    TestCase {
        name: "clipboard"
        when: shell.created && widget.placedScreen !== null
        property int passed: 0

        function outerText() {
            outer.text = "";
            outer.paste();
            return outer.text;
        }

        function copyOuter(text) {
            outer.text = text;
            outer.selectAll();
            outer.copy();
        }

        function verifyInnerPaste(expected) {
            paster.command = ["sh", "-c", 'test "$("$QOC_TEST_WL_PASTE" --no-newline)" = "$1"', "sh", expected];
            paster.start();
            tryCompare(paster, "running", false);
            compare(paster.lastError, "");
        }

        // A Qt client whose window is titled `title` and that exits once it is offered `expected`.
        function startClientPaster(title, expected) {
            clientPaster.environment = { QOC_TEST_TITLE: title, QOC_TEST_PASTE: expected };
            clientPaster.command = ["sh", "-c", 'exec "$QOC_TEST_CLIENT"'];
            clientPaster.start();
            tryVerify(() => shell.card(title) !== null);
            shell.focusCard(widget);
        }

        function verifyClientPasted(title) {
            shell.focusCard(shell.card(title));
            // QTest's waits never let the event loop block, which is when the compositor
            // flushes events to clients that are not sending requests.
            tryVerify(() => {
                shell.processWaylandEvents();
                return !clientPaster.running;
            });
            compare(clientPaster.lastError, "");
        }

        function cleanup() {
            clientPaster.stop();
            clientCopier.stop();
            tryCompare(clientPaster, "running", false);
            tryCompare(clientCopier, "running", false);
        }

        function test_toolsWithoutWindows() {
            const toplevelsBefore = shell.toplevels;
            copier.command = ["sh", "-c", 'printf %s "$1" | exec "$QOC_TEST_WL_COPY" --foreground', "sh", "from inner"];
            copier.start();
            tryVerify(() => outerText() === "from inner");
            verifyInnerPaste("from inner");
            verify(copier.running);

            // Replacing the selection cancels the inner source, which ends wl-copy.
            copyOuter("from outer");
            tryCompare(copier, "running", false);
            compare(copier.lastError, "");
            verifyInnerPaste("from outer");
            compare(outerText(), "from outer");

            compare(shell.toplevels, toplevelsBefore);
            ++passed;
        }

        function test_outerCopyReachesClientFocusedLater() {
            startClientPaster("outer paster", "copied outside");
            copyOuter("copied outside");
            verifyClientPasted("outer paster");
            ++passed;
        }

        function test_clientCopyReachesOtherClient() {
            startClientPaster("client paster", "copied inside");
            clientCopier.environment = { QOC_TEST_TITLE: "client copier", QOC_TEST_COPY: "copied inside" };
            clientCopier.command = ["sh", "-c", 'exec "$QOC_TEST_CLIENT"'];
            clientCopier.start();
            tryVerify(() => outerText() === "copied inside");
            // A Wayland outer clipboard reports our own write twice: once when it is set and
            // again when the host compositor announces the new selection.
            copyOuter("copied inside");
            verifyClientPasted("client paster");
            ++passed;
        }

        // TestCase calls Qt.quit() after this, which replaces the exit code; ctest matches PASS.
        function cleanupTestCase() {
            const finished = passed === 3;
            if (finished)
                console.log("PASS");
            Qt.exit(finished ? 0 : 1);
        }
    }
}
