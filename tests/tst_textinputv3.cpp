// SPDX-License-Identifier: GPL-3.0-or-later
#include "textinputv3.h"

#include <QInputMethodEvent>
#include <QTest>

using namespace qoc;

namespace {
std::unique_ptr<QInputMethodEvent> preeditEvent(const QString &preedit, std::optional<int> cursor = std::nullopt)
{
    QList<QInputMethodEvent::Attribute> attrs;
    if (cursor)
        attrs << QInputMethodEvent::Attribute(QInputMethodEvent::Cursor, *cursor, 1);
    return std::make_unique<QInputMethodEvent>(preedit, attrs);
}

std::unique_ptr<QInputMethodEvent> commitEvent(const QString &commit, int replaceFrom = 0, int replaceLength = 0)
{
    auto e = std::make_unique<QInputMethodEvent>();
    e->setCommitString(commit, replaceFrom, replaceLength);
    return e;
}
} // namespace

class TestTextInputV3 : public QObject
{
    Q_OBJECT

private slots:
    void requestsTakeEffectOnlyOnCommit()
    {
        TextInputV3Model m;
        m.enable();
        m.setSurroundingText("abc", 3, 3);
        QVERIFY(!m.current().enabled);
        QVERIFY(!m.current().surrounding);

        const auto r = m.commit();
        QVERIFY(r.enabledChanged);
        QVERIFY(m.current().enabled);
        QCOMPARE(m.current().surrounding, (SurroundingText{"abc", 3, 3}));
    }

    void serialCountsCommits()
    {
        TextInputV3Model m;
        QCOMPARE(m.serial(), 0u);
        m.commit();
        m.enable();
        m.commit();
        QCOMPARE(m.serial(), 2u);
    }

    void enableResetsEarlierStateButKeepsStateSentAfterIt()
    {
        TextInputV3Model m;
        m.enable();
        m.setSurroundingText("old", 0, 0);
        m.setCursorRectangle({1, 2, 3, 4});
        m.commit();

        m.enable();
        m.setContentType(ContentHint::Multiline, quint32(ContentPurpose::Email));
        const auto r = m.commit();
        QVERIFY(!r.enabledChanged);
        QVERIFY(!m.current().surrounding);
        QVERIFY(!m.current().cursorRectangle);
        QCOMPARE(m.current().contentPurpose, ContentPurpose::Email);
    }

    void disableClearsContentTypeAfterCommit()
    {
        TextInputV3Model m;
        m.enable();
        m.setContentType(0, quint32(ContentPurpose::Password));
        m.commit();
        m.disable();
        QVERIFY(m.current().enabled);
        QVERIFY(m.commit().enabledChanged);
        QCOMPARE(m.current(), TextInputV3State{});
    }

    void changeCauseLastsOneCommit()
    {
        TextInputV3Model m;
        m.enable();
        m.setTextChangeCause(1);
        m.commit();
        QCOMPARE(m.current().changeCause, 1u);
        m.commit();
        QCOMPARE(m.current().changeCause, kChangeCauseInputMethod);
    }

    void leaveDropsCurrentAndPendingState()
    {
        TextInputV3Model m;
        m.enable();
        m.commit();
        m.setSurroundingText("x", 0, 0);
        m.leave();
        QVERIFY(!m.current().enabled);
        m.commit();
        QVERIFY(!m.current().surrounding);
    }

    void queriesConvertUtf8OffsetsToQStringIndices()
    {
        TextInputV3Model m;
        m.enable();
        // "あい|う" with the cursor after い: 2 characters, 6 bytes. Anchor before あ.
        m.setSurroundingText("あいう", 6, 0);
        m.commit();
        QCOMPARE(answerInputMethodQuery(m.current(), Qt::ImEnabled), QVariant(true));
        QCOMPARE(answerInputMethodQuery(m.current(), Qt::ImSurroundingText), QVariant("あいう"));
        QCOMPARE(answerInputMethodQuery(m.current(), Qt::ImCursorPosition), QVariant(2));
        QCOMPARE(answerInputMethodQuery(m.current(), Qt::ImAnchorPosition), QVariant(0));
        QCOMPARE(answerInputMethodQuery(m.current(), Qt::ImCurrentSelection), QVariant("あい"));
    }

    void offsetsInsideACharacterRoundDown()
    {
        QCOMPARE(utf8OffsetToIndex("aあb", 2), 1);
        QCOMPARE(utf8OffsetToIndex("aあb", 4), 2);
        QCOMPARE(utf8OffsetToIndex("aあb", 99), 3);
        QCOMPARE(utf8OffsetToIndex("😀x", 4), 2);
    }

    void passwordFieldsTurnOffPrediction()
    {
        const auto hints = toQtHints(0, ContentPurpose::Password);
        QVERIFY(hints & Qt::ImhHiddenText);
        QVERIFY(hints & Qt::ImhSensitiveData);
        QVERIFY(hints & Qt::ImhNoPredictiveText);
    }

    void preeditCursorIsSentInBytes()
    {
        const auto e = preeditEvent("にほんご", 2);
        const auto out = translateInputMethodEvent(*e, {}, {});
        QCOMPARE(out.preedit, (Preedit{"にほんご", 6, 6}));
        QVERIFY(!out.commitString);
        QVERIFY(out.needsDone);
    }

    void preeditWithoutCursorAttributePutsCursorAtEnd()
    {
        const auto out = translateInputMethodEvent(*preeditEvent("かな"), {}, {});
        QCOMPARE(out.preedit, (Preedit{"かな", 6, 6}));
    }

    void hiddenCursorIsMinusOne()
    {
        QList<QInputMethodEvent::Attribute> attrs{{QInputMethodEvent::Cursor, 0, 0}};
        const QInputMethodEvent e("かな", attrs);
        QCOMPARE(translateInputMethodEvent(e, {}, {}).preedit, (Preedit{"かな", -1, -1}));
    }

    void commitClearsPreeditAndAsksForDone()
    {
        const auto out = translateInputMethodEvent(*commitEvent("日本語"), {}, "にほんご");
        QCOMPARE(out.commitString, QString("日本語"));
        QVERIFY(!out.preedit);
        QVERIFY(out.needsDone);
    }

    void emptyEventWithNoPreeditNeedsNothing()
    {
        const auto out = translateInputMethodEvent(QInputMethodEvent(), {}, {});
        QVERIFY(!out.needsDone);
    }

    void replacementBecomesByteCountsAroundCursor()
    {
        TextInputV3State s{.enabled = true, .surrounding = SurroundingText{"漢字かな", 6, 6}};
        // Replace the 2 characters before the cursor (漢字) with 感じ.
        const auto out = translateInputMethodEvent(*commitEvent("感じ", -2, 2), s, {});
        QCOMPARE(out.deleteSurrounding, (std::pair<quint32, quint32>{6, 0}));
        QCOMPARE(out.commitString, QString("感じ"));

        // One character on each side of the cursor.
        const auto around = translateInputMethodEvent(*commitEvent("x", -1, 2), s, {});
        QCOMPARE(around.deleteSurrounding, (std::pair<quint32, quint32>{3, 3}));
    }

    void replacementWithoutSurroundingTextIsDropped()
    {
        const auto out = translateInputMethodEvent(*commitEvent("x", -1, 1), {}, {});
        QVERIFY(!out.deleteSurrounding);
        QCOMPARE(out.commitString, QString("x"));
    }
};

QTEST_GUILESS_MAIN(TestTextInputV3)
#include "tst_textinputv3.moc"
