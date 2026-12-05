// SPDX-License-Identifier: GPL-3.0-or-later
#include "focusswitcher.h"

#include <QTest>

using namespace qoc;

namespace {
constexpr CardKey A = 1, B = 2, C = 3;
const QList<CardKey> kLive{A, B, C};
} // namespace

class TestFocusSwitcher : public QObject
{
    Q_OBJECT

private slots:
    void unusedCardsFollowRegistrationOrder()
    {
        FocusSwitcher s;
        QCOMPARE(s.order(kLive), kLive);
        s.use(C);
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, A, B}));
        s.use(B);
        QCOMPARE(s.order(kLive), (QList<CardKey>{B, C, A}));
    }

    void startingOutsideTheListPicksMostOrLeastRecent()
    {
        FocusSwitcher s;
        s.use(B);
        QCOMPARE(s.step(kLive, 1, std::nullopt, 0), B);
        s.commit();
        QCOMPARE(s.step(kLive, -1, std::nullopt, 0), C);
        QCOMPARE(s.step({}, 1, std::nullopt, 0), std::nullopt);
    }

    void stepsWalkBackUntilCommitted()
    {
        FocusSwitcher s;
        s.use(A);
        s.use(B);
        s.use(C); // C, B, A
        QCOMPARE(s.step(kLive, 1, C, 0), B);
        QVERIFY(s.cycling());
        QCOMPARE(s.step(kLive, 1, B, 10), A);
        QCOMPARE(s.step(kLive, 1, A, 20), C);
        QCOMPARE(s.step(kLive, -1, C, 30), A);
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, B, A}));
        s.commit();
        QVERIFY(!s.cycling());
        QCOMPARE(s.order(kLive), (QList<CardKey>{A, C, B}));
    }

    void repeatedSingleCyclesToggleBetweenTwoMostRecent()
    {
        FocusSwitcher s;
        s.use(A);
        s.use(B);
        QCOMPARE(s.step(kLive, 1, B, 0), A);
        s.commit();
        QCOMPARE(s.step(kLive, 1, A, 0), B);
        s.commit();
        QCOMPARE(s.order(kLive), (QList<CardKey>{B, A, C}));
    }

    void idleCycleCommitsAfterTimeout()
    {
        FocusSwitcher s;
        s.use(A);
        QCOMPARE(s.commitDueMs(), std::nullopt);
        QCOMPARE(s.step(kLive, 1, A, 1000), B);
        QCOMPARE(s.commitDueMs(), 1000 + FocusSwitcher::kIdleCommitMs);
        QCOMPARE(s.step(kLive, 1, B, 2000), C);
        QCOMPARE(s.commitDueMs(), 2000 + FocusSwitcher::kIdleCommitMs);
        QVERIFY(!s.poll(2000 + FocusSwitcher::kIdleCommitMs - 1));
        QVERIFY(s.cycling());
        QVERIFY(s.poll(2000 + FocusSwitcher::kIdleCommitMs));
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, A, B}));
        QCOMPARE(s.commitDueMs(), std::nullopt);
    }

    void stepAfterIdleTimeoutStartsANewCycle()
    {
        FocusSwitcher s;
        s.use(A);
        QCOMPARE(s.step(kLive, 1, A, 0), B);
        // The timer has not fired yet, but the cycle is over: B is now the most recent card.
        QCOMPARE(s.step(kLive, 1, B, FocusSwitcher::kIdleCommitMs), A);
    }

    void directUseCommitsTheCycleFirst()
    {
        FocusSwitcher s;
        s.use(A);
        QCOMPARE(s.step(kLive, 1, A, 0), B);
        s.use(C);
        QVERIFY(!s.cycling());
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, B, A}));
    }

    void forgottenAndHiddenCardsAreSkipped()
    {
        FocusSwitcher s;
        s.use(A);
        s.use(B);
        s.use(C);
        QCOMPARE(s.step({A, C}, 1, C, 0), A);
        s.forget(A);
        QVERIFY(!s.cycling());
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, B, A}));
        s.commit();
        QCOMPARE(s.order(kLive), (QList<CardKey>{C, B, A}));
    }

    void cycleEndsOnSuperReleaseClickOrOtherKey()
    {
        QVERIFY(endsFocusCycle(QEvent::KeyRelease, Qt::Key_Meta, false));
        QVERIFY(endsFocusCycle(QEvent::KeyRelease, Qt::Key_Super_L, false));
        QVERIFY(endsFocusCycle(QEvent::KeyRelease, Qt::Key_Super_R, false));
        QVERIFY(endsFocusCycle(QEvent::MouseButtonPress, 0, false));
        QVERIFY(endsFocusCycle(QEvent::KeyPress, Qt::Key_A, false));
        QVERIFY(endsFocusCycle(QEvent::KeyPress, Qt::Key_Escape, false));

        QVERIFY(!endsFocusCycle(QEvent::KeyRelease, Qt::Key_Meta, true));
        QVERIFY(!endsFocusCycle(QEvent::KeyRelease, Qt::Key_Shift, false));
        QVERIFY(!endsFocusCycle(QEvent::KeyRelease, Qt::Key_A, false));
        QVERIFY(!endsFocusCycle(QEvent::KeyPress, Qt::Key_A, true));
        for (const int modifier : {Qt::Key_Shift, Qt::Key_Control, Qt::Key_Alt, Qt::Key_Meta, Qt::Key_Super_L})
            QVERIFY(!endsFocusCycle(QEvent::KeyPress, modifier, false));
        QVERIFY(!endsFocusCycle(QEvent::MouseMove, 0, false));
        QVERIFY(!endsFocusCycle(QEvent::MouseButtonRelease, 0, false));
    }
};

QTEST_GUILESS_MAIN(TestFocusSwitcher)
#include "tst_focusswitcher.moc"
