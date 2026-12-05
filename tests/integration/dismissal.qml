// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item embedded: cards.find(c => c.cardId === "org.example.QocClient") ?? null

    DesktopCard {
        id: card
        output: "LEFT-1"
        x: 100; y: 100; width: 300; height: 200
        TextInput { id: input; width: 100; height: 25 }
        TextEdit { id: edit; y: 35; width: 100; height: 50 }
        Item {
            id: nonText
            width: 10; height: 10
            Keys.onEscapePressed: ++suite.cardEscapeHits
        }
        Shortcut { sequence: "Meta+Escape"; onActivated: ++suite.metaShortcutHits }
        Shortcut { sequence: suite.emergencyChord; onActivated: ++suite.emergencyShortcutHits }
    }

    ManagedApp {
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
        restartOnCrash: false
    }

    TestCase {
        id: suite
        name: "dismissal"
        when: card.parent !== null && shell.embedded !== null && shell.embedded.parent !== null
              && shell.canvasFor(Overlay.resolveScreen("BELOW-1")) !== null

        property int finished: 0
        readonly property string emergencyChord: "Ctrl+Shift+F12"
        property int metaShortcutHits: 0
        property int emergencyShortcutHits: 0
        property int cardEscapeHits: 0
        property Item primary: card.parent
        property Item secondary: shell.canvasFor(Overlay.resolveScreen("BELOW-1"))

        function initTestCase() {
            compare(Overlay.emergencyShortcut, "");
            shell.embedded.x = 450;
            shell.embedded.y = 100;
            shell.embedded.width = 300;
            shell.embedded.height = 200;
        }

        function init() {
            showOverlay();
        }

        function cleanup() {
            Overlay.emergencyShortcut = "";
        }

        function showOverlay() {
            Overlay.visible = true;
            tryCompare(primary.Window.window, "visible", true);
            tryCompare(secondary.Window.window, "visible", true);
        }

        function cleanupTestCase() {
            if (finished === 9) {
                console.log("PASS");
                Qt.exit(0);
            } else {
                Qt.exit(1);
            }
        }

        function focusItem(item) {
            item.Window.window.requestActivate();
            item.forceActiveFocus();
            tryCompare(item.Window.window, "activeFocusItem", item);
            tryCompare(item, "activeFocus", true);
        }

        function verifyHidden() {
            compare(Overlay.visible, false);
            compare(primary.Window.window.visible, false);
            compare(secondary.Window.window.visible, false);
        }

        function test_backgroundOnBothOutputs() {
            mousePress(primary, 50, 50);
            compare(Overlay.visible, true);
            mouseRelease(primary, 50, 50);
            verifyHidden();
            showOverlay();
            mouseClick(secondary, 50, 50);
            verifyHidden();
            ++finished;
        }

        function test_cardAndMixedEndpointsAndDrag() {
            mouseClick(primary, 250, 250); // Empty content within the card is not backdrop.
            mouseClick(primary, 97, 200); // Resize handle extends outside the card.
            mouseClick(primary, 50, 50, Qt.RightButton);
            mousePress(primary, 99, 90);
            mouseRelease(primary, 101, 101);
            mousePress(primary, 101, 101);
            mouseRelease(primary, 99, 90);
            mousePress(primary, 50, 50);
            mouseMove(primary, 150, 50);
            mouseMove(primary, 50, 50);
            mouseRelease(primary, 50, 50);
            compare(Overlay.visible, true);
            ++finished;
        }

        function test_cardMoveAndResize() {
            mousePress(primary, 150, 110);
            mouseMove(primary, 180, 130);
            mouseMove(primary, 220, 170);
            verify(card.interacting);
            mouseRelease(primary, 220, 170);
            compare(card.interacting, false);
            compare(Overlay.visible, true);

            const width = card.width;
            const right = card.x + width;
            const center = card.y + card.height / 2;
            mousePress(primary, right, center);
            mouseMove(primary, right + 30, center);
            mouseMove(primary, right + 60, center);
            verify(card.resizeActive);
            mouseRelease(primary, right + 60, center);
            verify(card.width > width);
            compare(card.interacting, false);
            compare(Overlay.visible, true);
            // Restore the frame used by the other test cases.
            card.x = 100;
            card.y = 100;
            card.width = width;
            ++finished;
        }

        function test_emergencyDuringCardInteraction_data() {
            return [
                { tag: "drag", x: 150, y: 110, resize: false },
                { tag: "resize", x: 400, y: 200, resize: true },
            ];
        }

        function test_emergencyDuringCardInteraction(data) {
            const width = card.width;
            Overlay.emergencyShortcut = emergencyChord;
            focusItem(nonText);
            mousePress(primary, data.x, data.y);
            mouseMove(primary, data.x + 30, data.y + 20);
            verify(card.interacting);
            compare(card.resizeActive, data.resize);
            keyClick(Qt.Key_F12, Qt.ControlModifier | Qt.ShiftModifier);
            verifyHidden();
            compare(card.interacting, false);
            showOverlay();
            mouseRelease(primary, data.x + 30, data.y + 20);
            compare(Overlay.visible, true);
            card.x = 100;
            card.y = 100;
            card.width = width;
            ++finished;
        }

        function test_embeddedSurfaceKeepsPlainEscape() {
            Overlay.emergencyShortcut = emergencyChord;
            mouseClick(primary, 490, 165);
            const window = primary.Window.window;
            verify(window.activeFocusItem !== null);
            tryCompare(window.activeFocusItem, "shellSurface", shell.embedded.xdgSurface);
            keyClick(Qt.Key_Escape);
            compare(Overlay.visible, true);
            const hits = emergencyShortcutHits;
            keyClick(Qt.Key_F12, Qt.ControlModifier | Qt.ShiftModifier);
            verifyHidden();
            compare(emergencyShortcutHits, hits);
            ++finished;
        }

        function test_cardFocusKeepsPlainEscape() {
            Overlay.emergencyShortcut = emergencyChord;
            const hits = emergencyShortcutHits;
            for (const editor of [input, edit]) {
                focusItem(editor);
                keyClick(Qt.Key_Escape);
                compare(Overlay.visible, true);
                keyClick(Qt.Key_F12, Qt.ControlModifier | Qt.ShiftModifier);
                verifyHidden();
                compare(emergencyShortcutHits, hits);
                showOverlay();
            }
            focusItem(nonText);
            keyClick(Qt.Key_Escape);
            compare(Overlay.visible, true);
            compare(cardEscapeHits, 1);
            ++finished;
        }

        function test_plainEscapeOutsideCardsOnBothOutputs() {
            for (const canvas of [primary, secondary]) {
                focusItem(canvas);
                keyClick(Qt.Key_Escape, Qt.ControlModifier);
                compare(Overlay.visible, true);
                keyClick(Qt.Key_Escape);
                verifyHidden();
                showOverlay();
            }
            ++finished;
        }

        function test_unconfiguredShortcutsAreNotReserved() {
            const metaHits = metaShortcutHits;
            focusItem(primary);
            keyClick(Qt.Key_Escape, Qt.MetaModifier);
            compare(Overlay.visible, true);
            compare(metaShortcutHits, metaHits + 1);

            for (const setting of ["", "NotAKey", emergencyChord + ", Ctrl+X"]) {
                Overlay.emergencyShortcut = emergencyChord;
                Overlay.emergencyShortcut = setting;
                const hits = emergencyShortcutHits;
                focusItem(nonText);
                keyClick(Qt.Key_F12, Qt.ControlModifier | Qt.ShiftModifier);
                compare(Overlay.visible, true);
                compare(emergencyShortcutHits, hits + 1);
            }
            ++finished;
        }
    }
}
