// SPDX-License-Identifier: GPL-3.0-or-later
#include "processtree.h"

#include <QCoreApplication>
#include <QHash>
#include <QProcess>
#include <QTest>

using namespace qoc;

class TestProcessTree : public QObject
{
    Q_OBJECT

private slots:
    void walksUpToTheLaunchedProcess()
    {
        const QHash<qint64, qint64> parents{{40, 30}, {30, 20}, {20, 1}, {50, 1}};
        const auto parentOf = [&](qint64 pid) { return parents.value(pid); };
        QVERIFY(isSameOrDescendant(40, 20, parentOf));
        QVERIFY(isSameOrDescendant(20, 20, parentOf));
        QVERIFY(!isSameOrDescendant(50, 20, parentOf));
        QVERIFY(!isSameOrDescendant(20, 40, parentOf));
        QVERIFY(!isSameOrDescendant(40, 0, parentOf));
    }

    void readsRealParentFromProc()
    {
        QProcess child;
        child.start("sleep", {"5"});
        QVERIFY(child.waitForStarted());
        QCOMPARE(procParentPid(child.processId()), QCoreApplication::applicationPid());
        QVERIFY(isSameOrDescendant(child.processId(), QCoreApplication::applicationPid()));
        child.kill();
        child.waitForFinished();
    }
};

QTEST_GUILESS_MAIN(TestProcessTree)
#include "tst_processtree.moc"
