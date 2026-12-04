// SPDX-License-Identifier: GPL-3.0-or-later
#include "dismissalpolicy.h"

#include <QTest>

using namespace qoc;

class TestDismissalPolicy : public QObject
{
    Q_OBJECT

private slots:
    void escapeRespectsFocusButMetaEscapeDoesNot()
    {
        for (const auto focus : {EscapeFocus::Other, EscapeFocus::EmbeddedSurface, EscapeFocus::TextInput}) {
            QCOMPARE(shouldDismissForKey(Qt::Key_Escape, Qt::NoModifier, false, focus), focus == EscapeFocus::Other);
            QVERIFY(shouldDismissForKey(Qt::Key_Escape, Qt::MetaModifier, false, focus));
            QVERIFY(!shouldDismissForKey(Qt::Key_Escape, Qt::MetaModifier, true, focus));
            QVERIFY(!shouldDismissForKey(Qt::Key_Escape, Qt::ControlModifier, false, focus));
            QVERIFY(!shouldDismissForKey(Qt::Key_Escape, Qt::MetaModifier | Qt::ShiftModifier, false, focus));
            QVERIFY(!shouldDismissForKey(Qt::Key_Return, Qt::MetaModifier, false, focus));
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
