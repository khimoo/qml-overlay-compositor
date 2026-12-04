// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboardsync.h"

#include <QMimeData>
#include <QTest>

using namespace qoc;

namespace {
QByteArray fp(const QString &text)
{
    QMimeData d;
    d.setText(text);
    return clipboardFingerprint(d);
}
} // namespace

class TestClipboardSync : public QObject
{
    Q_OBJECT

private slots:
    void echoOfOurOwnWriteIsNotSentBack()
    {
        ClipboardLoopGuard g;
        QVERIFY(g.shouldForward(ClipboardSide::Outer, fp("hello")));
        g.wrote(ClipboardSide::Inner, fp("hello"));
        QVERIFY(!g.shouldForward(ClipboardSide::Inner, fp("hello")));
    }

    void realChangeOnTheOtherSideIsForwarded()
    {
        ClipboardLoopGuard g;
        g.wrote(ClipboardSide::Inner, fp("hello"));
        QVERIFY(g.shouldForward(ClipboardSide::Inner, fp("world")));
    }

    void sameTextCopiedAgainAfterTheEchoIsForwarded()
    {
        ClipboardLoopGuard g;
        g.wrote(ClipboardSide::Inner, fp("a"));
        QVERIFY(!g.shouldForward(ClipboardSide::Inner, fp("a")));
        g.wrote(ClipboardSide::Outer, fp("b"));
        QVERIFY(!g.shouldForward(ClipboardSide::Outer, fp("b")));
        QVERIFY(g.shouldForward(ClipboardSide::Inner, fp("a")));
    }

    void writeToOneSideDoesNotMuteTheOther()
    {
        ClipboardLoopGuard g;
        g.wrote(ClipboardSide::Inner, fp("a"));
        QVERIFY(g.shouldForward(ClipboardSide::Outer, fp("a")));
    }

    void onlySupportedFormatsAreCopied()
    {
        QMimeData src;
        src.setText("t");
        src.setHtml("<b>t</b>");
        src.setData("application/x-private", "secret");
        const auto copy = copySyncable(src);
        QVERIFY(copy);
        QCOMPARE(copy->text(), QString("t"));
        QCOMPARE(copy->html(), QString("<b>t</b>"));
        QVERIFY(!copy->hasFormat("application/x-private"));

        QMimeData unsupported;
        unsupported.setData("application/x-private", "secret");
        QVERIFY(!copySyncable(unsupported));
    }

    void fingerprintDependsOnContent()
    {
        QCOMPARE(fp("a"), fp("a"));
        QVERIFY(fp("a") != fp("b"));
    }
};

QTEST_GUILESS_MAIN(TestClipboardSync)
#include "tst_clipboardsync.moc"
