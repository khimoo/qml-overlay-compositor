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
    void echoesOfOurOwnWriteAreNotSentBack()
    {
        ClipboardLoopGuard g;
        QVERIFY(g.shouldForward(fp("hello")));
        QVERIFY(!g.shouldForward(fp("hello")));
        QVERIFY(!g.shouldForward(fp("hello")));
    }

    void newContentFromEitherSideIsForwarded()
    {
        ClipboardLoopGuard g;
        QVERIFY(g.shouldForward(fp("a")));
        QVERIFY(g.shouldForward(fp("b")));
        QVERIFY(g.shouldForward(fp("a")));
    }

    void plainTextAlsoGetsTheUtf8Type()
    {
        QMimeData src;
        src.setData("text/plain", "h\xc3\xa9llo");
        const auto copy = copySyncable(src);
        QVERIFY(copy);
        QCOMPARE(copy->data("text/plain;charset=utf-8"), QByteArray("h\xc3\xa9llo"));
        QCOMPARE(copy->data("text/plain"), QByteArray("h\xc3\xa9llo"));
    }

    void foldedUtf8TypeHasTheSameFingerprint()
    {
        QMimeData folded;
        folded.setData("text/plain", "x");
        QMimeData full;
        full.setData("text/plain;charset=utf-8", "x");
        full.setData("text/plain", "x");
        QCOMPARE(clipboardFingerprint(folded), clipboardFingerprint(full));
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
