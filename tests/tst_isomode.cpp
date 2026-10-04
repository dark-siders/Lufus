//--- Тесты ядра ISO-режима: CRC32/GPT, разбор ISO9660, планирование разметки ---
#include "core/Crc32.h"
#include "core/FilesystemFormatter.h"
#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/IsoWriter.h"
#include "core/PartitionTable.h"
#include "src/IsoImageBuilder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufsus;



class TestIsoMode : public QObject {
  Q_OBJECT

private slots:
  void crc32KnownValues();
  void knownGuidTypesHaveMixedEndianBytes();
  void crc32WithZeroedFieldMasksOnlyField();

  void gptHasProtectiveMbrAndValidCrc();
  void gptRoundTripKeepsPartitions();
  void gptCrcBreaksOnSingleBit();
  void mbrActivePartitionAndTypes();

  void isoInspectReadsPvd();
  void isoInspectDetectsElTorito();
  void isoInspectDetectsHybridMbr();
  void isoInspectRejectsGarbage();
  void isoContentBytesUsesSmallerOfTwo();

  void isoExtractorRejectsUnsafePaths();
  void isoExtractorUnpacksNestedDirectories();
  void isoExtractorFiltersByPrefix();

  void formatCommandsMatchFileSystem();
  void clusterValidationPerFileSystem();
  void suggestedClusterGrowsWithSize();

  void isoContentBytesFitPlan();
  void planUefiCreatesEspAndMain();
  void planBiosWithoutHybridWarns();
  void planRejectsTinyDisk();
  void planExt4WarnsAboutWindows();
  void partitionPathUsesPForNvme();
  void tablesRoundTripForBothSchemes();
};

//--- CRC32 ---

void TestIsoMode::crc32KnownValues()
{
  QCOMPARE(crc32(QByteArray()), 0u);
  QCOMPARE(crc32(QByteArray("a")), 0xE8B7BE43u);
  QCOMPARE(crc32(QByteArray("123456789")), 0xCBF43926u);
  QCOMPARE(crc32(QByteArray(32, '\0')), 0x190A55ADu);
}

void TestIsoMode::knownGuidTypesHaveMixedEndianBytes()
{
  //--- В GPT GUID лежат в смешанном порядке: первые три поля little-endian ---
  QCOMPARE(PartitionTable::espGuid().toHex(), QByteArray("28732ac11ff8d211ba4b00a0c93ec93b"));
  QCOMPARE(PartitionTable::basicDataGuid().toHex(), QByteArray("a2a0d0ebe5b9334487c068b6b72699c7"));
  QCOMPARE(PartitionTable::linuxFilesystemGuid().toHex(), QByteArray("af3dc60f838472478e793d69d8477de4"));
  QCOMPARE(PartitionTable::biosBootGuid().toHex(), QByteArray("4861682149646f6e744e656564454649"));

  for (const QByteArray &guid : {PartitionTable::espGuid(), PartitionTable::basicDataGuid(),
                                 PartitionTable::linuxFilesystemGuid(), PartitionTable::biosBootGuid()}) {
    QCOMPARE(guid.size(), 16);          // неверная длина ломает размер записи GPT
  }

  QCOMPARE(PartitionTable::fromString(QStringLiteral("c12a7328-f81f-11d2-ba4b-00a0c93ec93b")),
           PartitionTable::espGuid());
  QCOMPARE(PartitionTable::uuidV4().size(), 16);
  //--- GUID из текста должен совпадать с константой, а не быть перевёрнут байтами ---
  for (const QString &text : {QStringLiteral("c12a7328-f81f-11d2-ba4b-00a0c93ec93b"),
                              QStringLiteral("ebd0a0a2-b9e5-4433-87c0-68b6b72699c7"),
                              QStringLiteral("0fc63daf-8483-4772-8e79-3d69d8477de4"),
                              QStringLiteral("21686148-6449-6e6f-744e-656564454649")}) {
    const QByteArray network = QUuid(text).toRfc4122();
    const QByteArray mixed = PartitionTable::fromString(text);
    QCOMPARE(mixed.size(), 16);
    QCOMPARE(mixed.mid(8, 8), network.mid(8, 8));                      // хвост не переворачивается
    QCOMPARE(mixed.mid(3, 1) + mixed.mid(2, 1) + mixed.mid(1, 1) + mixed.mid(0, 1), network.mid(0, 4));
    QCOMPARE(mixed.mid(5, 1) + mixed.mid(4, 1), network.mid(4, 2));
    QCOMPARE(mixed.mid(7, 1) + mixed.mid(6, 1), network.mid(6, 2));
  }
  QCOMPARE(PartitionTable::fromString(QStringLiteral("не-туф")), QByteArray());
}

