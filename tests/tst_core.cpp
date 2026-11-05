//--- Модульные проверки типов, задания и журнала ---
#include "core/AutorunFiles.h"
#include "core/Job.h"
#include "core/Progress.h"
#include "core/Types.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufus;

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
    QCOMPARE(lufus::formatSize(bytes), expected);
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
    QCOMPARE(lufus::formatDuration(milliseconds), expected);
  }

  void fileSystemOptions()
  {
    const auto &options = lufus::fileSystemOptions();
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

  void fullFormatRoundTrip()
  {
    //--- Полное форматирование: флаг доезжает до root-воркера ---
    WriteJob job;
    job.mode = WriteMode::Format;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.fullFormat = true;
    QVERIFY(job.toJson().contains(QStringLiteral("\"fullFormat\":true")));

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(parsed.fullFormat);

    //--- Выключенный флаг не сериализуется и читается как false ---
    job.fullFormat = false;
    QVERIFY(!job.toJson().contains(QStringLiteral("fullFormat")));
    error.clear();
    const WriteJob plain = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(!plain.fullFormat);
  }

  void fullFormatOnlyInIsoAndFormatModes()
  {
    //--- В DD раздела нет: затирать нечего, и режим Erase уже стирает весь носитель ---
    WriteJob job;
    job.mode = WriteMode::DdRaw;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/image.iso");
    job.fullFormat = true;

    QString error;
    const WriteJob rejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("Full format")));

    //--- ISO-режим флаг принимает ---
    job.mode = WriteMode::Iso;
    error.clear();
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(parsed.fullFormat);
  }

  void sectorSizeRoundTrip()
  {
    //--- Advanced format: 512 (по умолчанию) и 4096 (4Kn) доезжают до воркера ---
    WriteJob job;
    job.mode = WriteMode::Iso;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/image.iso");
    QCOMPARE(job.sectorSize, 512u);

    job.sectorSize = 4096;
    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.sectorSize, 4096u);

    //--- Пустой/нулевой sectorSize читается как 512 ---
    QJsonObject object = QJsonDocument::fromJson(job.toJson().toUtf8()).object();
    object.insert(QStringLiteral("sectorSize"), 0);
    error.clear();
    const WriteJob def =
        WriteJob::fromJson(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(def.sectorSize, 512u);
  }

  void sectorSizeRejectsNonStandardValues()
  {
    //--- Логический сектор бывает 512 или 4096: прочее — ошибка отправителя ---
    WriteJob job;
    job.mode = WriteMode::Iso;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/image.iso");
    QJsonObject object = QJsonDocument::fromJson(job.toJson().toUtf8()).object();
    object.insert(QStringLiteral("sectorSize"), 1024);

    QString error;
    const WriteJob rejected =
        WriteJob::fromJson(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("sector size")));
  }

  void eraseModeRoundTrip()
  {
    //--- Стирание: образа нет, носителя достаточно; ключ режима — "erase" ---
    WriteJob job;
    job.mode = WriteMode::Erase;
    job.devicePath = QStringLiteral("/dev/sdb");

    QVERIFY(job.toJson().contains(QStringLiteral("\"mode\":\"erase\"")));
    QVERIFY(!job.toJson().contains(QStringLiteral("eraseRandom")));

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.mode, WriteMode::Erase);
    QVERIFY(parsed.imagePath.isEmpty());
    QVERIFY(!parsed.eraseRandom);
  }

  void eraseRandomOnlyInEraseMode()
  {
    WriteJob plausiblyNamed;
    plausiblyNamed.mode = WriteMode::Format;
    plausiblyNamed.devicePath = QStringLiteral("/dev/sdb");
    plausiblyNamed.eraseRandom = true;
    QVERIFY(plausiblyNamed.toJson().contains(QStringLiteral("\"eraseRandom\":true")));

    QString error;
    const WriteJob rejected = WriteJob::fromJson(plausiblyNamed.toJson(), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("Random data")));

    plausiblyNamed.mode = WriteMode::Erase;
    error.clear();
    const WriteJob parsed = WriteJob::fromJson(plausiblyNamed.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(parsed.eraseRandom);
  }

  void autorunInfContents()
  {
    const QByteArray inf = AutorunFiles::infContents(QStringLiteral("LUFSUS"));
    const QString text = QString::fromUtf8(inf);
    //--- CRLF: Проводник Windows ищет именно такой перевод строк ---
    QVERIFY(text.contains(QStringLiteral("[autorun]\r\n")));
    QVERIFY(text.contains(QStringLiteral("label=LUFSUS\r\n")));
    QVERIFY(text.contains(QStringLiteral("icon=autorun.ico\r\n")));
    QVERIFY(AutorunFiles::iconFileName() == QStringLiteral("autorun.ico"));

    //--- Пустая метка: строка label пропускается, ссылка на иконку остаётся ---
    const QString empty = QString::fromUtf8(AutorunFiles::infContents(QString()));
    QVERIFY(!empty.contains(QStringLiteral("label=")));
    QVERIFY(empty.contains(QStringLiteral("icon=autorun.ico\r\n")));
  }

  void autorunWriteFiles()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray iconData = QByteArrayLiteral("icon-bytes");
    QString error;
    QVERIFY2(AutorunFiles::writeFiles(dir.path(), QStringLiteral("LUFSUS"), iconData, &error),
             qPrintable(error));

    QFile icon(dir.path() + QStringLiteral("/autorun.ico"));
    QVERIFY(icon.open(QIODevice::ReadOnly));
    QCOMPARE(icon.readAll(), iconData);

    QFile inf(dir.path() + QStringLiteral("/autorun.inf"));
    QVERIFY(inf.open(QIODevice::ReadOnly));
    QCOMPARE(inf.readAll(), AutorunFiles::infContents(QStringLiteral("LUFSUS")));
  }

  void extendedLabelRoundTrip()
  {
    WriteJob job;
    job.mode = WriteMode::Format;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.extendedLabel = true;

    QVERIFY(job.toJson().contains(QStringLiteral("\"extendedLabel\":true")));

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(parsed.extendedLabel);

    //--- По умолчанию выключено: в JSON ключ не попадает вообще ---
    WriteJob plainJob;
    plainJob.mode = WriteMode::Format;
    plainJob.devicePath = QStringLiteral("/dev/sdb");
    QVERIFY(!plainJob.toJson().contains(QStringLiteral("extendedLabel")));
    const WriteJob plain = WriteJob::fromJson(plainJob.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(!plain.extendedLabel);
  }

  void extendedLabelRejectedInDdMode()
  {
    //--- В DD корень носителя — байты образа, файлы дописать нельзя ---
    WriteJob dd;
    dd.mode = WriteMode::DdRaw;
    dd.imagePath = QStringLiteral("/tmp/a.iso");
    dd.devicePath = QStringLiteral("/dev/sdb");
    dd.extendedLabel = true;

    QString error;
    const WriteJob parsed = WriteJob::fromJson(dd.toJson(), &error);
    Q_UNUSED(parsed);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("Extended label")));

    //--- В ISO допустимо ---
    WriteJob iso = dd;
    iso.mode = WriteMode::Iso;
    error.clear();
    const WriteJob isoParsed = WriteJob::fromJson(iso.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(isoParsed.extendedLabel);
  }

  void wtgJobRoundTrip()
  {
    //--- Windows To Go: GPT + UEFI, образ, выбранная редакция и путь к WIM ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.fileSystem = FileSystemKind::Ntfs;
    job.wimIndex = 2;
    job.stagedWimPath = QStringLiteral("/var/tmp/install.wim");

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);

    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.mode, WriteMode::WindowsToGo);
    QCOMPARE(parsed.scheme, PartitionScheme::Gpt);
    QCOMPARE(parsed.target, TargetSystem::Uefi);
    QCOMPARE(parsed.wimIndex, 2);
    QCOMPARE(parsed.stagedWimPath, job.stagedWimPath);
  }

  void wtgModeKeyIsCanonical()
  {
    //--- Канонический ключ режима — "writeMode", старый "mode" читается как есть ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.wimIndex = 1;

    QVERIFY(job.toJson().contains(QStringLiteral("\"writeMode\":\"wtg\"")));

    //--- Задание без "writeMode" (прежняя версия) разбирается по "mode" ---
    QJsonObject object = QJsonDocument::fromJson(job.toJson().toUtf8()).object();
    object.remove(QStringLiteral("writeMode"));
    QString error;
    const WriteJob parsed =
        WriteJob::fromJson(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(parsed.mode, WriteMode::WindowsToGo);
  }

  void wtgJobRejectsUnsupportedLayout()
  {
    //--- Windows To Go возможен только на GPT и только с UEFI ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Mbr;
    job.target = TargetSystem::Uefi;
    job.wimIndex = 1;

    QString error;
    const WriteJob rejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("GPT")));

    //--- BIOS-цель отклоняется ---
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Bios;
    error.clear();
    const WriteJob biosRejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(biosRejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("UEFI")));
  }

  void wtgJobRejectsBadEditionAndPath()
  {
    //--- Редакция не выбрана — задание неполно ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;

    QString error;
    const WriteJob rejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("edition")));

    //--- Путь к извлечённому WIM должен быть абсолютным ---
    job.wimIndex = 1;
    job.stagedWimPath = QStringLiteral("install.wim");
    error.clear();
    const WriteJob relativeRejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(relativeRejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("absolute")));

    //--- И без «..» в компонентах пути ---
    job.stagedWimPath = QStringLiteral("/var/tmp/../tmp/install.wim");
    error.clear();
    const WriteJob dotsRejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(dotsRejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("..")));
  }

  void wtgUnattendRoundTrip()
  {
    //--- Опции первого запуска: едут в задании, чтобы root-воркер записал
    //    ответный файл с той же учётной записью, что выбрана в диалоге ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.wimIndex = 1;
    job.unattendOptions.bypassOnlineAccount = true;
    job.unattendOptions.localUsername = QStringLiteral("User");
    job.unattendOptions.localPassword = QStringLiteral("p&ss<1");
    job.unattendOptions.disableTelemetry = true;

    QVERIFY(job.toJson().contains(QStringLiteral("\"unattend\"")));

    QString error;
    const WriteJob parsed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(parsed.unattendOptions.bypassOnlineAccount);
    QCOMPARE(parsed.unattendOptions.localUsername, QStringLiteral("User"));
    QCOMPARE(parsed.unattendOptions.localPassword, QStringLiteral("p&ss<1"));
    QVERIFY(parsed.unattendOptions.disableTelemetry);

    //--- Без обхода учётка не нужна: задание принимается как есть ---
    job.unattendOptions.bypassOnlineAccount = false;
    job.unattendOptions.localUsername.clear();
    error.clear();
    const WriteJob relaxed = WriteJob::fromJson(job.toJson(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(!relaxed.unattendOptions.bypassOnlineAccount);
  }

  void wtgUnattendOnlyInWindowsToGo()
  {
    //--- В ISO опции первого запуска не используются (там autounattend.xml),
    //    поэтому непустые опции в другом режиме — ошибка отправителя ---
    WriteJob job;
    job.mode = WriteMode::Iso;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/linux.iso");

    //--- В JSON ISO-режима ключа нет вовсе ---
    QVERIFY(!job.toJson().contains(QStringLiteral("\"unattend\"")));

    //--- А если отправитель подсунет его руками — задание отклоняется ---
    QJsonObject object = QJsonDocument::fromJson(job.toJson().toUtf8()).object();
    QJsonObject unattend;
    unattend.insert(QStringLiteral("bypassOnlineAccount"), true);
    unattend.insert(QStringLiteral("localUsername"), QStringLiteral("User"));
    object.insert(QStringLiteral("unattend"), unattend);

    QString error;
    const WriteJob rejected = WriteJob::fromJson(
        QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("Windows To Go")));
  }

  void wtgUnattendRejectsBadUsername()
  {
    //--- Имя учётной записи попадает в ответный файл Windows: запрещённые
    //    символы отсекаются ещё в root-воркере ---
    WriteJob job;
    job.mode = WriteMode::WindowsToGo;
    job.devicePath = QStringLiteral("/dev/sdb");
    job.imagePath = QStringLiteral("/tmp/windows.iso");
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.wimIndex = 1;
    job.unattendOptions.bypassOnlineAccount = true;
    job.unattendOptions.localUsername = QStringLiteral("bad/name");

    QString error;
    const WriteJob rejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(rejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("forbidden character")));

    //--- Пустое имя тоже не годится: Windows не создаст учётную запись ---
    job.unattendOptions.localUsername.clear();
    error.clear();
    const WriteJob emptyRejected = WriteJob::fromJson(job.toJson(), &error);
    Q_UNUSED(emptyRejected);
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("cannot be empty")));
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

  void jobAcceptsAllowedTransforms()
  {
    //--- Валидный Windows-план: unattend в sources/ + правка LabConfig в boot.wim ---
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/w.iso\","
                       "\"devicePath\":\"/dev/sdb\",\"scheme\":\"gpt\","
                       "\"target\":\"uefi\",\"fileSystem\":\"ntfs\",\"isWindows\":true,"
                       "\"transforms\":["
                       "{\"type\":\"unattend\","
                       "\"targetPath\":\"sources/$OEM$/$$/Panther/unattend.xml\"},"
                       "{\"type\":\"registry\",\"wimPath\":\"sources/boot.wim\","
                       "\"hivePath\":\"Windows/System32/config/SYSTEM\","
                       "\"hivePrefix\":\"HKEY_LOCAL_MACHINE\","
                       "\"hiveKeyPath\":\"\\\\Setup\\\\LabConfig\","
                       "\"values\":[{\"name\":\"BypassTPMCheck\",\"value\":1}]}]}"),
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(job.transforms.size(), 2);
  }

  void jobRejectsTransformOutsideAllowedRoots()
  {
    //--- Путь не из белого списка (и «..», и чужой каталог) — отказ на парсинге ---
    for (const QString &badPath : {QStringLiteral("../etc/passwd"),
                                   QStringLiteral("autorun/virus.exe"),
                                   QStringLiteral("/bootkit/x")}) {
      QString error;
      const WriteJob job = WriteJob::fromJson(
          QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/w.iso\","
                         "\"devicePath\":\"/dev/sdb\",\"scheme\":\"gpt\","
                         "\"target\":\"uefi\",\"fileSystem\":\"ntfs\",\"isWindows\":true,"
                         "\"transforms\":[{\"type\":\"inject\",\"targetPath\":\"%1\"}]}")
              .arg(badPath),
          &error);
      QVERIFY2(!error.isEmpty(), qPrintable(badPath));
      QVERIFY(job.transforms.isEmpty());
    }
  }

  void jobRejectsTransformWithoutWindowsFlag()
  {
    //--- Модификации разрешены только для Windows-образов ---
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/a.iso\","
                       "\"devicePath\":\"/dev/sdb\",\"scheme\":\"mbr\","
                       "\"target\":\"bios\",\"fileSystem\":\"vfat\","
                       "\"transforms\":[{\"type\":\"inject\","
                       "\"targetPath\":\"sources/evil.exe\"}]}"),
        &error);
    QVERIFY(!error.isEmpty());
    QVERIFY(job.transforms.isEmpty());
  }

  void jobRejectsForeignRegistryKey()
  {
    //--- Правка чужого ключа вместо LabConfig — отказ ---
    QString error;
    const WriteJob job = WriteJob::fromJson(
        QStringLiteral("{\"mode\":\"iso\",\"imagePath\":\"/tmp/w.iso\","
                       "\"devicePath\":\"/dev/sdb\",\"scheme\":\"gpt\","
                       "\"target\":\"uefi\",\"fileSystem\":\"ntfs\",\"isWindows\":true,"
                       "\"transforms\":[{\"type\":\"registry\","
                       "\"wimPath\":\"sources/boot.wim\","
                       "\"hivePath\":\"Windows/System32/config/SYSTEM\","
                       "\"hivePrefix\":\"HKEY_LOCAL_MACHINE\","
                       "\"hiveKeyPath\":\"\\\\Software\\\\Evil\","
                       "\"values\":[{\"name\":\"X\",\"value\":1}]}]}"),
        &error);
    QVERIFY(!error.isEmpty());
    QVERIFY(job.transforms.isEmpty());
  }

  void stagesHaveNames()
  {
    for (WriteStage stage : {WriteStage::Idle, WriteStage::Analysing, WriteStage::Unmounting,
                             WriteStage::WritingPartitionTable, WriteStage::WritingFilesystem,
                             WriteStage::Mounting, WriteStage::CopyingFiles, WriteStage::Writing,
                             WriteStage::Wiping, WriteStage::Erasing, WriteStage::Verifying,
                             WriteStage::Finalising, WriteStage::Done, WriteStage::Cancelled,
                             WriteStage::Failed}) {
      QVERIFY(!writeStageName(stage).isEmpty());
    }

    for (LogLevel level : {LogLevel::Info, LogLevel::Command, LogLevel::Success, LogLevel::Warning,
                           LogLevel::Error}) {
      QVERIFY(!logLevelName(level).isEmpty());
    }
  }

  void stagesHaveUniqueKeys()
  {
    //--- Ключи этапов уходят по каналу прогресса и парсятся RootAuthority:
    //    дубли или пропуск (так было с «mounting») ломают отображение этапа ---
    const QList<WriteStage> stages = {
        WriteStage::Idle,      WriteStage::Analysing,   WriteStage::Unmounting,
        WriteStage::WritingPartitionTable,              WriteStage::WritingFilesystem,
        WriteStage::Mounting,  WriteStage::CopyingFiles, WriteStage::Writing,
        WriteStage::Wiping,    WriteStage::Erasing,   WriteStage::Verifying, WriteStage::Finalising, WriteStage::Done,
        WriteStage::Cancelled, WriteStage::Failed};
    QSet<QString> keys;
    for (WriteStage stage : stages) {
      const QString key = writeStageKey(stage);
      QVERIFY2(!key.isEmpty(), qPrintable(writeStageName(stage)));
      QVERIFY2(!keys.contains(key), qPrintable(key));
      keys.insert(key);
    }
    //--- Набор, который ждёт RootAuthority::writeStageFromJson ---
    const QSet<QString> expected = {
        "idle", "analysing", "unmounting", "partition_table", "filesystem", "mounting",
        "copying", "writing", "wiping", "erasing", "verifying", "finalising", "done", "cancelled", "failed"};
    QCOMPARE(keys, expected);
  }
};

QTEST_MAIN(TestCore)
#include "tst_core.moc"