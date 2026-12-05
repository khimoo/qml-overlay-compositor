// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtTest
import QmlOverlay

OverlayShell {
    id: shell
    persistLayout: false
    readonly property Item clientCard: cards.find(c => c.cardId === "org.example.QocClient") ?? null

    ManagedApp {
        id: client
        name: "client"
        label: "Test client"
        autoStart: false
        command: ["sh", "-c", "exec \"$QOC_TEST_CLIENT\""]
    }
    ManagedApp {
        id: sleeper
        name: "sleeper"
        command: ["sleep", "600"]
    }
    // Unnamed processes are not apps.
    ManagedApp {
        id: ctl
        autoStart: false
        restartOnCrash: false
    }

    TestCase {
        name: "apps"
        when: sleeper.running
        property bool finished: false

        // The reply's keys are sorted, as QJsonObject stores them.
        function apps(client, sleeper) {
            return JSON.stringify([
                { label: "Test client", name: "client", running: client },
                { label: "sleeper", name: "sleeper", running: sleeper },
            ]);
        }

        // Runs qml-overlay-ctl with `args` and checks its stdout and exit status.
        function ctlReplies(args, reply, status) {
            ctl.command = ["sh", "-c", 'out=$("$QOC_TEST_CTL" "$@" 2>/dev/null); s=$?; test "$out" = "$0" && exit $s',
                           reply].concat(args);
            ctl.start();
            tryCompare(ctl, "running", false);
            const expected = status === 0 ? "" : `sh exited (${status})`;
            compare(ctl.lastError, expected, args.join(" "));
        }

        function test_listAndToggle() {
            ctlReplies(["apps"], apps(false, true), 0);

            ctlReplies(["toggle-app", "client"], "starting", 0);
            tryVerify(() => shell.clientCard !== null);
            ctlReplies(["apps"], apps(true, true), 0);

            // Stopping closes the window and is not taken for a crash to restart from.
            ctlReplies(["toggle-app", "client"], "stopping", 0);
            tryCompare(shell, "clientCard", null);
            tryCompare(client, "running", false);
            wait(1500);
            verify(!client.running);
            ctlReplies(["apps"], apps(false, true), 0);

            ctlReplies(["toggle-app", "sleeper"], "stopping", 0);
            tryCompare(sleeper, "running", false);
            ctlReplies(["toggle-app", "sleeper"], "starting", 0);
            ctlReplies(["apps"], apps(false, true), 0);

            ctlReplies(["toggle-app", "missing"], "", 1);
            ctlReplies(["toggle-app"], "", 2);
            ctlReplies(["toggle-app", "client sleeper"], "", 2);
            verify(!client.running);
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