void TestIsoMode::crc32WithZeroedFieldMasksOnlyField()
{
  QByteArray data("abcdefgh");
  data[2] = char(0xAB);
  data[3] = char(0xCD);

  const quint32 masked = crc32WithZeroedField(data, 2, 2);
  QCOMPARE(masked, crc32(QByteArray("ab\0\0efgh", 8)));
}

//--- GPT ---

void TestIsoMode::gptHasProtectiveMbrAndValidCrc()
{
  const quint64 sectors = 64 * 1024 * 1024 / 512;
  const QByteArray image = PartitionTable::buildGpt({}, sectors, QByteArray::fromHex("00112233445566778899aabbccddeeff"));

  QCOMPARE(image.size(), int(34 * 512));
  QCOMPARE(quint8(image[450]), 0xEE);                       // тип защитной записи
  QCOMPARE(quint8(image[454]), 1);                         // начало с LBA 1
  QCOMPARE(quint8(image[510]), 0x55);
  QCOMPARE(quint8(image[511]), 0xAA);
  QCOMPARE(image.mid(512, 8), QByteArrayLiteral("EFI PART"));

  quint64 parsedSectors = 0;
  QVector<GptPartition> parts;
  QString error;
  QVERIFY2(PartitionTable::parseGpt(image, &parsedSectors, &parts, &error),
           qPrintable(QStringLiteral("parseGpt: %1").arg(error)));
  QCOMPARE(parsedSectors, sectors);
  QVERIFY(parts.isEmpty());
}

void TestIsoMode::gptRoundTripKeepsPartitions()
{
  const quint64 sectors = 8ull * 1024 * 1024 * 1024 / 512;

  GptPartition esp;
  esp.typeGuid = PartitionTable::espGuid();
  esp.uniqueGuid = PartitionTable::fromString(QStringLiteral("11111111-2222-3333-4444-555555555555"));
  esp.firstLba = 34;
  esp.lastLba = 34 + 1024 * 1024 - 1;
  esp.name = QStringLiteral("ESP");

  GptPartition data;
  data.typeGuid = PartitionTable::basicDataGuid();
  data.uniqueGuid = PartitionTable::fromString(QStringLiteral("66666666-7777-8888-9999-aaaaaaaaaaaa"));
  data.firstLba = esp.lastLba + 1;
  data.lastLba = sectors - 34;
  data.name = QStringLiteral("Основной раздел");

  const QByteArray image = PartitionTable::buildGpt({esp, data}, sectors);

  quint64 parsedSectors = 0;
  QVector<GptPartition> parts;
  QString error;
  QVERIFY2(PartitionTable::parseGpt(image, &parsedSectors, &parts, &error), qPrintable(error));

  QCOMPARE(parts.size(), 2);
  QCOMPARE(parts.at(0).typeGuid, PartitionTable::espGuid());
  QCOMPARE(parts.at(0).uniqueGuid, esp.uniqueGuid);
  QCOMPARE(parts.at(0).firstLba, esp.firstLba);
  QCOMPARE(parts.at(0).lastLba, esp.lastLba);
  QCOMPARE(parts.at(0).name, QStringLiteral("ESP"));
  QCOMPARE(parts.at(0).sectors(), esp.sectors());

  QCOMPARE(parts.at(1).firstLba, data.firstLba);
  QCOMPARE(parts.at(1).lastLba, data.lastLba);
  QCOMPARE(parts.at(1).name, QStringLiteral("Основной раздел"));
  QCOMPARE(parts.at(1).typeGuid, PartitionTable::basicDataGuid());
}

