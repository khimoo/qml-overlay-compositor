// SPDX-License-Identifier: GPL-3.0-or-later
// Prints PASS once a card dragged by its title bar has moved from LEFT-1 (800x600 at 0,0) onto
// BELOW-1 (1000x700 at 100,600) and back, and a card on a missing output has been reclaimed.
// All drag events go to the window that saw the press, as under a Wayland implicit grab.
import QtQuick
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false

    DesktopCard { id: card; title: "card"; output: "LEFT-1"; x: 100; y: 100; width: 300; height: 200 }
    DesktopCard { id: lost; title: "lost"; output: "GONE-1"; x: 2400; y: 1300; width: 300; height: 200 }

    TestCase {
        name: "crossoutput"
        when: card.parent !== null

        // A failed check ends its function silently, so PASS needs every function to finish.
        property int finished: 0
        function cleanupTestCase() {
            if (finished === 2)
                console.log("PASS");
        }

        function test_dragAcrossOutputs() {
            const pressed = card.parent;
            compare(card.placedScreen.name, "LEFT-1");
            mousePress(pressed, 150, 110);
            for (let i = 1; i <= 20; ++i)
                mouseMove(pressed, 150 + i * 10, 110 + i * 40);
            compare(card.placedScreen.name, "BELOW-1");
            verify(card.parent !== pressed);
            // Pointer at (350, 910) on the desktop, (250, 310) on BELOW-1, less the (50, 10) grab.
            compare(card.x, 200);
            compare(card.y, 300);

            mouseMove(pressed, 300, 300);
            compare(card.placedScreen.name, "LEFT-1");
            verify(card.parent === pressed);
            compare(card.x, 250);
            compare(card.y, 290);
            mouseRelease(pressed, 300, 300);
            ++finished;
        }

        function test_reclaimMovesCardOnMissingOutputToPrimary() {
            compare(lost.parent, null);
            Overlay.reclaimRequested();
            verify(lost.placedScreen !== null);
            verify(lost.parent !== null);
            verify(lost.x >= 0 && lost.y >= 0);
            verify(lost.x + lost.width <= lost.placedScreen.geometry.width && lost.y + lost.height <= lost.placedScreen.geometry.height);
            ++finished;
        }
    }
}
