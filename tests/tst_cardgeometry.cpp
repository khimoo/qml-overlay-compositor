// SPDX-License-Identifier: GPL-3.0-or-later
#include "cardgeometry.h"

#include <QTest>

using namespace qoc;

class TestCardGeometry : public QObject
{
    Q_OBJECT

    static constexpr QSize kCard{400, 300};
    static constexpr int kTitle = 30;
    // Pressed 100 px into the title bar.
    static constexpr QPoint kGrab{100, 10};

    // 1920x1080 at the origin with a 2560x1440 output on the given side.
    static QList<QRect> pair(QPoint secondOrigin)
    {
        return {QRect(0, 0, 1920, 1080), QRect(secondOrigin, QSize(2560, 1440))};
    }

private slots:
    void cardFollowsPointerOntoTheOutputItEnters_data()
    {
        QTest::addColumn<QList<QRect>>("outputs");
        QTest::addColumn<QPoint>("global");
        QTest::addColumn<QPoint>("topLeft");

        QTest::newRow("right") << pair({1920, 0}) << QPoint(1920 + 500, 200) << QPoint(400, 190);
        QTest::newRow("left") << pair({-2560, 0}) << QPoint(-2560 + 500, 200) << QPoint(400, 190);
        QTest::newRow("below") << pair({0, 1080}) << QPoint(700, 1080 + 200) << QPoint(600, 190);
        QTest::newRow("above") << pair({-320, -1440}) << QPoint(700, -1440 + 200) << QPoint(920, 190);
    }

    void cardFollowsPointerOntoTheOutputItEnters()
    {
        QFETCH(QList<QRect>, outputs);
        QFETCH(QPoint, global);
        QFETCH(QPoint, topLeft);
        QCOMPARE(dragCard(outputs, 0, global, kGrab, kCard, kTitle), (CardDragStep{1, topLeft}));
    }

    void cardStaysOnItsOutputWhilePointerIsInside()
    {
        const auto outputs = pair({1920, 0});
        QCOMPARE(dragCard(outputs, 0, {1919, 500}, kGrab, kCard, kTitle), (CardDragStep{0, {1819, 490}}));
        QCOMPARE(dragCard(outputs, 1, {1920, 500}, kGrab, kCard, kTitle), (CardDragStep{1, {-100, 490}}));
    }

    void cardGoesBackWhenPointerReturns()
    {
        const auto outputs = pair({1920, 0});
        const CardDragStep there = dragCard(outputs, 0, {2000, 100}, kGrab, kCard, kTitle);
        QCOMPARE(there.output, 1);
        QCOMPARE(dragCard(outputs, there.output, {1000, 100}, kGrab, kCard, kTitle), (CardDragStep{0, {900, 90}}));
    }

    void pointerInAGapKeepsCardOnCurrentOutputClamped()
    {
        // The 1440 px tall output on the right leaves a gap below the 1080 px one at x < 1920.
        const auto outputs = pair({1920, 0});
        QCOMPARE(outputAt(outputs, {500, 1200}), -1);
        QCOMPARE(dragCard(outputs, 0, {500, 1200}, kGrab, kCard, kTitle), (CardDragStep{0, {400, 1080 - kTitle}}));
    }

    void outputsAreFoundByHalfOpenGeometry()
    {
        const auto outputs = pair({1920, 0});
        QCOMPARE(outputAt(outputs, {0, 0}), 0);
        QCOMPARE(outputAt(outputs, {1919, 1079}), 0);
        QCOMPARE(outputAt(outputs, {1920, 0}), 1);
        QCOMPARE(outputAt(outputs, {1920 + 2560, 0}), -1);
        QCOMPARE(outputAt(outputs, {-1, 0}), -1);
    }

    void clampKeepsPartOfTitleBarOnEveryEdge()
    {
        const QSize area{1920, 1080};
        QCOMPARE(clampToGrabbable({-1000, -50}, kCard, area, kTitle), QPoint(kGrabbableWidth - 400, 0));
        QCOMPARE(clampToGrabbable({5000, 5000}, kCard, area, kTitle), QPoint(1920 - kGrabbableWidth, 1080 - kTitle));
        QCOMPARE(clampToGrabbable({100, 200}, kCard, area, kTitle), QPoint(100, 200));
    }

    void fitInsideMovesCardFullyOnScreen()
    {
        const QSize area{1920, 1080};
        QCOMPARE(fitInside({3000, -40, 400, 300}, area), QRect(1520, 0, 400, 300));
        QCOMPARE(fitInside({-500, 900, 400, 300}, area), QRect(0, 780, 400, 300));
        QCOMPARE(fitInside({10, 20, 400, 300}, area), QRect(10, 20, 400, 300));
    }

    void fitInsideShrinksCardLargerThanOutput()
    {
        QCOMPARE(fitInside({2000, 100, 2560, 1440}, {1920, 1080}), QRect(0, 0, 1920, 1080));
    }

    void reclaimMovesCardOnDisconnectedOutputOntoTarget()
    {
        const OutputIdentity laptop{.port = "eDP-1"};
        const OutputIdentity gone{.manufacturer = "Dell", .model = "U2720Q", .serial = "A", .port = "DP-1"};
        const CardPlacement hidden{.output = gone, .x = 2400, .y = 1300, .w = 400, .h = 300, .z = 7};

        const auto moved = reclaimPlacement(hidden, {laptop}, laptop, {1920, 1080});
        QVERIFY(moved);
        QCOMPARE(*moved, (CardPlacement{.output = laptop, .x = 1520, .y = 780, .w = 400, .h = 300, .z = 7}));
    }

    void reclaimLeavesCardsOnConnectedOutputsAlone()
    {
        const OutputIdentity laptop{.port = "eDP-1"};
        const OutputIdentity dell{.manufacturer = "Dell", .model = "U2720Q", .serial = "A", .port = "DP-1"};
        OutputIdentity dellElsewhere = dell;
        dellElsewhere.port = "DP-3";

        // Off its output's edge, but the output is connected: not this command's business.
        const CardPlacement onDell{.output = dell, .x = 5000, .y = 0, .w = 400, .h = 300};
        QVERIFY(!reclaimPlacement(onDell, {laptop, dellElsewhere}, laptop, {1920, 1080}));
    }

    void reclaimLeavesCardsFollowingPrimaryAlone()
    {
        const OutputIdentity laptop{.port = "eDP-1"};
        const CardPlacement primary{.output = {}, .x = 10, .y = 10, .w = 400, .h = 300};
        QVERIFY(!reclaimPlacement(primary, {laptop}, laptop, {1920, 1080}));
    }
};

QTEST_GUILESS_MAIN(TestCardGeometry)
#include "tst_cardgeometry.moc"