void TestIsoMode::gptCrcBreaksOnSingleBit()
{
  const quint64 sectors = 1024 * 1024 / 512;
  QByteArray image = PartitionTable::buildGpt({}, sectors);

  QByteArray broken = image;
  broken[2 * 512 + 40] = char(quint8(broken[2 * 512 + 40]) ^ 0x01);
  QString error;
  QVERIFY(!PartitionTable::parseGpt(broken, nullptr, nullptr, &error));
  QVERIFY(error.contains(QStringLiteral("CRC"), Qt::CaseInsensitive));

  QByteArray headerBroken = image;
  headerBroken[512 + 12] = char(quint8(headerBroken[512 + 12]) ^ 0xFF);
  QVERIFY(!PartitionTable::parseGpt(headerBroken, nullptr, nullptr, &error));
}

void TestIsoMode::mbrActivePartitionAndTypes()
{
  MbrPartition esp;
  esp.bootable = true;
  esp.type = PartitionTable::mbrTypeFor(FileSystemKind::Fat32);
  esp.firstLba = 2048;
  esp.sectors = 1024 * 1024;

  MbrPartition main;
  main.type = PartitionTable::mbrTypeFor(FileSystemKind::Ntfs);
  main.firstLba = esp.firstLba + esp.sectors + 2048;
  main.sectors = 4ull * 1024 * 1024;

  const QByteArray mbr = PartitionTable::buildMbr({esp, main}, false);
  QCOMPARE(mbr.size(), 512);
  QCOMPARE(quint8(mbr[446]), 0x80);                    // активный
  QCOMPARE(quint8(mbr[450]), 0x0B);                    // FAT32 LBA
  QCOMPARE(quint8(mbr[466]), 0x07);                    // тип второго раздела
  QCOMPARE(quint8(mbr[510]), 0x55);
  QCOMPARE(quint8(mbr[511]), 0xAA);

  const QString description = PartitionTable::describe({esp, main});
  QVERIFY(description.contains(QStringLiteral("partition 1")));
}

//--- ISO9660 ---

void TestIsoMode::isoInspectReadsPvd()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  const QString path = dir.filePath(QStringLiteral("test.iso"));
  IsoImageBuilder::write(path, IsoImageBuilder::Options{
                                 .volumeLabel = QStringLiteral("LUF TEST"),
                                 .volumeSpaceSectors = 6000,
                                 .files = {QStringLiteral("efi/BOOT/BOOTX64.EFI"),
                                           QStringLiteral("readme.txt")},
                             });

  QString error;
  const IsoImageInfo info = IsoImage::inspect(path, &error);
  QVERIFY2(info.valid, qPrintable(error));

  QCOMPARE(info.logicalBlockSize, 2048u);
  QCOMPARE(info.volumeSpaceSize, 6000u);
  QCOMPARE(info.contentSize, 6000ull * 2048);
  QCOMPARE(info.volumeLabel, QStringLiteral("LUF TEST"));
  QVERIFY(!info.bootable);
  QVERIFY(!info.hybrid);
  QVERIFY(IsoImage::looksLikeIso(path));
}

void TestIsoMode::isoInspectDetectsElTorito()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  const QString path = dir.filePath(QStringLiteral("boot.iso"));
  IsoImageBuilder::write(path, IsoImageBuilder::Options{
                                 .volumeLabel = QStringLiteral("BOOT"),
                                 .volumeSpaceSectors = 8000,
                                 .elTorito = true,
                                 .hybrid = true,
                                 .files = {QStringLiteral("boot/grub/grub.cfg")},
                             });

  QString error;
  const IsoImageInfo info = IsoImage::inspect(path, &error);
  QVERIFY2(info.valid, qPrintable(error));
  QVERIFY(info.hasElTorito);
  QVERIFY(info.bootable);
  QCOMPARE(info.elToritoPlatform, 0xEF);      // x86-64 EFI
  QVERIFY(info.hybrid);
  QVERIFY(info.bootCatalogLba > 0);
}

