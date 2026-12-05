// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import QtWayland.Compositor
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    property int toplevels: 0

    Connections {
        target: shell.xdgShell
        function onToplevelCreated() { ++shell.toplevels }
    }

    // Reads and writes the outer clipboard.
    TextInput { id: outer }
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

    TestCase {
        name: "clipboard"
        property bool finished: false

        function outerText() {
            outer.text = "";
            outer.paste();
            return outer.text;
        }

        function verifyInnerPaste(expected) {
            paster.command = ["sh", "-c", 'test "$("$QOC_TEST_WL_PASTE" --no-newline)" = "$1"', "sh", expected];
            paster.start();
            tryCompare(paster, "running", false);
            compare(paster.lastError, "");
        }

        function test_toolsWithoutWindows() {
            copier.command = ["sh", "-c", 'printf %s "$1" | exec "$QOC_TEST_WL_COPY" --foreground', "sh", "from inner"];
            copier.start();
            tryVerify(() => outerText() === "from inner");
            verifyInnerPaste("from inner");
            verify(copier.running);

            // Replacing the selection cancels the inner source, which ends wl-copy.
            outer.text = "from outer";
            outer.selectAll();
            outer.copy();
            tryCompare(copier, "running", false);
            compare(copier.lastError, "");
            verifyInnerPaste("from outer");
            compare(outerText(), "from outer");

            compare(shell.toplevels, 0);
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
