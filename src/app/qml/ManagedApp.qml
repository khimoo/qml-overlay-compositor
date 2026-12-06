// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QmlOverlay

// Optional autostart; windows are handled by XdgShell independently of this process.
// Set `name` (QML reserves `id`) to list the app in `qml-overlay-ctl apps` and toggle it with `toggle-app`.
ManagedProcess {
    property bool autoStart: true
    Component.onCompleted: if (autoStart && !Overlay.isAppDisabled(name)) start()
}