void TestIsoMode::isoInspectDetectsHybridMbr()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  const QString path = dir.filePath(QStringLiteral("hybrid.iso"));
  IsoImageBuilder::write(path, IsoImageBuilder::Options{
                                 .volumeLabel = QStringLiteral("HYB"),
                                 .volumeSpaceSectors = 4000,
                                 .hybrid = true,
                             });

  QString error;
  const IsoImageInfo info = IsoImage::inspect(path, &error);
  QVERIFY(info.valid);
  QVERIFY(info.hybrid);
  QVERIFY(!info.bootable);

  QString mbrError;
  const QByteArray mbr = PartitionTable::hybridMbrFrom(path, &mbrError);
  QCOMPARE(mbr.size(), 512);
  QVERIFY(mbrError.isEmpty());
}

void TestIsoMode::isoInspectRejectsGarbage()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  const QString path = dir.filePath(QStringLiteral("garbage.img"));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.resize(64 * 1024);
  file.write(QByteArray(64 * 1024, 'Z'));
  file.close();

  QString error;
  const IsoImageInfo info = IsoImage::inspect(path, &error);
  QVERIFY(!info.valid);
  QVERIFY(!error.isEmpty());
  QVERIFY(!IsoImage::looksLikeIso(path));

  QVERIFY(!IsoImage::inspect(dir.filePath(QStringLiteral("нет-такого.iso")), &error).valid);
}

void TestIsoMode::isoContentBytesUsesSmallerOfTwo()
{
  IsoImageInfo info;
  info.valid = true;
  info.logicalBlockSize = 2048;
  info.volumeSpaceSize = 1000;
  info.contentSize = 1000 * 2048;

  info.fileSize = info.contentSize / 2;
  QCOMPARE(IsoImage::contentBytes(info), info.fileSize);

  info.fileSize = info.contentSize * 3;
  QCOMPARE(IsoImage::contentBytes(info), info.contentSize);
}

void TestIsoMode::isoExtractorRejectsUnsafePaths()
{
  QVERIFY(IsoExtractor::isSafeEntryPath(QStringLiteral("efi/BOOT/BOOTX64.EFI")));
  QVERIFY(IsoExtractor::isSafeEntryPath(QStringLiteral("install.img")));
  QVERIFY(!IsoExtractor::isSafeEntryPath(QStringLiteral("/etc/passwd")));
  QVERIFY(!IsoExtractor::isSafeEntryPath(QStringLiteral("../escape.txt")));
  QVERIFY(!IsoExtractor::isSafeEntryPath(QStringLiteral("a/../../b")));
  QVERIFY(!IsoExtractor::isSafeEntryPath(QStringLiteral("C:/windows")));
  QVERIFY(!IsoExtractor::isSafeEntryPath(QString()));
}

void TestIsoMode::isoExtractorUnpacksNestedDirectories()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("nested.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                      .volumeLabel = QStringLiteral("NEST"),
                                      .volumeSpaceSectors = 200,
                                      .files = {QStringLiteral("README.TXT"),
                                                QStringLiteral("EFI/BOOT/BOOTX64.EFI"),
                                                QStringLiteral("EFI/TOOLS/SHELL.EFI")},
                                  }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  QStringList log;
  const IsoExtractor::Result result =
      IsoExtractor::extract(image, target, [&log](const QString &line) { log.append(line); });
  QVERIFY2(result.ok, qPrintable(result.error));
  QCOMPARE(result.usedProgram, QStringLiteral("libarchive"));
  QCOMPARE(result.files, quint64(3));
  QCOMPARE(result.bytes, quint64(3 * 2048));

  QVERIFY(QFileInfo::exists(target + QStringLiteral("/README.TXT")));
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/EFI/BOOT/BOOTX64.EFI")));
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/EFI/TOOLS/SHELL.EFI")));
  QCOMPARE(QFileInfo(target + QStringLiteral("/EFI/BOOT/BOOTX64.EFI")).size(), qint64(2048));
}

