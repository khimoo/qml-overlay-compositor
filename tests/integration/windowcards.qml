// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QmlOverlay

OverlayShell {
    id: shell
    readonly property string appId: "org.example.QocClient"
    // The first run saves real placements. The runner keeps the file for the next process.
    property bool restoring: false
    Component.onCompleted: restoring = Overlay.placement(appId) !== undefined
    property int step: 0

    ManagedApp {
        id: noWindow
        command: ["sleep", "20"]
        restartOnCrash: false
    }
    ManagedApp {
        id: launcher
        // The wrapper exits cleanly before the child displays its window.
        command: ["sh", "-c", "\"$QOC_TEST_CLIENT\" & exit 0"]
        environment: ({ QOC_TEST_SHOW_DELAY: "300" })
        restartOnCrash: false
    }
    ManagedApp {
        id: second
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        environment: ({ QOC_TEST_TITLE: "Another window" })
        restartOnCrash: false
        autoStart: false
    }

    function fail(message) {
        console.error("FAIL:", message);
        Qt.exit(1);
    }

    function ready(card) {
        return card && card.parent && card.xdgSurface.windowGeometry.width === card.body.width
            && card.xdgSurface.windowGeometry.height === card.body.height;
    }

    Timer {
        interval: 50
        repeat: true
        running: true
        onTriggered: {
            const card = shell.cards.find(c => c.cardId === shell.appId);
            if (shell.cards.length > (shell.step >= 2 ? 2 : 1))
                return shell.fail("extra card (launcher or duplicate)");
            if (shell.step === 0) {
                if (Overlay.visible)
                    return shell.fail("overlay shown before the first buffer");
                if (launcher.lastError !== "" || noWindow.lastError !== "")
                    return shell.fail(launcher.lastError || noWindow.lastError);
                if (!shell.cards.length)
                    return;
                if (!card || launcher.running || card.title !== "qoc-test-client")
                    return shell.fail("wrong key/title or window appeared before launcher exit");
                if (!shell.ready(card))
                    return;
                if (card.Window.window.visible)
                    return shell.fail("window not hidden before toggle");
                if (shell.restoring) {
                    if (card.placedScreen.name !== "BELOW-1" || card.x !== 180 || card.y !== 75
                            || card.width !== 520 || card.height !== 360 || card.z !== 23)
                        return shell.fail("primary window placement was not restored");
                } else {
                    card.applyPlacement({ output: "BELOW-1", x: 180, y: 75, w: 520, h: 360, z: 23 });
                    shell.placeCard(card);
                    card.save();
                }
                Overlay.toggle();
                card.width = 560; // Also test configure after the overlay becomes visible.
                shell.step = 1;
            } else if (shell.step === 1) {
                if (!shell.ready(card) || !card.Window.window.visible)
                    return;
                shell.step = 2;
                second.start();
            } else if (shell.step === 2) {
                if (second.lastError !== "")
                    return shell.fail(second.lastError);
                if (shell.cards.length !== 2)
                    return;
                const other = shell.cards.find(c => c.cardId === shell.appId + "#2");
                if (!other || !card || card.z !== 23 || other.title !== "Another window")
                    return shell.fail("duplicate app ID did not get a distinct slot");
                if (shell.restoring) {
                    if (other.placedScreen.name !== "LEFT-1" || other.x !== 5 || other.y !== 22
                            || other.width !== 280 || other.height !== 190 || other.z !== 4)
                        return shell.fail("second window placement was not restored");
                } else {
                    other.applyPlacement({ output: "LEFT-1", x: 5, y: 22, w: 280, h: 190, z: 4 });
                    shell.placeCard(other);
                    other.save();
                }
                card.closeRequested();
                shell.step = 3;
            } else if (shell.step === 3 && shell.cards.length === 1) {
                if (shell.cards[0].cardId !== shell.appId + "#2")
                    return shell.fail("closing the first window renumbered the second");
                shell.cards[0].closeRequested();
                shell.step = 4;
            } else if (shell.step === 4 && shell.cards.length === 0) {
                console.log("PASS " + (shell.restoring ? "restore" : "save"));
                Qt.exit(0);
            }
        }
    }
}
