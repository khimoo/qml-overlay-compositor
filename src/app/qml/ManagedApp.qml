// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QmlOverlay

// Optional autostart; windows are handled by XdgShell independently of this process.
ManagedProcess {
    property bool autoStart: true
    Component.onCompleted: if (autoStart) start()
}
