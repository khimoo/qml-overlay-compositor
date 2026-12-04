// SPDX-License-Identifier: GPL-3.0-or-later
#include "resizethrottle.h"

#include <QTest>

using namespace qoc;

class TestResizeThrottle : public QObject
{
    Q_OBJECT

private slots:
    void firstSizeIsSentImmediately()
    {
        ResizeThrottle t(50);
        QCOMPARE(t.request({100, 100}, 0), QSize(100, 100));
    }

    void sizesWithinIntervalAreHeldAndNewestWins()
    {
        ResizeThrottle t(50);
        t.request({100, 100}, 0);
        QCOMPARE(t.request({110, 100}, 10), std::nullopt);
        QCOMPARE(t.request({120, 100}, 20), std::nullopt);
        QCOMPARE(t.nextDueMs(), 50);
        QCOMPARE(t.poll(49), std::nullopt);
        QCOMPARE(t.poll(50), QSize(120, 100));
        QCOMPARE(t.poll(200), std::nullopt);
    }

    void atMostOneSizePerIntervalDuringALongDrag()
    {
        ResizeThrottle t(50);
        int sent = 0;
        for (qint64 now = 0; now < 1000; now += 5) {
            sent += t.request({int(100 + now), 100}, now).has_value();
            sent += t.poll(now).has_value();
        }
        QCOMPARE(sent, 1000 / 50);
    }

    void finishReturnsNewestSizeEvenIfAlreadySent()
    {
        ResizeThrottle t(50);
        t.request({100, 100}, 0);
        t.request({130, 100}, 10);
        QCOMPARE(t.finish(), QSize(130, 100));

        ResizeThrottle u(50);
        u.request({100, 100}, 0);
        QCOMPARE(u.finish(), QSize(100, 100));
        QCOMPARE(u.finish(), std::nullopt);
    }

    void nextInteractionStartsFresh()
    {
        ResizeThrottle t(50);
        t.request({100, 100}, 0);
        t.finish();
        QCOMPARE(t.request({100, 100}, 1), QSize(100, 100));
    }

    void repeatedSameSizeIsNotResent()
    {
        ResizeThrottle t(50);
        t.request({100, 100}, 0);
        QCOMPARE(t.request({100, 100}, 100), std::nullopt);
        QCOMPARE(t.nextDueMs(), std::nullopt);
    }
};

QTEST_GUILESS_MAIN(TestResizeThrottle)
#include "tst_resizethrottle.moc"
