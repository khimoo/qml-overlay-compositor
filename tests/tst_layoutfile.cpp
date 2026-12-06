// SPDX-License-Identifier: GPL-3.0-or-later
#include "layoutfile.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace qoc;

class TestLayoutFile : public QObject
{
    Q_OBJECT

    static Layout sample()
    {
        return {
            {QStringLiteral("notes"), {.output = {.manufacturer = "Dell", .model = "U2720Q", .serial = "ABC", .port = "DP-1"},
                                       .x = 10, .y = 20, .w = 300, .h = 200, .z = 3}},
            {QStringLiteral("org.mozilla.Thunderbird"), {.output = {.port = "HDMI-A-1"}, .x = -5, .y = 0, .w = 800, .h = 600, .z = 1}},
            {QStringLiteral("org.mozilla.Thunderbird#2"), {.output = {.port = "DP-1"}, .x = 12, .y = 34, .w = 640, .h = 480, .z = 5}},
        };
    }

private slots:
    void savedLayoutLoadsBackUnchanged()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("state/qml-overlay-compositor/layout.json");
        QVERIFY(layoutfile::save(path, sample()));
        const auto loaded = layoutfile::load(path);
        QVERIFY(!loaded.corrupt);
        QCOMPARE(loaded.layout, sample());
    }

    void saveReplacesFileWithoutLeavingTemporaries()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("layout.json");
        QVERIFY(layoutfile::save(path, sample()));
        Layout changed = sample();
        changed["notes"].x = 999;
        QVERIFY(layoutfile::save(path, changed));
        QCOMPARE(layoutfile::load(path).layout, changed);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden), QStringList{"layout.json"});
    }

    void failedSaveKeepsPreviousFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("layout.json");
        QVERIFY(layoutfile::save(path, sample()));
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        Layout changed = sample();
        changed.remove("org.mozilla.Thunderbird");
        QString error;
        const bool saved = layoutfile::save(path, changed, &error);
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        if (saved)
            QSKIP("directory permissions are not enforced (running as root?)");
        QVERIFY(!error.isEmpty());
        QCOMPARE(layoutfile::load(path).layout, sample());
    }

    void missingFileIsAnEmptyLayout()
    {
        QTemporaryDir dir;
        const auto loaded = layoutfile::load(dir.filePath("nope.json"));
        QVERIFY(!loaded.corrupt);
        QVERIFY(loaded.layout.isEmpty());
    }

    void corruptFileIsMovedAsideNotOverwritten()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("layout.json");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ not json");
        f.close();

        const auto loaded = layoutfile::load(path);
        QVERIFY(loaded.corrupt);
        QVERIFY(loaded.layout.isEmpty());
        QVERIFY(!QFile::exists(path));
        QFile aside(loaded.quarantinedTo);
        QVERIFY(aside.open(QIODevice::ReadOnly));
        QCOMPARE(aside.readAll(), QByteArray("{ not json"));
    }

    void entriesWithoutSizeAreSkipped()
    {
        const auto layout = layoutfile::parse(R"({"version":1,"cards":{
            "ok":{"output":"DP-2","x":1,"y":2,"w":3,"h":4,"z":5},
            "bad":{"x":1,"y":2}}})");
        QVERIFY(layout);
        QCOMPARE(layout->keys(), QStringList{"ok"});
        QCOMPARE(layout->value("ok").output, OutputIdentity{.port = "DP-2"});
    }

    void unknownVersionIsRejected()
    {
        QVERIFY(!layoutfile::parse(R"({"version":2,"cards":{}})"));
    }

    void windowKeysPreferAppIdAndFallBackOnlyWhenEmpty()
    {
        QCOMPARE(windowCardId("discord", "Friends", {}), "discord");
        QCOMPARE(windowCardId("discord", "New title", {}), "discord");
        QCOMPARE(windowCardId({}, "メモ", {}), "メモ");
        QCOMPARE(windowCardId({}, {}, {}), "window");
    }

    void windowKeysSkipInUseIdsAndReuseReleasedSlots()
    {
        QCOMPARE(windowCardId("discord", {}, {"discord"}), "discord#2");
        QCOMPARE(windowCardId("discord", {}, {"discord#2", "discord"}), "discord#3");
        QCOMPARE(windowCardId("discord", {}, {"discord#2"}), "discord");
        QCOMPARE(windowCardId({}, "メモ", {"メモ", "メモ#3"}), "メモ#2");
    }

    void defaultPathFollowsXdgStateHome()
    {
        QProcessEnvironment env;
        env.insert("HOME", "/home/u");
        QCOMPARE(layoutfile::defaultPath(env), "/home/u/.local/state/qml-overlay-compositor/layout.json");
        env.insert("XDG_STATE_HOME", "relative/ignored");
        QCOMPARE(layoutfile::defaultPath(env), "/home/u/.local/state/qml-overlay-compositor/layout.json");
        env.insert("XDG_STATE_HOME", "/state");
        QCOMPARE(layoutfile::defaultPath(env), "/state/qml-overlay-compositor/layout.json");
    }

    void disabledAppsRoundTripAndBackwardCompatibility()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("layout.json");
        QVERIFY(layoutfile::save(path, sample(), nullptr, {"slack", "discord", "slack", ""}));
        const auto loaded = layoutfile::load(path);
        QVERIFY(!loaded.corrupt);
        QCOMPARE(loaded.layout, sample());
        QCOMPARE(loaded.disabledApps, (QStringList{"discord", "slack"}));

        QStringList legacyDisabled = {"stale"};
        const auto legacy = layoutfile::parse(R"({"version":1,"cards":{}})", &legacyDisabled);
        QVERIFY(legacy);
        QVERIFY(legacyDisabled.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestLayoutFile)
#include "tst_layoutfile.moc"
