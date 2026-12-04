#include "core/LibretroCore.h"

#include <QtTest>

class TestLibretroCore : public QObject {
    Q_OBJECT

private slots:
    void loadsValidCoreAndReadsInfo()
    {
        gt::LibretroCore core;
        QVERIFY2(core.load(QStringLiteral(DUMMY_CORE_PATH)), qPrintable(core.errorString()));
        QVERIFY(core.isLoaded());

        const gt::CoreInfo &info = core.info();
        QCOMPARE(info.name, QStringLiteral("Dummy Core"));
        QCOMPARE(info.version, QStringLiteral("1.2.3"));
        QCOMPARE(info.extensions, (QStringList{"nes", "fds", "unf"})); // lower-cased
        QVERIFY(info.needFullPath);
        QVERIFY(!info.blockExtract);
        QCOMPARE(info.apiVersion, unsigned(RETRO_API_VERSION));
    }

    void unloadClearsState()
    {
        gt::LibretroCore core;
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        core.unload();
        QVERIFY(!core.isLoaded());
        QVERIFY(core.info().name.isEmpty());
    }

    void reloadingWorks()
    {
        gt::LibretroCore core;
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        QVERIFY(core.load(QStringLiteral(DUMMY_CORE_PATH)));
        QCOMPARE(core.info().name, QStringLiteral("Dummy Core"));
    }

    void rejectsMissingFile()
    {
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral("does_not_exist_libretro.dll")));
        QVERIFY(!core.isLoaded());
        QVERIFY(core.errorString().contains(QStringLiteral("not found")));
    }

    void rejectsCoreMissingEntryPoints()
    {
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral(INCOMPLETE_CORE_PATH)));
        QVERIFY(!core.isLoaded());
        QVERIFY2(core.errorString().contains(QStringLiteral("retro_run")), qPrintable(core.errorString()));
    }

    void rejectsNonCoreDll()
    {
        // A real DLL that isn't a libretro core.
        gt::LibretroCore core;
        QVERIFY(!core.load(QStringLiteral("C:/Windows/System32/version.dll")));
        QVERIFY(core.errorString().contains(QStringLiteral("Not a valid libretro core")));
    }
};

QTEST_GUILESS_MAIN(TestLibretroCore)
#include "tst_libretrocore.moc"
