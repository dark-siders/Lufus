//--- tst_cli: разбор опций полного CLI-режима и проверка сочетаний ---
#include <QtTest>

#include <QCommandLineParser>

#include "cli/CliOptions.h"

using namespace lufus;

namespace {

/// Разбор аргументов ровно так, как это делает main(): те же описания опций
/// (один каталог), затем CliOptions::fromParser.
CliOptions parseArgs(const QStringList &args)
{
  QCommandLineParser parser;
  for (const QCommandLineOption &option : CliOptions::makeOptions()) {
    parser.addOption(option);
  }
  parser.parse(QStringList{QStringLiteral("lufus")} + args);
  return CliOptions::fromParser(parser);
}

} // namespace

class TestCli : public QObject
{
  Q_OBJECT

private slots:
  void invocationDetectsWriteFlags()
  {
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--image"), QStringLiteral("a.iso")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--iso"), QStringLiteral("a.iso")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--device"), QStringLiteral("/dev/sdb")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--mode"), QStringLiteral("dd")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--list-editions")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--dry-run")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--yes")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--json")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--quiet")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--allow-internal")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--mode=erase")}));
  }

  void invocationIgnoresOtherModes()
  {
    QVERIFY(!CliOptions::isInvocation(QStringList{}));
    QVERIFY(!CliOptions::isInvocation(QStringList{QStringLiteral("--help")}));
    QVERIFY(!CliOptions::isInvocation(QStringList{QStringLiteral("--list-devices")}));
    QVERIFY(!CliOptions::isInvocation(QStringList{QStringLiteral("--block-check"),
                                                 QStringLiteral("/dev/sdb")}));
    //--- После «--» позиционные аргументы не считаются опциями ---
    QVERIFY(!CliOptions::isInvocation(QStringList{QStringLiteral("--"),
                                                 QStringLiteral("--image"),
                                                 QStringLiteral("a.iso")}));
  }

  void invocationHandlesInlineValues()
  {
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--iso=/tmp/a.iso")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--device=/dev/sdb")}));
    QVERIFY(CliOptions::isInvocation(QStringList{QStringLiteral("--label=LINUX")}));
  }

  void parsesIsoJob()
  {
    const CliOptions options = parseArgs({
        QStringLiteral("--device"), QStringLiteral("/dev/sdb"),
        QStringLiteral("--image"), QStringLiteral("/tmp/linux.iso"),
        QStringLiteral("--mode"), QStringLiteral("iso"),
        QStringLiteral("--fs"), QStringLiteral("ntfs"),
        QStringLiteral("--scheme"), QStringLiteral("gpt"),
        QStringLiteral("--target"), QStringLiteral("uefi"),
        QStringLiteral("--cluster"), QStringLiteral("8192"),
        QStringLiteral("--label"), QStringLiteral("LINUX"),
        QStringLiteral("--persistence"), QStringLiteral("2048"),
        QStringLiteral("--extended-label"),
        QStringLiteral("--full-format"),
        QStringLiteral("--no-verify"),
        QStringLiteral("--yes"),
    });

    QVERIFY2(options.error.isEmpty(), qPrintable(options.error));
    QVERIFY(options.active);
    QCOMPARE(options.devicePath, QStringLiteral("/dev/sdb"));
    QCOMPARE(options.imagePath, QStringLiteral("/tmp/linux.iso"));
    QCOMPARE(options.mode, WriteMode::Iso);
    QCOMPARE(options.fileSystem, FileSystemKind::Ntfs);
    QCOMPARE(options.scheme, PartitionScheme::Gpt);
    QCOMPARE(options.target, TargetSystem::Uefi);
    QCOMPARE(options.clusterSize, quint32(8192));
    QCOMPARE(options.volumeLabel, QStringLiteral("LINUX"));
    QCOMPARE(options.persistenceBytes, quint64(2048) * 1024 * 1024);
    QVERIFY(options.extendedLabel);
    QVERIFY(options.fullFormat);
    QVERIFY(!options.verify);
    QVERIFY(options.assumeYes);
  }

  void parsesWtgOptions()
  {
    const CliOptions options = parseArgs({
        QStringLiteral("--device"), QStringLiteral("/dev/sdb"),
        QStringLiteral("--image"), QStringLiteral("win.iso"),
        QStringLiteral("--mode"), QStringLiteral("wtg"),
        QStringLiteral("--wim-index"), QStringLiteral("3"),
        QStringLiteral("--wtg-user"), QStringLiteral("User"),
        QStringLiteral("--wtg-password"), QStringLiteral("secret"),
        QStringLiteral("--wtg-disable-telemetry"),
    });

    QVERIFY2(options.error.isEmpty(), qPrintable(options.error));
    QCOMPARE(options.mode, WriteMode::WindowsToGo);
    QCOMPARE(options.wimIndex, 3);
    QCOMPARE(options.wtgUser, QStringLiteral("User"));
    QCOMPARE(options.wtgPassword, QStringLiteral("secret"));
    QVERIFY(options.wtgDisableTelemetry);
    QVERIFY(options.wtgOptionsSet);
  }

  void parsesWindowsOptions()
  {
    const CliOptions options = parseArgs({
        QStringLiteral("--device"), QStringLiteral("/dev/sdb"),
        QStringLiteral("--image"), QStringLiteral("win.iso"),
        QStringLiteral("--mode"), QStringLiteral("iso"),
        QStringLiteral("--win-bypass"),
        QStringLiteral("--win-user"), QStringLiteral("User"),
        QStringLiteral("--win-password"), QStringLiteral("secret"),
        QStringLiteral("--win-telemetry"),
        QStringLiteral("--win-sku-si-policy"),
    });

    QVERIFY2(options.error.isEmpty(), qPrintable(options.error));
    QVERIFY(options.windowsOptionsSet);
    QVERIFY(options.winBypass);
    QCOMPARE(options.winUser, QStringLiteral("User"));
    QCOMPARE(options.winPassword, QStringLiteral("secret"));
    QVERIFY(options.winTelemetry);
    QVERIFY(options.winSkuSiPolicy);
  }

  void defaultsToIsoAndAutoCluster()
  {
    const CliOptions options = parseArgs({
        QStringLiteral("--device"), QStringLiteral("/dev/sdb"),
        QStringLiteral("--image"), QStringLiteral("a.iso"),
        QStringLiteral("--cluster"), QStringLiteral("auto"),
    });

    QVERIFY2(options.error.isEmpty(), qPrintable(options.error));
    QCOMPARE(options.mode, WriteMode::Iso);
    QCOMPARE(options.fileSystem, FileSystemKind::Fat32);
    QCOMPARE(options.scheme, PartitionScheme::Mbr);
    QCOMPARE(options.target, TargetSystem::Bios);
    QCOMPARE(options.clusterSize, quint32(0));
    QVERIFY(options.verify);
  }

  void rejectsUnknownValues()
  {
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("bogus")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--fs"), QStringLiteral("btrfs")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--scheme"), QStringLiteral("apm")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--target"), QStringLiteral("arm")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--cluster"), QStringLiteral("1000")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--cluster"), QStringLiteral("1048576")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("wtg"),
                        QStringLiteral("--wim-index"), QStringLiteral("0")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--persistence"), QStringLiteral("many")}).error.isEmpty());
  }

  void rejectsBadCombinations()
  {
    //--- Проверки идут только при активном CLI-задании ---
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--verify"), QStringLiteral("--no-verify")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("dd"),
                        QStringLiteral("--full-format")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("dd"),
                        QStringLiteral("--persistence"), QStringLiteral("1024")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("erase"),
                        QStringLiteral("--extended-label")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--erase-random")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("format"),
                        QStringLiteral("--wtg-user"), QStringLiteral("User")}).error.isEmpty());
    QVERIFY(parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                       QStringLiteral("--win-user"), QStringLiteral("User")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("dd"),
                        QStringLiteral("--win-bypass")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("iso"),
                        QStringLiteral("--win-password"), QStringLiteral("x")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("wtg"),
                        QStringLiteral("--wtg-no-bypass"),
                        QStringLiteral("--wtg-user"), QStringLiteral("User")}).error.isEmpty());
    QVERIFY(!parseArgs({QStringLiteral("--mode"), QStringLiteral("format"),
                        QStringLiteral("--fs"), QStringLiteral("ext4")}).error.isEmpty());
  }

  void rejectsPositionalArguments()
  {
    //--- Сломанное продолжение строки в оболочке: `\` + пробел вместо `\`
    //    в конце строки экранирует пробел, и следующая опция становится
    //    позиционным аргументом. Такой ввод обязан падать, а не терять
    //    --scheme и --win-bypass молча ---
    const CliOptions broken = parseArgs({
        QStringLiteral("--device"), QStringLiteral("/dev/sdb"),
        QStringLiteral("--image"), QStringLiteral("/tmp/windows.iso"),
        QStringLiteral("--mode"), QStringLiteral("iso"),
        QStringLiteral(" --scheme"), QStringLiteral("gpt"),
        QStringLiteral("--target"), QStringLiteral("uefi"),
        QStringLiteral(" --win-bypass"),
        QStringLiteral("--win-user"), QStringLiteral("User")});
    QVERIFY(!broken.error.isEmpty());
    QVERIFY(broken.error.contains(QStringLiteral("\" --scheme\"")));
    QVERIFY(broken.error.contains(QStringLiteral("\" --win-bypass\"")));

    //--- Позиционные аргументы без задания записи ошибкой не считаются:
    //    так выглядят вызовы обычных режимов (--help и т. п.) ---
    QVERIFY(parseArgs({QStringLiteral("stuff")}).error.isEmpty());
  }

  void activeRequiresWriteIntent()
  {
    const CliOptions inactive = parseArgs({QStringLiteral("--fs"), QStringLiteral("ntfs")});
    QVERIFY(!inactive.active);
    QVERIFY(inactive.error.isEmpty());
  }
};

QTEST_APPLESS_MAIN(TestCli)

#include "tst_cli.moc"