void TestIsoMode::isoExtractorFiltersByPrefix()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("esp.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                      .volumeLabel = QStringLiteral("ESP"),
                                      .volumeSpaceSectors = 200,
                                      .files = {QStringLiteral("README.TXT"),
                                                QStringLiteral("EFI/BOOT/BOOTX64.EFI")},
                                  }));

  const QString target = dir.filePath(QStringLiteral("esp-out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  const IsoExtractor::Result result =
      IsoExtractor::extract(image, target, {}, QStringLiteral("EFI"));
  QVERIFY2(result.ok, qPrintable(result.error));
  QCOMPARE(result.files, quint64(1));
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/EFI/BOOT/BOOTX64.EFI")));
  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/README.TXT")));
}

//--- Форматирование ---

void TestIsoMode::formatCommandsMatchFileSystem()
{
  FilesystemFormatter::Request request;
  request.devicePath = QStringLiteral("/dev/sdb1");
  request.label = QStringLiteral("LUF");

  request.kind = FileSystemKind::Fat32;
  request.clusterSize = 4096;
  FormatCommand fat = FilesystemFormatter::buildCommand(request);
  QVERIFY(fat.ok());
  QCOMPARE(fat.program, QStringLiteral("mkfs.vfat"));
  QVERIFY(fat.arguments.contains(QStringLiteral("-F")));
  QVERIFY(fat.arguments.contains(QStringLiteral("32")));
  QVERIFY(fat.arguments.contains(QStringLiteral("8")));      // 4096 байт кластера = 8 секторов
  QVERIFY(fat.arguments.last() == request.devicePath);

  request.kind = FileSystemKind::Ntfs;
  request.clusterSize = 4096;
  FormatCommand ntfs = FilesystemFormatter::buildCommand(request);
  QVERIFY(ntfs.ok());
  QCOMPARE(ntfs.program, QStringLiteral("mkfs.ntfs"));
  QVERIFY(ntfs.arguments.contains(QStringLiteral("-Q")));

  request.kind = FileSystemKind::Exfat;
  request.clusterSize = 32768;
  FormatCommand exfat = FilesystemFormatter::buildCommand(request);
  QVERIFY(exfat.ok());
  QCOMPARE(exfat.program, QStringLiteral("mkfs.exfat"));
  QVERIFY(exfat.arguments.contains(QStringLiteral("32768")));

  request.kind = FileSystemKind::Ext4;
  request.clusterSize = 4096;
  FormatCommand ext4 = FilesystemFormatter::buildCommand(request);
  QVERIFY(ext4.ok());
  QCOMPARE(ext4.program, QStringLiteral("mkfs.ext4"));
  QVERIFY(ext4.arguments.contains(QStringLiteral("4096")));
}

void TestIsoMode::clusterValidationPerFileSystem()
{
  FilesystemFormatter::Request request;
  request.devicePath = QStringLiteral("/dev/sdb1");

  request.kind = FileSystemKind::Fat32;
  request.clusterSize = 3000;   // не степень двойки
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  request.clusterSize = 65536; // вне диапазона FAT32
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  request.clusterSize = 32768;
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.kind = FileSystemKind::Ext4;
  request.clusterSize = 512;   // меньше минимального блока ext4
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  request.clusterSize = 1024;
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.kind = FileSystemKind::Exfat;
  request.clusterSize = 2048;  // меньше минимального кластера exFAT
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  request.clusterSize = 4096;
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.kind = FileSystemKind::Ntfs;
  request.clusterSize = 65536;
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.devicePath = QStringLiteral("sdb1");   // путь должен быть в /dev
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  //--- Существование раздела проверяется при запуске, а не при сборке команды ---
  request.devicePath = QStringLiteral("/dev/lufsus-нет-такого");
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());
  const FilesystemFormatter::Result missing = FilesystemFormatter::run(request);
  QVERIFY(!missing.ok);
  QVERIFY(missing.error.contains(QStringLiteral("not found")));
}

void TestIsoMode::suggestedClusterGrowsWithSize()
{
  const quint32 small = FilesystemFormatter::suggestedClusterSize(FileSystemKind::Fat32, 64ull * 1024 * 1024);
  const quint32 big = FilesystemFormatter::suggestedClusterSize(FileSystemKind::Fat32, 32ull * 1024 * 1024 * 1024);
  QVERIFY(big >= small);
  QVERIFY(big <= FilesystemFormatter::maxClusterSize(FileSystemKind::Fat32));
  QVERIFY(small >= FilesystemFormatter::minClusterSize(FileSystemKind::Fat32));
}

