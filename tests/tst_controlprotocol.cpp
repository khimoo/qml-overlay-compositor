// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"

#include <QTest>

using namespace qoc;

class TestControlProtocol : public QObject
{
    Q_OBJECT

private slots:
    void everyCommandNameParsesBack()
    {
        for (const QString &name : controlCommandNames()) {
            const auto command = parseControlCommand(name);
            QVERIFY2(command, qPrintable(name));
            QCOMPARE(controlCommandName(*command), name);
        }
        QCOMPARE(controlCommandNames(), (QStringList{"toggle", "show", "hide", "status", "reset-layout", "reclaim",
                                                     "focus-next", "focus-prev"}));
    }

    void lineEndingsAndSpacesAreIgnored()
    {
        QCOMPARE(parseControlCommand(u"toggle\n"), ControlCommand::Toggle);
        QCOMPARE(parseControlCommand(u"  reset-layout\r\n"), ControlCommand::ResetLayout);
        QCOMPARE(parseControlCommand(u"reclaim\n"), ControlCommand::Reclaim);
        QCOMPARE(parseControlCommand(u"focus-next\n"), ControlCommand::FocusNext);
        QCOMPARE(parseControlCommand(u"focus-prev\r\n"), ControlCommand::FocusPrev);
    }

    void unknownOrPartialCommandsAreRejected()
    {
        QVERIFY(!parseControlCommand(u""));
        QVERIFY(!parseControlCommand(u"Toggle"));
        QVERIFY(!parseControlCommand(u"tog"));
        QVERIFY(!parseControlCommand(u"show hide"));
        QVERIFY(!parseControlCommand(u"reclaim all"));
    }

    void socketLivesUnderXdgRuntimeDir()
    {
        QProcessEnvironment env;
        env.insert("XDG_RUNTIME_DIR", "/run/user/1000");
        QCOMPARE(controlSocketPath(env), "/run/user/1000/qml-overlay-compositor/control.sock");
    }

    void onlyErrorRepliesAreErrors()
    {
        QVERIFY(isErrorReply(errorReply("unknown command")));
        QVERIFY(!isErrorReply(visibilityReply(true)));
        QVERIFY(!isErrorReply(visibilityReply(false)));
        QVERIFY(visibilityReply(true) != visibilityReply(false));
    }
};

QTEST_GUILESS_MAIN(TestControlProtocol)
#include "tst_controlprotocol.moc"
