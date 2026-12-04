// SPDX-License-Identifier: GPL-3.0-or-later
// Exits 0 once a ManagedApp has launched its command, claimed the window it opened, and the
// window has followed the card's size through an initial configure and a later resize.
import QtQuick
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false

    ManagedApp {
        id: app
        cardId: "client"
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
        x: 10
        y: 10
        width: 400
        height: 300
    }

    property int step: 0

    function fail(message) {
        console.error("FAIL:", message);
        Qt.exit(1);
    }

    Timer {
        interval: 50
        repeat: true
        running: true
        onTriggered: {
            const geometry = app.xdgSurface ? app.xdgSurface.windowGeometry : null;
            if (shell.step === 0 && geometry && geometry.width === app.body.width && geometry.height === app.body.height) {
                if (app.toplevel.title !== "qoc-test-client")
                    shell.fail("unexpected title " + app.toplevel.title);
                if (app.parent === null)
                    shell.fail("card was not placed on an output");
                shell.step = 1;
                app.width = 520;
            } else if (shell.step === 1 && geometry.width === 520 && geometry.height === app.body.height) {
                console.log("PASS");
                Qt.exit(0);
            }
        }
    }

    Timer {
        interval: 15000
        running: true
        onTriggered: shell.fail("timed out at step " + shell.step + ", surface " + app.xdgSurface
                                + (app.xdgSurface ? " " + app.xdgSurface.windowGeometry : "") + ", " + app.process.lastError)
    }
}