//--- Планирование разметки ---

void TestIsoMode::isoContentBytesFitPlan()
{
  const quint64 isoBytes = 4ull * 1024 * 1024 * 1024;
  const quint64 diskBytes = 16ull * 1024 * 1024 * 1024;

  const quint64 needed = IsoLayoutPlanner::contentPartitionBytes(isoBytes, diskBytes);

  QVERIFY(needed > isoBytes);              // запас под структуры ФС
  QVERIFY(needed <= diskBytes * 95 / 100); // хвост носителя не забираем
}

void TestIsoMode::planUefiCreatesEspAndMain()
{
  const IsoLayout layout =
      IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Ntfs, 4096,
                             16ull * 1024 * 1024 * 1024, 5ull * 1024 * 1024 * 1024, true, true);

  QVERIFY(layout.ok());
  QCOMPARE(layout.partitions.size(), 2);
  QCOMPARE(layout.partitions.at(0).name, QStringLiteral("ESP"));
  QCOMPARE(layout.partitions.at(0).kind, FileSystemKind::Fat32);
  QVERIFY(layout.partitions.at(0).isEsp);
  QVERIFY(layout.partitions.at(0).bootable);
  QCOMPARE(layout.partitions.at(0).sizeBytes, IsoLayoutPlanner::kEspBytes);

  const PlannedPartition &main = layout.partitions.at(1);
  QCOMPARE(main.kind, FileSystemKind::Ntfs);
  QVERIFY(!main.isEsp);
  QVERIFY(main.firstLba >= IsoLayoutPlanner::kAlignment / 512);
  QVERIFY(main.offsetBytes >= IsoLayoutPlanner::kAlignment);
  QVERIFY(main.offsetBytes % IsoLayoutPlanner::kAlignment == 0);
  QVERIFY(layout.usedBytes() < 16ull * 1024 * 1024 * 1024);
  QVERIFY(layout.describe().contains(QStringLiteral("ESP")));
}

void TestIsoMode::planBiosWithoutHybridWarns()
{
  const IsoLayout bootable =
      IsoLayoutPlanner::plan(PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Ntfs, 4096,
                             16ull * 1024 * 1024 * 1024, 4ull * 1024 * 1024 * 1024, true, false);
  QCOMPARE(bootable.partitions.size(), 1);
  QVERIFY(bootable.partitions.at(0).bootable);
  QVERIFY(!bootable.biosBootGuaranteed);
  QVERIFY(!bootable.warnings.isEmpty());

  const IsoLayout notBootable =
      IsoLayoutPlanner::plan(PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 4096,
                             16ull * 1024 * 1024 * 1024, 4ull * 1024 * 1024 * 1024, false, false);
  QVERIFY(!notBootable.biosBootGuaranteed);
  QVERIFY(!notBootable.warnings.join(QStringLiteral(" ")).isEmpty());

  const IsoLayout hybrid =
      IsoLayoutPlanner::plan(PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Ntfs, 4096,
                             16ull * 1024 * 1024 * 1024, 4ull * 1024 * 1024 * 1024, true, true);
  QVERIFY(hybrid.biosBootGuaranteed);
  QVERIFY(hybrid.warnings.isEmpty());
}

void TestIsoMode::planRejectsTinyDisk()
{
  const IsoLayout layout =
      IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Fat32, 4096,
                             512ull * 1024, 400ull * 1024 * 1024, false, false);
  QVERIFY(!layout.ok() || !layout.warnings.isEmpty());
}

void TestIsoMode::planExt4WarnsAboutWindows()
{
  const IsoLayout layout =
      IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Ext4, 4096,
                             8ull * 1024 * 1024 * 1024, 2ull * 1024 * 1024 * 1024, false, false);
  QVERIFY(layout.ok());
  QVERIFY(layout.warnings.join(QStringLiteral(" ")).contains(QStringLiteral("ext4")));
}

