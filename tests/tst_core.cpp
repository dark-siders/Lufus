//--- Модульные проверки типов, задания и журнала ---
#include "core/Job.h"
#include "core/Progress.h"
#include "core/Types.h"

#include <QtTest>

using namespace lufsus;

class TestCore : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void formatSize_data()
  {
    QTest::addColumn<quint64>("bytes");
    QTest::addColumn<QString>("expected");

    QTest::newRow("zero") << quint64(0) << QStringLiteral("0 B");
    QTest::newRow("b") << quint64(512) << QStringLiteral("512 B");
    QTest::newRow("kb") << quint64(2048) << QStringLiteral("2.05 KB");
    QTest::newRow("gb") << quint64(4000000000ULL) << QStringLiteral("4.00 GB");
    QTest::newRow("tb") << quint64(1500000000000ULL) << QStringLiteral("1.50 TB");
  }

  void formatSize()
  {
    QFETCH(quint64, bytes);
    QFETCH(QString, expected);
    QCOMPARE(lufsus::formatSize(bytes), expected);
  }

  void formatDuration_data()
  {
    QTest::addColumn<qint64>("milliseconds");
    QTest::addColumn<QString>("expected");

    QTest::newRow("zero") << qint64(0) << QStringLiteral("00:00:00");
    QTest::newRow("seconds") << qint64(83000) << QStringLiteral("00:01:23");
    QTest::newRow("hours") << qint64(3723000) << QStringLiteral("01:02:03");
    QTest::newRow("negative") << qint64(-1) << QStringLiteral("--:--:--");
  }

  void formatDuration()
  {
    QFETCH(qint64, milliseconds);
    QFETCH(QString, expected);
    QCOMPARE(lufsus::formatDuration(milliseconds), expected);
  }

  void fileSystemOptions()
  {
    const auto &options = lufsus::fileSystemOptions();
    QCOMPARE(options.size(), 4);

    for (const FileSystemOption &option : options) {
      QVERIFY(!option.id.isEmpty());
      QVERIFY(!option.label.isEmpty());
      QVERIFY(!option.clusterSizes.isEmpty());
      QCOMPARE(option.maxLabelLength, option.kind == FileSystemKind::Fat32 ? 11 : 32);
    }

    QCOMPARE(defaultClusterSize(FileSystemKind::Fat32).bytes, 4096u);
    QCOMPARE(defaultClusterSize(FileSystemKind::Exfat).bytes, 32768u);
  }

  void schemeAndTargetNames()
  {
    QCOMPARE(partitionSchemeName(PartitionScheme::Mbr), QStringLiteral("MBR"));
    QCOMPARE(partitionSchemeName(PartitionScheme::Gpt), QStringLiteral("GPT"));
    QCOMPARE(targetSystemName(TargetSystem::Uefi), QStringLiteral("UEFI"));
    QCOMPARE(writeModeName(WriteMode::Iso), QStringLiteral("ISO mode"));
    QCOMPARE(writeModeName(WriteMode::DdRaw), QStringLiteral("DD mode"));
    QCOMPARE(writeModeName(WriteMode::Format), QStringLiteral("Non bootable"));
  }

  void formatJobRoundTrip()
  {
    //--- Режим «Non bootable»: образ не нужен, но devicePath обязателен ---
    WriteJob job;
    job.mode = WriteMode::Format;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.scheme = PartitionScheme::Gpt;
    job.fileSystem = FileSystemKind::Ntfs;
    job.clusterSize = 4096;
    job.volumeLabel = QStringLiteral("DATA");

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);

    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.mode, WriteMode::Format);
    QVERIFY(parsed.imagePath.isEmpty());
    QCOMPARE(parsed.fileSystem, FileSystemKind::Ntfs);
    QCOMPARE(parsed.volumeLabel, job.volumeLabel);
  }

  void formatJobSerializesModeKey()
  {
    WriteJob job;
    job.mode = WriteMode::Format;
    job.devicePath = QStringLiteral("/dev/sdb");
    QVERIFY(job.toJson().contains(QStringLiteral("\"mode\":\"format\"")));
  }

  void jobRoundTrip()
  {
    WriteJob job;
    job.mode = WriteMode::Iso;
    job.imagePath = QStringLiteral("/tmp/example.iso");
    job.devicePath = QStringLiteral("/dev/sdb");
    job.deviceModel = QStringLiteral("Flash Drive");
    job.imageSize = 4700000000ULL;
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.fileSystem = FileSystemKind::Exfat;
    job.clusterSize = 65536;
    job.volumeLabel = QStringLiteral("LUFSUS");

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);

    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.mode, job.mode);
    QCOMPARE(parsed.imagePath, job.imagePath);
    QCOMPARE(parsed.devicePath, job.devicePath);
    QCOMPARE(parsed.imageSize, job.imageSize);
    QCOMPARE(parsed.scheme, job.scheme);
    QCOMPARE(parsed.target, job.target);
    QCOMPARE(parsed.fileSystem, job.fileSystem);
    QCOMPARE(parsed.clusterSize, job.clusterSize);
    QCOMPARE(parsed.volumeLabel, job.volumeLabel);
  }

  void jobRejectsForeignDevicePath()
  {
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/a.iso\","
                       "\"devicePath\":\"../../etc/shadow\",\"scheme\":\"mbr\","
                       "\"target\":\"bios\",\"fileSystem\":\"vfat\",\"clusterSize\":4096}"),
        &error);
    QVERIFY(!error.isEmpty());
    QVERIFY(job.devicePath.isEmpty());
  }

  void jobRejectsUnknownValues()
  {
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/a.iso\","
                       "\"devicePath\":\"/dev/sdb\",\"scheme\":\"vtoc\","
                       "\"target\":\"bios\",\"fileSystem\":\"vfat\",\"clusterSize\":4096}"),
        &error);
    QVERIFY(!error.isEmpty());
  }

  void jobTruncatesLabel()
  {
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/a.iso\","
                       "\"devicePath\":\"/dev/sdb\",\"scheme\":\"mbr\","
                       "\"target\":\"bios\",\"fileSystem\":\"vfat\","
                       "\"volumeLabel\":\"ОЧЕНЬДЛИННАЯМЕТКА\"}"),
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(job.volumeLabel.size(), 11);
  }

  void stagesHaveNames()
  {
    for (WriteStage stage : {WriteStage::Idle, WriteStage::Analysing, WriteStage::Unmounting,
                             WriteStage::WritingPartitionTable, WriteStage::WritingFilesystem,
                             WriteStage::Mounting, WriteStage::CopyingFiles, WriteStage::Writing,
                             WriteStage::Verifying, WriteStage::Finalising, WriteStage::Done,
                             WriteStage::Cancelled, WriteStage::Failed}) {
      QVERIFY(!writeStageName(stage).isEmpty());
    }

    for (LogLevel level : {LogLevel::Info, LogLevel::Command, LogLevel::Success, LogLevel::Warning,
                            LogLevel::Error}) {
      QVERIFY(!logLevelName(level).isEmpty());
    }
  }
};

QTEST_MAIN(TestCore)
#include "tst_core.moc"