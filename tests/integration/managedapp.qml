// SPDX-License-Identifier: GPL-3.0-or-later
// A real client must commit a buffer before the overlay is ever shown, then survive showing
// the overlay and resizing its card.
import QtQuick
import QtQuick.Window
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
            const window = app.Window.window;
            if (shell.step === 0) {
                if (Overlay.visible || (window && window.visible)) {
                    shell.fail("overlay was shown before the client committed a buffer");
                    return;
                }
                if (app.process.lastError !== "") {
                    shell.fail(app.process.lastError);
                    return;
                }
                if (!geometry || !app.xdgSurface.surface.hasContent
                        || geometry.width !== app.body.width || geometry.height !== app.body.height)
                    return;
                if (app.toplevel.title !== "qoc-test-client" || !window) {
                    shell.fail("client not placed on an output or unexpected title " + app.toplevel.title);
                    return;
                }
                shell.step = 1;
                Overlay.visible = true;
                app.width = 520;
            } else if (window && window.visible && geometry && app.xdgSurface.surface.hasContent
                       && geometry.width === 520 && geometry.height === app.body.height) {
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
