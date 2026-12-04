// SPDX-License-Identifier: GPL-3.0-or-later
// Copy to ~/.config/qml-overlay-compositor/shell.qml and edit.
import QtQuick
import QmlOverlay

OverlayShell {
    persistLayout: true

    ManagedApp {
        cardId: "terminal"
        command: ["foot"]
        x: 80
        y: 80
        width: 820
        height: 520
    }

    DesktopCard {
        cardId: "memo"
        title: "メモ"
        color: "#f7ef9e"
        titleColor: "#4a4300"
        x: 940
        y: 80
        width: 320
        height: 260

        TextEdit {
            anchors.fill: parent
            anchors.margins: 12
            wrapMode: TextEdit.Wrap
            font.pixelSize: 16
            color: "#3b3500"
            selectByMouse: true
            text: "付箋メモ。\nクリックして編集できます。"
        }
    }
}