void TestIsoMode::partitionPathUsesPForNvme()
{
  QString error;
  QCOMPARE(IsoWriter::partitionPath(QStringLiteral("/dev/sdb"), 1, &error), QStringLiteral("/dev/sdb1"));
  QCOMPARE(IsoWriter::partitionPath(QStringLiteral("/dev/nvme0n1"), 2, &error), QStringLiteral("/dev/nvme0n1p2"));
  QCOMPARE(IsoWriter::partitionPath(QStringLiteral("/dev/mmcblk0"), 1, &error), QStringLiteral("/dev/mmcblk0p1"));
  QVERIFY(IsoWriter::partitionPath(QStringLiteral("sdb"), 1, &error).isEmpty());
  QVERIFY(IsoWriter::partitionPath(QStringLiteral("/dev/sdb"), 0, &error).isEmpty());
  QVERIFY(IsoWriter::partitionPath(QStringLiteral("/dev/sdb"), 5, &error).isEmpty());
}

void TestIsoMode::tablesRoundTripForBothSchemes()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("t.iso"));
  IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                    .volumeLabel = QStringLiteral("T"),
                                    .volumeSpaceSectors = 4000,
                                    .elTorito = true,
                                    .hybrid = true,
                                });

  const IsoLayout mbr = IsoLayoutPlanner::plan(PartitionScheme::Mbr, TargetSystem::Bios,
                                                FileSystemKind::Ntfs, 4096,
                                                16ull * 1024 * 1024 * 1024, 4ull * 1024 * 1024 * 1024,
                                                true, true);
  QString error;
  const IsoWriter::TableSet mbrTables = IsoWriter::buildTables(mbr, image, &error);
  const QByteArray mbrTable = mbrTables.primary;
  QCOMPARE(mbrTable.size(), 512);
  QCOMPARE(quint8(mbrTable[446]), 0x80);        // активный раздел
  QCOMPARE(quint8(mbrTable[450]), 0x07);        // NTFS/exFAT
  QVERIFY(mbrTables.backup.isEmpty());         // у MBR резервной копии нет
  QVERIFY(error.isEmpty());
  QVERIFY(mbrTable.left(440) != QByteArray(440, '\0'));  // код загрузчика из образа

  const IsoLayout gpt = IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi,
                                               FileSystemKind::Ntfs, 4096,
                                               16ull * 1024 * 1024 * 1024, 4ull * 1024 * 1024 * 1024,
                                               true, true);
  const IsoWriter::TableSet gptTables = IsoWriter::buildTables(gpt, image, &error);
  const QByteArray gptTable = gptTables.primary;
  QCOMPARE(gptTable.size(), int(34 * 512));
  QVERIFY2(PartitionTable::parseGpt(gptTable, nullptr, nullptr, &error), qPrintable(error));
  QVERIFY(PartitionTable::parseGpt(gptTable, nullptr, nullptr, nullptr));

  //--- Резервная копия GPT лежит в конце носителя и описывает те же разделы ---
  QCOMPARE(gptTables.backup.size(), int(33 * 512));
  QCOMPARE(gptTables.backupOffset, (gpt.diskSectors - 33) * quint64(GptLayout::kSectorSize));
  QVERIFY2(PartitionTable::parseGptBackup(gptTables.backup, gpt.diskSectors, nullptr, &error),
           qPrintable(error));

  QVector<GptPartition> primaryParts;
  quint64 primarySectors = 0;
  QVERIFY(PartitionTable::parseGpt(gptTable, &primarySectors, &primaryParts, nullptr));
  QCOMPARE(primarySectors, quint64(gpt.diskSectors));

  QVector<GptPartition> backupParts;
  QVERIFY(PartitionTable::parseGptBackup(gptTables.backup, gpt.diskSectors, &backupParts, nullptr));
  QCOMPARE(backupParts.size(), primaryParts.size());
  for (int i = 0; i < primaryParts.size(); ++i) {
    QCOMPARE(backupParts.at(i).typeGuid, primaryParts.at(i).typeGuid);
    QCOMPARE(backupParts.at(i).uniqueGuid, primaryParts.at(i).uniqueGuid);
    QCOMPARE(backupParts.at(i).firstLba, primaryParts.at(i).firstLba);
    QCOMPARE(backupParts.at(i).lastLba, primaryParts.at(i).lastLba);
  }
}

QTEST_MAIN(TestIsoMode)
#include "tst_isomode.moc"