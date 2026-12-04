// SPDX-License-Identifier: GPL-3.0-or-later
#include "dismissalpolicy.h"

#include <QTest>

using namespace qoc;

class TestDismissalPolicy : public QObject
{
    Q_OBJECT

private slots:
    void onlyPlainEscapeDismissesByDefault()
    {
        for (const bool focusInCard : {false, true}) {
            QCOMPARE(shouldDismissForKey(Qt::Key_Escape, false, focusInCard), !focusInCard);
            QVERIFY(!shouldDismissForKey(Qt::Key_Escape, true, focusInCard));
            QVERIFY(!shouldDismissForKey(Qt::MetaModifier | Qt::Key_Escape, false, focusInCard));
            QVERIFY(!shouldDismissForKey(Qt::ControlModifier | Qt::Key_Escape, false, focusInCard));
            QVERIFY(!shouldDismissForKey(Qt::Key_Return, false, focusInCard));
        }
    }

    void emergencyShortcutMatchesExactlyRegardlessOfFocus()
    {
        const auto modifiers = Qt::ControlModifier | Qt::ShiftModifier;
        const auto shortcut = modifiers | Qt::Key_F12;
        for (const bool focusInCard : {false, true}) {
            QVERIFY(shouldDismissForKey(shortcut, false, focusInCard, shortcut));
            QVERIFY(!shouldDismissForKey(shortcut, true, focusInCard, shortcut));
            QVERIFY(!shouldDismissForKey(Qt::ControlModifier | Qt::Key_F12, false, focusInCard, shortcut));
            QVERIFY(!shouldDismissForKey(modifiers | Qt::AltModifier | Qt::Key_F12, false, focusInCard, shortcut));
            QVERIFY(!shouldDismissForKey(modifiers | Qt::Key_F11, false, focusInCard, shortcut));
            QVERIFY(!shouldDismissForKey(Qt::MetaModifier | Qt::Key_Escape, false, focusInCard, shortcut));
            QCOMPARE(shouldDismissForKey(Qt::Key_Escape, false, focusInCard, shortcut), !focusInCard);
        }
    }

    void needsBothEndpointsAndNoCardInteraction()
    {
        for (const bool backgroundPress : {false, true}) {
            for (const bool backgroundRelease : {false, true}) {
                for (const bool interactingAtPress : {false, true}) {
                    for (const bool interactingAtRelease : {false, true}) {
                        BackgroundClick click;
                        click.press({0, 0}, backgroundPress, interactingAtPress);
                        QCOMPARE(click.release({1, 1}, 10, backgroundRelease, interactingAtRelease),
                                 backgroundPress && backgroundRelease && !interactingAtPress && !interactingAtRelease);
                        QVERIFY(!click.pending());
                    }
                }
            }
        }
    }

    void dragCannotBecomeAClickEvenIfThePointerReturns()
    {
        BackgroundClick click;
        click.press({100, 100}, true, false);
        click.move({96, 104}, 10);
        QVERIFY(click.pending());
        click.move({95, 105}, 10);
        QVERIFY(!click.release({100, 100}, 10, true, false));

        click.press({100, 100}, true, false);
        QVERIFY(!click.release({110, 100}, 10, true, false));
    }

    void cancellationRequiresANewPress()
    {
        BackgroundClick click;
        click.press({0, 0}, true, false);
        click.cancel();
        QVERIFY(!click.release({0, 0}, 10, true, false));
        click.press({0, 0}, true, false);
        QVERIFY(click.release({0, 0}, 10, true, false));
        QVERIFY(!click.release({0, 0}, 10, true, false));
    }
};

QTEST_GUILESS_MAIN(TestDismissalPolicy)
#include "tst_dismissalpolicy.moc"
