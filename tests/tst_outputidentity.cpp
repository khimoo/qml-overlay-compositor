// SPDX-License-Identifier: GPL-3.0-or-later
#include "outputidentity.h"

#include <QTest>

using namespace qoc;

class TestOutputIdentity : public QObject
{
    Q_OBJECT

    const OutputIdentity dellA{.manufacturer = "Dell", .model = "U2720Q", .serial = "A", .port = "DP-1"};
    const OutputIdentity dellB{.manufacturer = "Dell", .model = "U2720Q", .serial = "B", .port = "DP-2"};
    const OutputIdentity lg{.manufacturer = "LG", .model = "27GL", .serial = "", .port = "HDMI-A-1"};

private slots:
    void sameMonitorIsFoundOnAnotherPort()
    {
        OutputIdentity moved = dellA;
        moved.port = "DP-3";
        QCOMPARE(matchOutput(dellA, {lg, moved}), 1);
    }

    void differentMonitorOnTheOldPortIsNotUsed()
    {
        // dellA was on DP-1; now dellB sits there. The card must wait for dellA, not jump.
        OutputIdentity bOnOldPort = dellB;
        bOnOldPort.port = "DP-1";
        QCOMPARE(matchOutput(dellA, {bOnOldPort, lg}), -1);
    }

    void identicalMonitorsWithoutSerialAreToldApartByPort()
    {
        const OutputIdentity left{.manufacturer = "LG", .model = "27GL", .port = "DP-1"};
        const OutputIdentity right{.manufacturer = "LG", .model = "27GL", .port = "DP-2"};
        QCOMPARE(matchOutput(right, {left, right}), 1);
        QCOMPARE(matchOutput(left, {left, right}), 0);
    }

    void portIsUsedWhenNoEdidIsKnown()
    {
        const OutputIdentity bare{.port = "HDMI-A-1"};
        QCOMPARE(matchOutput(bare, {dellA, lg}), 1);
        QCOMPARE(matchOutput(lg, {dellA, bare}), 1);
    }

    void disconnectedOutputMatchesNothing()
    {
        QCOMPARE(matchOutput(dellB, {dellA, lg}), -1);
        QCOMPARE(matchOutput(OutputIdentity{.port = "DP-9"}, {dellA, lg}), -1);
    }

    void jsonAcceptsObjectOrPortString()
    {
        QCOMPARE(OutputIdentity::fromJson(dellA.toJson()), dellA);
        QCOMPARE(OutputIdentity::fromJson(QJsonValue("eDP-1")), OutputIdentity{.port = "eDP-1"});
    }
};

QTEST_GUILESS_MAIN(TestOutputIdentity)
#include "tst_outputidentity.moc"
