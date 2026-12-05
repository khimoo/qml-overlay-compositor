// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlprotocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace qoc;

class TestControlProtocol : public QObject
{
    Q_OBJECT

private slots:
    void everyCommandLineParsesBack()
    {
        const QList<ControlRequest> requests{
            {ControlCommand::Toggle, {}},    {ControlCommand::Show, {}},       {ControlCommand::Hide, {}},
            {ControlCommand::Status, {}},    {ControlCommand::ResetLayout, {}}, {ControlCommand::Reclaim, {}},
            {ControlCommand::FocusNext, {}}, {ControlCommand::FocusPrev, {}},  {ControlCommand::Apps, {}},
            {ControlCommand::ToggleApp, QStringLiteral("draft")},
        };
        for (const ControlRequest &request : requests) {
            const QString line = controlRequestLine(request);
            QCOMPARE(parseControlRequest(line), request);
        }
        QCOMPARE(controlRequestLine({ControlCommand::ToggleApp, QStringLiteral("draft")}), "toggle-app draft");
        QCOMPARE(controlCommandUsages(), (QStringList{"toggle", "show", "hide", "status", "reset-layout", "reclaim",
                                                      "focus-next", "focus-prev", "apps", "toggle-app <name>"}));
    }

    void lineEndingsAndSpacesAreIgnored()
    {
        QCOMPARE(parseControlRequest(u"toggle\n"), (ControlRequest{ControlCommand::Toggle, {}}));
        QCOMPARE(parseControlRequest(u"  reset-layout\r\n"), (ControlRequest{ControlCommand::ResetLayout, {}}));
        QCOMPARE(parseControlRequest(u"focus-prev\r\n"), (ControlRequest{ControlCommand::FocusPrev, {}}));
        QCOMPARE(parseControlRequest(u"apps\n"), (ControlRequest{ControlCommand::Apps, {}}));
        QCOMPARE(parseControlRequest(u"toggle-app   draft \r\n"),
                 (ControlRequest{ControlCommand::ToggleApp, QStringLiteral("draft")}));
    }

    void unknownOrPartialCommandsAreRejected()
    {
        QVERIFY(!parseControlRequest(u""));
        QVERIFY(!parseControlRequest(u"Toggle"));
        QVERIFY(!parseControlRequest(u"tog"));
        QVERIFY(!parseControlRequest(u"show hide"));
        QVERIFY(!parseControlRequest(u"reclaim all"));
        QVERIFY(!parseControlRequest(u"apps draft"));
    }

    void toggleAppTakesExactlyOneName()
    {
        QVERIFY(!parseControlRequest(u"toggle-app"));
        QVERIFY(!parseControlRequest(u"toggle-app \n"));
        QVERIFY(!parseControlRequest(u"toggle-app draft hub"));
        QVERIFY(!parseControlRequest(u"toggle-app draft\thub"));
    }

    void socketLivesUnderXdgRuntimeDir()
    {
        QProcessEnvironment env;
        env.insert("XDG_RUNTIME_DIR", "/run/user/1000");
        QCOMPARE(controlSocketPath(env), "/run/user/1000/qml-overlay-compositor/control.sock");
    }

    void appsReplyIsOneLineOfJsonWithLabelsFallingBackToNames()
    {
        const QString reply = appsReply({{"draft", "下書き", true}, {"mail", {}, false}});
        QVERIFY(!reply.contains(u'\n'));
        QVERIFY(!isErrorReply(reply));
        const QJsonArray apps = QJsonDocument::fromJson(reply.toUtf8()).array();
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps.at(0).toObject(),
                 (QJsonObject{{"name", "draft"}, {"label", "下書き"}, {"running", true}}));
        QCOMPARE(apps.at(1).toObject(), (QJsonObject{{"name", "mail"}, {"label", "mail"}, {"running", false}}));
        QCOMPARE(appsReply({}), "[]");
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
