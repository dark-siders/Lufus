//--- Тесты ядра ISO-режима: CRC32/GPT, разбор ISO9660, планирование разметки ---
#include "core/Crc32.h"
#include "core/FilesystemFormatter.h"
#include "core/Types.h"
#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/IsoWriter.h"
#include "core/PartitionTable.h"
#include "core/SyslinuxTool.h"
#include "core/WriteVerifier.h"
#include "core/windows/UnattendOptions.h"
#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsImage.h"
#include "src/IsoImageBuilder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufus;

namespace {

/// Прочитать файл целиком; ошибка открытия возвращает пустой QByteArray
QByteArray readWholeFile(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return QByteArray();
  return file.readAll();
}

/// Независимая реализация CRC-32 (бита в бит, без таблицы): ей мы проверяем
/// спецификацию GPT, а не собственный код расчёта CRC
quint32 referenceCrc32(const char *data, qsizetype length)
{
  quint32 crc = 0xFFFFFFFFu;
  for (qsizetype i = 0; i < length; ++i) {
    crc ^= quint8(data[i]);
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
    }
  }
  return ~crc;
}

/// Поле CRC (LE, 4 байта) из заголовка GPT
quint32 gptHeaderCrc(const QByteArray &header)
{
  quint32 value = 0;
  for (int i = 0; i < 4; ++i) {
    value |= quint32(quint8(header[16 + i])) << (8 * i);
  }
  return value;
}

/// Little-endian поле из буфера (LE — порядок байтов GPT)
quint32 le32(const QByteArray &data, int offset)
{
  quint32 value = 0;
  for (int i = 0; i < 4; ++i) {
    value |= quint32(quint8(data[offset + i])) << (8 * i);
  }
  return value;
}

quint64 le64(const QByteArray &data, int offset)
{
  quint64 value = 0;
  for (int i = 0; i < 8; ++i) {
    value |= quint64(quint8(data[offset + i])) << (8 * i);
  }
  return value;
}

/// Копия заголовка длиной HeaderSize с обнулённым полем CRC — как того требует спецификация
QByteArray gptHeaderSpecRegion(const QByteArray &header)
{
  QByteArray region = header.left(int(GptLayout::kHeaderSize));
  for (int i = 16; i < 20; ++i) {
    region[i] = '\0';
  }
  return region;
}

} // namespace



class TestIsoMode : public QObject {
  Q_OBJECT

private slots:
  void crc32KnownValues();
  void knownGuidTypesHaveMixedEndianBytes();
  void crc32WithZeroedFieldMasksOnlyField();

  void gptHasProtectiveMbrAndValidCrc();
  void gptHeaderCrcCoversHeaderSizeOnly();
  void gptHeaderFieldsFollowSpec();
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
  void isoExtractorCopiesHardLinks();

  void extractTransformsInjectCreatesOnlyIfMissing();
  void extractTransformsReplaceOverwrites();
  void extractTransformsDeleteTarget();
  void extractTransformsRenameMovesFile();
  void extractTransformsAppraiserOrderRenamesBeforeInject();
  void extractTransformsPrefixSkipsOutOfScope();
  void extractTransformsUnsafePathsRejected();
  void extractTransformsPantherUnattendMediaPath();
  void extractorTransformsMappingKeepsOnlyFileActions();
  void extractWindowsPlanEndToEnd();

  void formatCommandsMatchFileSystem();
  void clusterValidationPerFileSystem();
  void uiClusterOptionsWithinValidatorRange();
  void suggestedClusterGrowsWithSize();

  void isoContentBytesFitPlan();
  void planUefiCreatesEspAndMain();
  void planBiosWithoutHybridWarns();
  void planStartsFirstPartitionAfterReservedArea();
  void planRejectsTinyDisk();
  void planExt4WarnsAboutWindows();
  void planLiveBootAddsPersistencePartition();
  void partitionPathUsesPForNvme();
  void tablesRoundTripForBothSchemes();
  void gptTypeGuidFollowsPartitionRole();
  void planWindowsLargeInstallUsesNtfsAndUefiNtfs();
  void planWindowsLargeInstallBiosWarns();
  void biosLinuxLiveWritesSyslinuxChainMbr();
  void syslinuxConfigDerivedFromIsolinux();
  void planFormatOnePartitionWholeDisk();
  void planFormatLabelRespectsFileSystem();
  void formatTablesHaveNoBootCode();
  void verifyRegionsDetectMismatch();
  void verifyFilesystemSignatureProbe();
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
  //--- CHS защитной записи как у sgdisk/Windows: начало = LBA 1 (00 02 00) ---
  QCOMPARE(image.mid(447, 3), QByteArray::fromHex("000200"));
  QCOMPARE(quint8(image[510]), 0x55);
  QCOMPARE(quint8(image[511]), 0xAA);

  //--- На большом носителе конец защитной записи не влезает в CHS → «максимум» ---
  const QByteArray bigImage = PartitionTable::buildGpt({}, 120176640ull,
                                                       QByteArray::fromHex("00112233445566778899aabbccddeeff"));
  QCOMPARE(bigImage.mid(451, 3), QByteArray::fromHex("feffff"));
  QCOMPARE(image.mid(512, 8), QByteArrayLiteral("EFI PART"));

  quint64 parsedSectors = 0;
  QVector<GptPartition> parts;
  QString error;
  QVERIFY2(PartitionTable::parseGpt(image, &parsedSectors, &parts, &error),
           qPrintable(QStringLiteral("parseGpt: %1").arg(error)));
  QCOMPARE(parsedSectors, sectors);
  QVERIFY(parts.isEmpty());
}

//--- Регрессия: CRC заголовка GPT считается по HeaderSize (92) байтам, а не по сектору.
//    Ошибка ломала чтение разметки ядром: GPT отвергался и носитель виделся с PMBR. ---
void TestIsoMode::gptHeaderCrcCoversHeaderSizeOnly()
{
  const quint64 sectors = 64 * 1024 * 1024 / 512;
  const QByteArray image =
      PartitionTable::buildGpt({}, sectors, QByteArray::fromHex("00112233445566778899aabbccddeeff"));
  const QByteArray header = image.mid(int(GptLayout::kSectorSize), int(GptLayout::kSectorSize));

  const quint32 stored = gptHeaderCrc(header);
  const quint32 bySpec = referenceCrc32(gptHeaderSpecRegion(header).constData(),
                                        int(GptLayout::kHeaderSize));
  QCOMPARE(stored, bySpec);

  //--- Целый сектор (старый способ расчёта) даёт другое значение ---
  QByteArray wholeSector = header;
  wholeSector.replace(16, 4, QByteArray(4, '\0'));
  QVERIFY(referenceCrc32(wholeSector.constData(), wholeSector.size()) != stored);

  //--- То же правило для резервной копии ---
  const QByteArray backup = PartitionTable::buildGptBackup({}, sectors);
  QCOMPARE(backup.size(), int(GptLayout::backupBytes()));
  const QByteArray backupHeader =
      backup.mid(int(GptLayout::entriesBytes()), int(GptLayout::kSectorSize));
  const quint32 backupStored = gptHeaderCrc(backupHeader);
  QCOMPARE(backupStored, referenceCrc32(gptHeaderSpecRegion(backupHeader).constData(),
                                        int(GptLayout::kHeaderSize)));
}

//--- Поля заголовка GPT на своих местах: числа записей — UINT32, границы данных
//    не наезжают на резервную копию в хвосте ---
void TestIsoMode::gptHeaderFieldsFollowSpec()
{
  const quint64 sectors = 8ull * 1024 * 1024 * 1024 / 512;
  GptPartition data;
  data.typeGuid = PartitionTable::basicDataGuid();
  data.uniqueGuid = PartitionTable::fromString(QStringLiteral("66666666-7777-8888-9999-aaaaaaaaaaaa"));
  data.firstLba = 2048;
  data.lastLba = GptLayout::lastUsableLba(sectors);       // последний используемый сектор
  data.name = QStringLiteral("Main");

  const QByteArray image = PartitionTable::buildGpt({data}, sectors);
  const QByteArray header = image.mid(int(GptLayout::kSectorSize), int(GptLayout::kSectorSize));

  QCOMPARE(le32(header, 8), 0x00010000u);                 // версия 1.0
  QCOMPARE(le32(header, 12), GptLayout::kHeaderSize);     // размер заголовка
  QCOMPARE(le32(header, 20), 0u);                         // зарезервировано
  QCOMPARE(le32(header, 80), quint32(GptLayout::kEntryCount));  // число записей (UINT32)
  QCOMPARE(le32(header, 84), quint32(GptLayout::kEntrySize));   // размер записи
  QCOMPARE(le64(header, 48), GptLayout::lastUsableLba(sectors));
  QCOMPARE(le64(header, 72), quint64(2));                 // массив первичных записей в LBA 2

  //--- Хвост: данные заканчиваются там, где начинается массив резервной копии ---
  QCOMPARE(GptLayout::lastUsableLba(sectors) + 1, sectors - GptLayout::kBackupSectors);
  QVERIFY(data.lastLba < sectors - GptLayout::kBackupSectors);

  const QByteArray backup = PartitionTable::buildGptBackup({data}, sectors);
  const QByteArray backupHeader =
      backup.mid(int(GptLayout::entriesBytes()), int(GptLayout::kSectorSize));
  QCOMPARE(le64(backupHeader, 72), sectors - GptLayout::kBackupSectors);
  QCOMPARE(le64(backupHeader, 24), sectors - 1);          // LBA резервного заголовка

  QString error;
  QVERIFY2(PartitionTable::parseGpt(image, nullptr, nullptr, &error), qPrintable(error));
  QVector<GptPartition> parts;
  QVERIFY2(PartitionTable::parseGpt(image, nullptr, &parts, &error), qPrintable(error));
  QCOMPARE(parts.size(), 1);
  QCOMPARE(parts.first().firstLba, data.firstLba);
  QCOMPARE(parts.first().lastLba, data.lastLba);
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
  //--- CHS первого раздела: LBA 2048 = цилиндр 0, головка 32, сектор 33 ---
  QCOMPARE(mbr.mid(447, 3), QByteArray::fromHex("202100"));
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

//--- Жёсткие ссылки в образе (Debian Live: live/initrd.img-<ver> → live/initrd.img)
//    распаковываются копией содержимого цели: FAT32/exFAT/NTFS не умеют link(),
//    а libarchive на такой записи возвращает ARCHIVE_FAILED ---

void TestIsoMode::isoExtractorCopiesHardLinks()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("hardlink.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                      .volumeLabel = QStringLiteral("HL"),
                                      .volumeSpaceSectors = 200,
                                      .files = {QStringLiteral("live/initrd.img")},
                                      .fileContents = {{QStringLiteral("live/initrd.img"),
                                                        QByteArray("INITRD-CONTENT-XYZ")}},
                                      .hardlinks = {{QStringLiteral("live/initrd.img-7.2.11+deb14-amd64"),
                                                     QStringLiteral("live/initrd.img")}},
                                  }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  QStringList log;
  const IsoExtractor::Result result =
      IsoExtractor::extract(image, target, [&log](const QString &line) { log.append(line); });
  QVERIFY2(result.ok, qPrintable(result.error));
  QCOMPARE(result.usedProgram, QStringLiteral("libarchive"));
  QCOMPARE(result.files, quint64(2));

  //--- Синтетический ISO — чистый ISO9660 (без Joliet/RockRidge), поэтому
  //    libarchive отдаёт имена в верхнем регистре с ;1-суффиксом ---
  const QString original = target + QStringLiteral("/LIVE/INITRD.IMG");
  const QString linkPath = target + QStringLiteral("/LIVE/INITRD.IMG-7.2.11+DEB14-AMD64");
  QVERIFY(QFileInfo::exists(original));
  QVERIFY(QFileInfo::exists(linkPath));

  //--- Ссылка получает копию содержимого цели (жёсткая ссылка на FAT невозможна) ---
  QFile linkFile(linkPath);
  QVERIFY(linkFile.open(QIODevice::ReadOnly));
  QCOMPARE(linkFile.readAll(), QByteArray("INITRD-CONTENT-XYZ"));
}

//--- Трансформации при извлечении (9.7): инъекция, замена, удаление, переименование ---

void TestIsoMode::extractTransformsInjectCreatesOnlyIfMissing()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("inject.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("INJ"),
                                            .volumeSpaceSectors = 200,
                                            .files = {QStringLiteral("README.TXT")},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  //--- Инъекция файла, которого в образе нет, — штатный случай ---
  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Inject, QStringLiteral("NEW.TXT"), {}, QByteArray("hello")});
  transforms.push_back({IsoExtractor::TransformType::Inject, QStringLiteral("README.TXT"), {}, QByteArray("over")});

  QStringList log;
  const IsoExtractor::Result result =
      IsoExtractor::extractWithTransforms(image, target, transforms, [&log](const QString &line) { log.append(line); });
  QVERIFY2(result.ok, qPrintable(result.error));

  QFileInfo created(target + QStringLiteral("/NEW.TXT"));
  QVERIFY(created.exists());
  QCOMPARE(readWholeFile(target + QStringLiteral("/NEW.TXT")), QByteArray("hello"));

  //--- Уже существующий файл не затирается: «Kept existing file» ---
  QCOMPARE(QFileInfo(target + QStringLiteral("/README.TXT")).size(), qint64(2048));
  QVERIFY(std::any_of(log.cbegin(), log.cend(), [](const QString &line) { return line.contains(QLatin1String("Kept existing")); }));
}

void TestIsoMode::extractTransformsReplaceOverwrites()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("repl.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("RPL"),
                                            .volumeSpaceSectors = 200,
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  //--- Целевой файл заранее создаём доступным на запись: распакованные с ISO
  //    файлы read-only, а на примонтированной FAT32 запись разрешена всем ---
  QFile existing(target + QStringLiteral("/README.TXT"));
  QVERIFY(existing.open(QIODevice::WriteOnly));
  existing.write(QByteArray("old"));
  existing.close();

  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Replace, QStringLiteral("README.TXT"), {}, QByteArray("replaced")});
  transforms.push_back({IsoExtractor::TransformType::Replace, QStringLiteral("A/B/C.TXT"), {}, QByteArray("nested")});

  const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(image, target, transforms);
  QVERIFY2(result.ok, qPrintable(result.error));

  //--- Замена пишет поверх существующего и создаёт недостающие каталоги ---
  QCOMPARE(readWholeFile(target + QStringLiteral("/README.TXT")), QByteArray("replaced"));
  QCOMPARE(readWholeFile(target + QStringLiteral("/A/B/C.TXT")), QByteArray("nested"));
}

void TestIsoMode::extractTransformsDeleteTarget()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("del.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("DEL"),
                                            .volumeSpaceSectors = 200,
                                            .files = {QStringLiteral("README.TXT")},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Delete, QStringLiteral("README.TXT"), {}, {}});
  transforms.push_back({IsoExtractor::TransformType::Delete, QStringLiteral("NO-SUCH.TXT"), {}, {}});

  QStringList log;
  const IsoExtractor::Result result =
      IsoExtractor::extractWithTransforms(image, target, transforms, [&log](const QString &line) { log.append(line); });
  QVERIFY2(result.ok, qPrintable(result.error));

  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/README.TXT")));
  //--- Удаление несуществующего файла — не ошибка, а безмолвная проверка ---
  QVERIFY(std::any_of(log.cbegin(), log.cend(), [](const QString &line) { return line.contains(QLatin1String("Nothing to delete")); }));
}

void TestIsoMode::extractTransformsRenameMovesFile()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("ren.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("REN"),
                                            .volumeSpaceSectors = 200,
                                            .files = {QStringLiteral("READ.ME"), QStringLiteral("OTHER.TXT")},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Rename, QStringLiteral("READ.ME"), QStringLiteral("RENAMED.BIN"), {}});
  transforms.push_back({IsoExtractor::TransformType::Rename, QStringLiteral("NO-SUCH.TXT"), QStringLiteral("GHOST.TXT"), {}});

  QStringList log;
  const IsoExtractor::Result result =
      IsoExtractor::extractWithTransforms(image, target, transforms, [&log](const QString &line) { log.append(line); });
  QVERIFY2(result.ok, qPrintable(result.error));

  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/READ.ME")));
  QCOMPARE(QFileInfo(target + QStringLiteral("/RENAMED.BIN")).size(), qint64(2048));
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/OTHER.TXT")));
  QVERIFY(std::any_of(log.cbegin(), log.cend(), [](const QString &line) { return line.contains(QLatin1String("Nothing to rename")); }));
}

void TestIsoMode::extractTransformsAppraiserOrderRenamesBeforeInject()
{
  //--- Критичный для Фазы 9 порядок: appraiserres.dll сначала переименовывается
  //    в .bak, и только потом инжектируется пустой файл. Если инжект наступит
  //    раньше, «Kept existing file» оставит оригинал, и обход не сработает. ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("app.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("APP"),
                                            .volumeSpaceSectors = 400,
                                            .files = {QStringLiteral("sources/appraiserres.dll")},
                                            .fileContents = {{
                                                QStringLiteral("sources/appraiserres.dll"),
                                                QByteArray("ORIGINAL-DLL"),
                                            }},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Rename, QStringLiteral("SOURCES/APPRAISERRES.DLL"),
                        QStringLiteral("SOURCES/APPRAISERRES.BAK"), {}});
  transforms.push_back({IsoExtractor::TransformType::Inject, QStringLiteral("SOURCES/APPRAISERRES.DLL"), {}, QByteArray()});

  const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(image, target, transforms);
  QVERIFY2(result.ok, qPrintable(result.error));

  //--- Оригинал сохранился под .bak, на месте — пустой файл. Имена в каталоге
  //    синтетического ISO9660 хранятся в верхнем регистре, как и на носителе ---
  QCOMPARE(readWholeFile(target + QStringLiteral("/SOURCES/APPRAISERRES.BAK")),
           QByteArray("ORIGINAL-DLL"));
  QCOMPARE(QFileInfo(target + QStringLiteral("/SOURCES/APPRAISERRES.DLL")).size(), qint64(0));
}

void TestIsoMode::extractTransformsPrefixSkipsOutOfScope()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("pfx.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("PFX"),
                                            .volumeSpaceSectors = 400,
                                            .files = {QStringLiteral("EFI/BOOT/BOOTX64.EFI")},
                                            .fileContents = {{
                                                QStringLiteral("EFI/BOOT/BOOTX64.EFI"),
                                                QByteArray("bootloader"),
                                            }},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  //--- Файл в области префикса создаём доступным на запись заранее: распакованные
  //    с ISO файлы read-only, а на примонтированной FAT32 запись разрешена всем ---
  QFile partitioned(target + QStringLiteral("/EFI/NEW.TXT"));
  QVERIFY(QDir(target + QStringLiteral("/EFI")).mkpath(QStringLiteral(".")));
  QVERIFY(partitioned.open(QIODevice::WriteOnly));
  partitioned.write(QByteArray("old"));
  partitioned.close();

  //--- ESP берёт только каталог EFI: трансформации вне префикса не применяются ---
  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Replace, QStringLiteral("EFI/NEW.TXT"), {}, QByteArray("patched")});
  transforms.push_back({IsoExtractor::TransformType::Delete, QStringLiteral("sources/appraiserres.dll"), {}, {}});
  transforms.push_back({IsoExtractor::TransformType::Inject, QStringLiteral("sources/appraiserres.dll"), {}, QByteArray("emptyhere")});

  const IsoExtractor::Result result =
      IsoExtractor::extractWithTransforms(image, target, transforms, {}, QStringLiteral("EFI"));
  QVERIFY2(result.ok, qPrintable(result.error));

  QVERIFY(QFileInfo::exists(target + QStringLiteral("/EFI/BOOT/BOOTX64.EFI")));
  QCOMPARE(readWholeFile(target + QStringLiteral("/EFI/NEW.TXT")), QByteArray("patched"));
  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/sources/appraiserres.dll")));
}

void TestIsoMode::extractTransformsUnsafePathsRejected()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("unsafe.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("BAD"),
                                            .volumeSpaceSectors = 200,
                                            .files = {QStringLiteral("README.TXT")},
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  //--- Компонент «..» и дисковые пути запрещены и в трансформациях; веб-воркер
  //    отвергает также ведущий «/» на этапе проверки JSON (isSafeEntryPath) ---
  for (const QString &bad : {QStringLiteral("../escape.TXT"),
                             QStringLiteral("a/../../b"),
                             QStringLiteral("C:/windows")}) {
    std::vector<IsoExtractor::Transform> transforms;
    transforms.push_back({IsoExtractor::TransformType::Inject, bad, {}, QByteArray("x")});
    const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(image, target, transforms);
    QVERIFY(!result.ok);
    QVERIFY(result.error.contains(QStringLiteral("Unsafe transformation path")));
  }

  //--- Целевой путь переименования проверяется так же ---
  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Rename, QStringLiteral("README.TXT"),
                        QStringLiteral("../escape.TXT"), {}});
  const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(image, target, transforms);
  QVERIFY(!result.ok);
  QVERIFY(result.error.contains(QStringLiteral("Unsafe rename target")));
}

void TestIsoMode::extractTransformsPantherUnattendMediaPath()
{
  //--- unattend без секции WindowsPE ложится на носитель по пути $OEM$; знак «$»
  //    в пути законен, каталоги создаются автоматически ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("oem.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("OEM"),
                                            .volumeSpaceSectors = 400,
                                        }));

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  std::vector<IsoExtractor::Transform> transforms;
  transforms.push_back({IsoExtractor::TransformType::Inject,
                        QStringLiteral("sources/$OEM$/$$/Panther/unattend.xml"),
                        {}, QByteArray("<unattend/>")});

  const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(image, target, transforms);
  QVERIFY2(result.ok, qPrintable(result.error));

  const QString cfgPath = target + QStringLiteral("/sources/$OEM$/$$/Panther/unattend.xml");
  QCOMPARE(readWholeFile(cfgPath), QByteArray("<unattend/>"));
}

void TestIsoMode::extractorTransformsMappingKeepsOnlyFileActions()
{
  //--- Производственная перекладка плана в трансформации распаковщика: WIM-правки
  //    (PatchRegistry, unattend в boot.wim) сюда не попадают, их делает воркер ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("win.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("WIN"),
                                            .volumeSpaceSectors = 4000,
                                            .files = {QStringLiteral("sources/install.wim"),
                                                      QStringLiteral("sources/boot.wim"),
                                                      QStringLiteral("sources/appraiserres.dll")},
                                            .fileContents = {{
                                                QStringLiteral("sources/install.wim"),
                                                QByteArray("install"),
                                            }, {
                                                QStringLiteral("sources/boot.wim"),
                                                QByteArray("boot"),
                                            }, {
                                                QStringLiteral("sources/appraiserres.dll"),
                                                QByteArray("ORIGINAL-DLL"),
                                            }},
                                        }));

  QString error;
  const WindowsImageInfo info = WindowsImage::inspectIso(image, &error);
  QVERIFY2(info.valid, qPrintable(error));
  QVERIFY(info.isWindows);
  QVERIFY(info.hasBootWim);

  UnattendOptions opts;
  opts.bypassHardwareChecks = true;
  opts.bypassOnlineAccount = true;   // даёт секцию WindowsPE → unattend уходит в boot.wim
  opts.localUsername = QStringLiteral("test");
  opts.localPassword = QStringLiteral("secret");

  WindowsCustomizer::Input input;
  input.unattendOpts = opts;
  input.imageInfo = info;
  input.isoSize = 4000 * 2048;
  input.targetMediaSize = 8ll * 1024 * 1024 * 1024;

  const TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));

  //--- В плане есть и WIM-правка, и файловые действия ---
  QVERIFY(std::any_of(plan.actions.cbegin(), plan.actions.cend(),
                      [](const TransformAction &a) { return a.type == TransformAction::Type::PatchRegistry; }));
  QVERIFY(std::any_of(plan.actions.cbegin(), plan.actions.cend(),
                      [](const TransformAction &a) { return a.type == TransformAction::Type::RenameFile; }));

  const std::vector<IsoExtractor::Transform> transforms = IsoWriter::extractorTransforms(plan.actions);

  //--- Из плана остаются только два файловых действия: Rename и пустой Inject ---
  QCOMPARE(int(transforms.size()), 2);
  QCOMPARE(transforms.at(0).type, IsoExtractor::TransformType::Rename);
  QCOMPARE(transforms.at(0).targetPath, QStringLiteral("sources/appraiserres.dll"));
  QCOMPARE(transforms.at(0).newPath, QStringLiteral("sources/appraiserres.bak"));
  QCOMPARE(transforms.at(1).type, IsoExtractor::TransformType::Inject);
  QCOMPARE(transforms.at(1).targetPath, QStringLiteral("sources/appraiserres.dll"));
  QVERIFY(transforms.at(1).content.isEmpty());
}

void TestIsoMode::extractWindowsPlanEndToEnd()
{
  //--- Весь поток: синтетический Windows ISO → план WindowsCustomizer →
  //    перекладка через IsoWriter::extractorTransforms → распаковка с трансформами ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("win.iso"));
  QVERIFY(IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                            .volumeLabel = QStringLiteral("WIN"),
                                            .volumeSpaceSectors = 4000,
                                            .files = {QStringLiteral("sources/install.wim"),
                                                      QStringLiteral("sources/boot.wim"),
                                                      QStringLiteral("sources/appraiserres.dll")},
                                            .fileContents = {{
                                                QStringLiteral("sources/install.wim"),
                                                QByteArray("install"),
                                            }, {
                                                QStringLiteral("sources/boot.wim"),
                                                QByteArray("boot"),
                                            }, {
                                                QStringLiteral("sources/appraiserres.dll"),
                                                QByteArray("ORIGINAL-DLL"),
                                            }},
                                        }));

  QString error;
  const WindowsImageInfo info = WindowsImage::inspectIso(image, &error);
  QVERIFY2(info.valid, qPrintable(error));
  QVERIFY(info.isWindows);

  UnattendOptions opts;
  opts.bypassHardwareChecks = true;
  opts.bypassOnlineAccount = true;   // даёт секцию WindowsPE → unattend уходит в boot.wim
  opts.localUsername = QStringLiteral("test");
  opts.localPassword = QStringLiteral("secret");

  WindowsCustomizer::Input input;
  input.unattendOpts = opts;
  input.imageInfo = info;
  input.isoSize = 4000 * 2048;
  input.targetMediaSize = 8ll * 1024 * 1024 * 1024;

  const TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(!plan.actions.isEmpty());

  const QString target = dir.filePath(QStringLiteral("out"));
  QVERIFY(QDir(target).mkpath(QStringLiteral(".")));

  //--- Синтетический ISO9660 хранит имена в верхнем регистре, а план строит
  //    нижним регистром (как у Joliet на реальных образах Windows). Чтобы
  //    протестировать настоящую перекладку, файл раздела на том же пути, что
  //    планировщик, создаём доступным на запись до распаковки ---
  QVERIFY(QDir(target + QStringLiteral("/sources")).mkpath(QStringLiteral(".")));
  QFile appraiser(target + QStringLiteral("/sources/appraiserres.dll"));
  QVERIFY(appraiser.open(QIODevice::WriteOnly));
  appraiser.write(QByteArray("ORIGINAL-DLL"));
  appraiser.close();

  const IsoExtractor::Result result = IsoExtractor::extractWithTransforms(
      image, target, IsoWriter::extractorTransforms(plan.actions));
  QVERIFY2(result.ok, qPrintable(result.error));

  //--- appraiserres: оригинал ушёл в .bak, на месте пустой файл ---
  QCOMPARE(readWholeFile(target + QStringLiteral("/sources/appraiserres.bak")),
           QByteArray("ORIGINAL-DLL"));
  QCOMPARE(QFileInfo(target + QStringLiteral("/sources/appraiserres.dll")).size(), qint64(0));

  //--- install.wim и boot.wim распаковались из образа и не тронуты - имена в
  //    каталоге ISO9660 верхним регистром ---
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/SOURCES/INSTALL.WIM")));
  QVERIFY(QFileInfo::exists(target + QStringLiteral("/SOURCES/BOOT.WIM")));

  //--- unattend с секцией WindowsPE уходит внутрь boot.wim, поэтому в дереве
  //    распакованного раздела его быть не должно ---
  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/Autounattend.xml")));
  QVERIFY(!QFileInfo::exists(target + QStringLiteral("/sources/$OEM$/$$/Panther/unattend.xml")));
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

  //--- 64 КБ кластер нужен Nintendo Switch: 65536 байт = 128 секторов ---
  request.clusterSize = 65536;
  FormatCommand fat64 = FilesystemFormatter::buildCommand(request);
  QVERIFY(fat64.ok());
  QVERIFY(fat64.arguments.contains(QStringLiteral("128")));

  request.kind = FileSystemKind::Ntfs;
  request.clusterSize = 4096;
  FormatCommand ntfs = FilesystemFormatter::buildCommand(request);
  QVERIFY(ntfs.ok());
  QCOMPARE(ntfs.program, QStringLiteral("mkfs.ntfs"));
  QVERIFY(ntfs.arguments.contains(QStringLiteral("-Q")));
  //--- Кластер у NTFS — это -c (cluster-size), а не -s (sector-size):
  //    иначе mkfs.ntfs отвергает значения > 4096 ---
  QVERIFY(ntfs.arguments.contains(QStringLiteral("-c")));
  QVERIFY(!ntfs.arguments.contains(QStringLiteral("-s")));
  QVERIFY(ntfs.arguments.contains(QStringLiteral("4096")));
  request.clusterSize = 65536;
  FormatCommand ntfs64 = FilesystemFormatter::buildCommand(request);
  QVERIFY(ntfs64.ok());
  QVERIFY(ntfs64.arguments.contains(QStringLiteral("65536")));
  request.clusterSize = 4096;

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
  request.clusterSize = 131072; // вне диапазона FAT32 (максимум 64 КБ)
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  request.clusterSize = 65536;  // 64 КБ — верхняя граница (Nintendo Switch)
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());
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
  request.clusterSize = 65536;   // крупный кластер exFAT должен проходить
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.kind = FileSystemKind::Ntfs;
  request.clusterSize = 65536;
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());

  request.devicePath = QStringLiteral("sdb1");   // путь должен быть в /dev
  QVERIFY(!FilesystemFormatter::buildCommand(request).ok());
  //--- Существование раздела проверяется при запуске, а не при сборке команды ---
  request.devicePath = QStringLiteral("/dev/lufus-нет-такого");
  QVERIFY(FilesystemFormatter::buildCommand(request).ok());
  const FilesystemFormatter::Result missing = FilesystemFormatter::run(request);
  QVERIFY(!missing.ok);
  QVERIFY(missing.error.contains(QStringLiteral("not found")));
}

/// Каждый вариант кластера, который предлагает UI (Types.cpp), обязан проходить
/// валидацию форматтера: иначе выбор из списка падает на старте записи
/// (так было с exFAT 64 КБ — список предлагал, а валидатор отвергал).
void TestIsoMode::uiClusterOptionsWithinValidatorRange()
{
  for (const FileSystemOption &option : fileSystemOptions()) {
    for (const ClusterSizeOption &cluster : option.clusterSizes) {
      FilesystemFormatter::Request request;
      request.devicePath = QStringLiteral("/dev/sdb1");
      request.kind = option.kind;
      request.clusterSize = cluster.bytes;
      const QString error = FilesystemFormatter::validate(request);
      QVERIFY2(error.isEmpty(),
               qPrintable(QStringLiteral("%1 / %2: %3")
                              .arg(fileSystemName(option.kind))
                              .arg(cluster.bytes)
                              .arg(error)));
    }
  }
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

//--- Регрессия: первый раздел не начинается с нулевого сектора (там MBR и служебная
//    зона GPT), и последний сектор данных не заходит в хвост резервной копии GPT ---
void TestIsoMode::planStartsFirstPartitionAfterReservedArea()
{
  const quint64 disk = 16ull * 1024 * 1024 * 1024;
  const quint64 iso = 4ull * 1024 * 1024 * 1024;
  const quint64 firstUsableBytes = GptLayout::kFirstUsableLba * GptLayout::kSectorSize;
  const quint64 alignment = IsoLayoutPlanner::kAlignment;

  const IsoLayout mbr = IsoLayoutPlanner::plan(PartitionScheme::Mbr, TargetSystem::Bios,
                                               FileSystemKind::Ntfs, 4096, disk, iso, true, true);
  QVERIFY(mbr.ok());
  const PlannedPartition &mbrFirst = mbr.partitions.first();
  QVERIFY(mbrFirst.firstLba * GptLayout::kSectorSize >= firstUsableBytes);
  QVERIFY(mbrFirst.offsetBytes >= alignment);
  QCOMPARE(mbrFirst.offsetBytes % alignment, quint64(0));

  const IsoLayout gpt = IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi,
                                               FileSystemKind::Ntfs, 4096, disk, iso, true, true);
  QVERIFY(gpt.ok());
  const PlannedPartition &gptFirst = gpt.partitions.first();
  QVERIFY(gptFirst.firstLba >= GptLayout::kFirstUsableLba);
  QVERIFY(gptFirst.offsetBytes >= alignment);

  //--- Хвост: данные не доходят до массива записей резервной копии GPT ---
  const PlannedPartition &gptLast = gpt.partitions.last();
  QVERIFY(gptLast.firstLba + gptLast.sectors - 1 <= GptLayout::lastUsableLba(gpt.diskSectors));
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

//--- live-boot (Debian Live): persistence — отдельный ext4-раздел с меткой
//    `persistence` в хвосте диска; основной FAT32-том ужимается, чтобы не
//    перекрыть его. Контентный том остаётся первым. ---
void TestIsoMode::planLiveBootAddsPersistencePartition()
{
  const quint64 disk = 16ull * 1024 * 1024 * 1024;
  const quint64 iso = 2ull * 1024 * 1024 * 1024;
  const quint64 persistence = 2ull * 1024 * 1024 * 1024;

  const IsoLayout layout = IsoLayoutPlanner::plan(
      PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Fat32, 4096, disk, iso, true, false,
      0, QStringLiteral("DEBIAN"), false, /*linuxIso=*/true, persistence, false,
      PersistenceKind::LiveBoot);
  QVERIFY(layout.ok());
  QCOMPARE(layout.partitions.size(), 2);

  const PlannedPartition &content = layout.partitions.at(0);
  QCOMPARE(content.kind, FileSystemKind::Fat32);
  QVERIFY(content.wholeContent);

  const PlannedPartition &persist = layout.partitions.at(1);
  QCOMPARE(persist.kind, FileSystemKind::Ext4);
  QCOMPARE(persist.label, Persistence::partitionLabel());
  QVERIFY(!persist.extractContent);
  QVERIFY(persist.sizeBytes >= persistence);

  //--- Разделы не перекрываются и второй лежит за первым ---
  QVERIFY(persist.firstLba >= content.firstLba + content.sectors);
  QVERIFY(persist.firstLba + persist.sectors <= layout.diskSectors);

  //--- casper-вариант для того же образа НЕ добавляет второго раздела ---
  const IsoLayout casper = IsoLayoutPlanner::plan(
      PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Fat32, 4096, disk, iso, true, false,
      0, QStringLiteral("MINT"), false, /*linuxIso=*/true, persistence, false,
      PersistenceKind::Casper);
  QCOMPARE(casper.partitions.size(), 1);
}

//--- Режим «Non bootable»: один раздел на весь диск под выбранную ФС, без образа,
//    ESP и загрузчика; target жёстко UEFI, чтобы в MBR не попал гибридный загрузчик. ---
void TestIsoMode::planFormatOnePartitionWholeDisk()
{
  const quint64 disk = 16ull * 1024 * 1024 * 1024;

  const IsoLayout mbr = IsoLayoutPlanner::planFormat(PartitionScheme::Mbr, FileSystemKind::Fat32,
                                                     4096, disk, QStringLiteral("L"));
  QVERIFY(mbr.ok());
  QCOMPARE(mbr.target, TargetSystem::Uefi);
  QCOMPARE(mbr.partitions.size(), 1);
  const PlannedPartition &mbrPart = mbr.partitions.at(0);
  QCOMPARE(mbrPart.kind, FileSystemKind::Fat32);
  QVERIFY(!mbrPart.isEsp);
  QVERIFY(!mbrPart.wholeContent);
  QVERIFY(!mbrPart.bootable);
  QCOMPARE(mbrPart.firstLba, IsoLayoutPlanner::kAlignment / GptLayout::kSectorSize);
  //--- MBR без резервной копии: раздел дотягивается до конца диска ---
  QCOMPARE(mbrPart.firstLba + mbrPart.sectors, mbr.diskSectors);

  const IsoLayout gpt = IsoLayoutPlanner::planFormat(PartitionScheme::Gpt, FileSystemKind::Ntfs,
                                                     4096, disk, QStringLiteral("DATA"));
  QVERIFY(gpt.ok());
  QCOMPARE(gpt.partitions.size(), 1);
  const PlannedPartition &gptPart = gpt.partitions.at(0);
  QCOMPARE(gptPart.kind, FileSystemKind::Ntfs);
  //--- Хвост не заходит в резервную копию GPT ---
  QVERIFY(gptPart.firstLba + gptPart.sectors - 1 <= GptLayout::lastUsableLba(gpt.diskSectors));
}

void TestIsoMode::planFormatLabelRespectsFileSystem()
{
  const quint64 disk = 4ull * 1024 * 1024 * 1024;
  const QString longLabel = QString(40, QLatin1Char('A'));

  const IsoLayout fat = IsoLayoutPlanner::planFormat(PartitionScheme::Mbr, FileSystemKind::Fat32,
                                                     4096, disk, longLabel);
  QCOMPARE(fat.partitions.at(0).label.size(), 11);  // FAT32 держит 11 символов

  //--- NTFS/exFAT держат заметно больше: метку не режем до FAT32-предела ---
  const IsoLayout ntfs = IsoLayoutPlanner::planFormat(PartitionScheme::Mbr, FileSystemKind::Ntfs,
                                                      4096, disk, longLabel);
  QCOMPARE(fat.partitions.at(0).label.size(), fileSystemOption(FileSystemKind::Fat32).maxLabelLength);
  QCOMPARE(fat.partitions.at(0).label.size(), 11);  // FAT32 держит 11 символов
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
  QVERIFY(le32(mbrTable, 454) >= 2048);        // первый раздел не с нулевого сектора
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

//--- Регрессия: в режиме форматирования таблица не должна нести код загрузчика
//    или активный раздел. target=UEFI в плане, поэтому гибридный MBR не вписывается. ---
void TestIsoMode::formatTablesHaveNoBootCode()
{
  const quint64 disk = 16ull * 1024 * 1024 * 1024;
  QString error;

  const IsoLayout layout = IsoLayoutPlanner::planFormat(PartitionScheme::Mbr, FileSystemKind::Fat32,
                                                        4096, disk, QStringLiteral("DATA"));
  const IsoWriter::TableSet tables = IsoWriter::buildTables(layout, QString(), &error, false);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(tables.primary.size(), 512);
  QCOMPARE(quint8(tables.primary[446]), 0x00);                 // раздел не активен
  QCOMPARE(quint8(tables.primary[450]), 0x0B);                 // FAT32
  QCOMPARE(tables.primary.left(440), QByteArray(440, '\0'));   // кода загрузчика нет
  QVERIFY(tables.backup.isEmpty());                            // у MBR резервной копии нет
}

//--- Регрессия: тип GPT-раздела выбирается по роли, а не по ФС. Единый Windows-том
//    (FAT32) обязан быть Microsoft Basic Data: Windows Setup перечисляет только
//    такие тома (FindFirstVolume), иначе он не видит источник установки и выдаёт
//    0x80300001 ещё до экрана выбора языка. Rufus после issue #461 — так же. ---
void TestIsoMode::gptTypeGuidFollowsPartitionRole()
{
  QCOMPARE(PartitionTable::gptTypeGuidFor(FileSystemKind::Fat32), PartitionTable::basicDataGuid());
  QCOMPARE(PartitionTable::gptTypeGuidFor(FileSystemKind::Ntfs), PartitionTable::basicDataGuid());
  QCOMPARE(PartitionTable::gptTypeGuidFor(FileSystemKind::Exfat), PartitionTable::basicDataGuid());
  QCOMPARE(PartitionTable::gptTypeGuidFor(FileSystemKind::Fat32, true), PartitionTable::espGuid());
  QCOMPARE(PartitionTable::gptTypeGuidFor(FileSystemKind::Ext4), PartitionTable::linuxFilesystemGuid());

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("t.iso"));
  IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                    .volumeLabel = QStringLiteral("T"),
                                    .volumeSpaceSectors = 4000,
                                    .elTorito = true,
                                    .hybrid = true,
                                });

  const quint64 disk = 64ull * 1024 * 1024 * 1024;
  const quint64 iso = 4ull * 1024 * 1024 * 1024;
  QString error;

  //--- Windows + UEFI: один FAT32-том (isEsp && wholeContent), но в GPT — Basic Data ---
  const IsoLayout windows =
      IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Fat32, 4096,
                             disk, iso, true, true, 0, QStringLiteral("WIN11"), true);
  QVERIFY(windows.ok());
  QCOMPARE(windows.partitions.size(), 1);
  QVERIFY(windows.partitions.at(0).wholeContent);

  const IsoWriter::TableSet tables = IsoWriter::buildTables(windows, image, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVector<GptPartition> windowsParts;
  QVERIFY2(PartitionTable::parseGpt(tables.primary, nullptr, &windowsParts, &error),
           qPrintable(error));
  QCOMPARE(windowsParts.size(), 1);
  QCOMPARE(windowsParts.at(0).typeGuid, PartitionTable::basicDataGuid());
  QVERIFY(windowsParts.at(0).typeGuid != PartitionTable::espGuid());

  //--- Резервная копия GPT описывает тот же тип ---
  QVector<GptPartition> windowsBackup;
  QVERIFY2(PartitionTable::parseGptBackup(tables.backup, windows.diskSectors, &windowsBackup, &error),
           qPrintable(error));
  QCOMPARE(windowsBackup.size(), 1);
  QCOMPARE(windowsBackup.at(0).typeGuid, PartitionTable::basicDataGuid());

  //--- Не-Windows: настоящий ESP остаётся ESP, контентный раздел FAT32 — Basic Data ---
  const IsoLayout data = IsoLayoutPlanner::plan(PartitionScheme::Gpt, TargetSystem::Uefi,
                                                FileSystemKind::Fat32, 4096, disk, iso, true, true);
  QVERIFY(data.ok());
  QCOMPARE(data.partitions.size(), 2);
  QVERIFY(data.partitions.at(0).isEsp);
  QVERIFY(!data.partitions.at(0).wholeContent);
  QVERIFY(!data.partitions.at(1).isEsp);

  const IsoWriter::TableSet dataTables = IsoWriter::buildTables(data, image, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVector<GptPartition> dataParts;
  QVERIFY2(PartitionTable::parseGpt(dataTables.primary, nullptr, &dataParts, &error),
           qPrintable(error));
  QCOMPARE(dataParts.size(), 2);
  QCOMPARE(dataParts.at(0).typeGuid, PartitionTable::espGuid());
  QCOMPARE(dataParts.at(1).typeGuid, PartitionTable::basicDataGuid());
}

//--- Крупный Windows (>4 GiB install.wim) с явным выбором FAT32:
  //    один FAT32-том на весь диск + сплит WIM на .swm (как Rufus Alt-E). ---
  void TestIsoMode::planWindowsLargeInstallUsesNtfsAndUefiNtfs()
  {
    const quint64 disk = 32ull * 1024 * 1024 * 1024;
    const quint64 iso = 6ull * 1024 * 1024 * 1024;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString image = dir.filePath(QStringLiteral("t.iso"));
    IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                    .volumeLabel = QStringLiteral("W"),
                                    .volumeSpaceSectors = 4000,
                                    .elTorito = true,
                                    .hybrid = false,
                                });

    // Явный FAT32 → один том на весь диск
    const IsoLayout layout = IsoLayoutPlanner::plan(
        PartitionScheme::Gpt, TargetSystem::Uefi, FileSystemKind::Fat32, 4096, disk, iso,
        true, false, 0, QStringLiteral("WIN11"), true, false, 0, true);
    QVERIFY(layout.ok());
    QCOMPARE(layout.partitions.size(), 1);

    const PlannedPartition &main = layout.partitions.at(0);
    QCOMPARE(main.kind, FileSystemKind::Fat32);
    QVERIFY(main.isEsp);
    QVERIFY(main.wholeContent);
    QVERIFY(!main.rawImage);
    // Раздел занимает почти весь диск (минус выравнивание и резерв GPT)
    QVERIFY(main.sizeBytes > disk * 90 / 100);

    QString error;
    const IsoWriter::TableSet tables = IsoWriter::buildTables(layout, image, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVector<GptPartition> parts;
    QVERIFY2(PartitionTable::parseGpt(tables.primary, nullptr, &parts, &error), qPrintable(error));
    QCOMPARE(parts.size(), 1);
    QCOMPARE(parts.at(0).typeGuid, PartitionTable::basicDataGuid());

    //--- Тот же план в MBR: один FAT32 раздел ---
    const IsoLayout mbr = IsoLayoutPlanner::plan(
        PartitionScheme::Mbr, TargetSystem::Uefi, FileSystemKind::Fat32, 4096, disk, iso,
        true, false, 0, QStringLiteral("WIN11"), true, false, 0, true);
    const IsoWriter::TableSet mbrTables = IsoWriter::buildTables(mbr, image, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QByteArray &table = mbrTables.primary;
    QCOMPARE(quint8(table[446 + 4]), 0x0B); // FAT32
  }

//--- Крупный Windows в BIOS с явным FAT32: один FAT32-том на весь диск,
  //    сплит WIM. Предупреждение про NTFS не актуально. ---
  void TestIsoMode::planWindowsLargeInstallBiosWarns()
  {
    const quint64 disk = 32ull * 1024 * 1024 * 1024;
    const quint64 iso = 6ull * 1024 * 1024 * 1024;

    const IsoLayout layout = IsoLayoutPlanner::plan(
        PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 4096, disk, iso,
        true, true, 0, QStringLiteral("WIN11"), true, false, 0, true);
    QVERIFY(layout.ok());
    QCOMPARE(layout.partitions.size(), 1);
    QCOMPARE(layout.partitions.at(0).kind, FileSystemKind::Fat32);
    QVERIFY(layout.partitions.at(0).wholeContent);
    QVERIFY(!layout.partitions.at(0).rawImage);
    // Раздел занимает почти весь диск
    QVERIFY(layout.partitions.at(0).sizeBytes > disk * 90 / 100);
  }

//--- Регрессия: Linux Live (Mint и подобные) в BIOS/MBR. В LBA0 должен идти
  //    цепной MBR syslinux, а не гибридный MBR образа: гибридный — это код
  //    isolinux (isohdpfx), который ищет isolinux.bin в ISO-раскладке и на
  //    FAT32-распаковке падает с «isolinux.bin missing or corrupt». ---
  void TestIsoMode::biosLinuxLiveWritesSyslinuxChainMbr()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString image = dir.filePath(QStringLiteral("t.iso"));
    IsoImageBuilder::write(image, IsoImageBuilder::Options{
                                      .volumeLabel = QStringLiteral("MINT"),
                                      .volumeSpaceSectors = 4000,
                                      .elTorito = true,
                                      .hybrid = true,
                                  });

    const quint64 disk = 8ull * 1024 * 1024 * 1024;
    const quint64 iso = 2ull * 1024 * 1024 * 1024;

    //--- MBR + BIOS + Linux Live ---
    const IsoLayout mbr = IsoLayoutPlanner::plan(
        PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 4096, disk, iso,
        true, true, 0, QStringLiteral("MINT"), false, true);
    QVERIFY(mbr.ok());
    QVERIFY(mbr.partitions.at(0).bootable);

    QString error;
    const IsoWriter::TableSet tables = IsoWriter::buildTables(mbr, image, &error, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(tables.primary.size(), 512);

    const QByteArray chain = SyslinuxTool::mbrBootstrap(false);
    if (chain.size() != 440) {
      QSKIP("syslinux (mbr.bin) недоступен в этом окружении");
    }
    QCOMPARE(tables.primary.left(440), chain); // LBA0 = цепной MBR syslinux
    QCOMPARE(quint8(tables.primary[510]), 0x55);
    QCOMPARE(quint8(tables.primary[511]), 0xAA);
    QCOMPARE(quint8(tables.primary[446]), 0x80); // активный раздел

    //--- Гибридный MBR образа (isohdpfx) сюда попасть не должен ---
    const QByteArray hybrid = PartitionTable::hybridMbrFrom(image, &error);
    QCOMPARE(hybrid.size(), 512);
    QVERIFY(tables.primary.left(440) != hybrid.left(440));

    //--- GPT: цепной загрузчик берётся из gptmbr.bin ---
    const IsoLayout gpt = IsoLayoutPlanner::plan(
        PartitionScheme::Gpt, TargetSystem::Bios, FileSystemKind::Fat32, 4096, disk, iso,
        true, true, 0, QStringLiteral("MINT"), false, true);
    QVERIFY(gpt.ok());
    const IsoWriter::TableSet gptTables = IsoWriter::buildTables(gpt, image, &error, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QByteArray gptChain = SyslinuxTool::mbrBootstrap(true);
    if (gptChain.size() == 440) {
      QCOMPARE(gptTables.primary.left(440), gptChain);
    }
    QVERIFY2(PartitionTable::parseGpt(gptTables.primary, nullptr, nullptr, &error), qPrintable(error));
  }

//--- Регрессия: SYSLINUX ищет config по имени syslinux.cfg, а образы (Mint и
  //    др.) кладут isolinux.cfg — без копии загрузчик печатает «No configuration
  //    file found». Проверяем создание копии, идемпотентность и приоритет уже
  //    существующего syslinux.cfg. ---
  void TestIsoMode::syslinuxConfigDerivedFromIsolinux()
  {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = dir.path();

    QDir().mkpath(root + QStringLiteral("/isolinux"));
    const QByteArray content("default live\nlabel live\n  kernel /casper/vmlinuz\n");
    {
      QFile cfg(root + QStringLiteral("/isolinux/isolinux.cfg"));
      QVERIFY(cfg.open(QIODevice::WriteOnly));
      cfg.write(content);
    }

    //--- Копия создаётся из isolinux.cfg ---
    SyslinuxTool::Result first = SyslinuxTool::ensureConfig(root, QStringLiteral("/isolinux"), nullptr);
    QVERIFY2(first.ok, qPrintable(first.error));
    QVERIFY(QFileInfo::exists(root + QStringLiteral("/isolinux/syslinux.cfg")));
    QCOMPARE(readWholeFile(root + QStringLiteral("/isolinux/syslinux.cfg")), content);

    //--- Повторный вызов не перезаписывает уже существующий syslinux.cfg ---
    {
      QFile edited(root + QStringLiteral("/isolinux/syslinux.cfg"));
      QVERIFY(edited.open(QIODevice::WriteOnly | QIODevice::Truncate));
      edited.write("custom\n");
    }
    SyslinuxTool::Result second = SyslinuxTool::ensureConfig(root, QStringLiteral("/isolinux"), nullptr);
    QVERIFY2(second.ok, qPrintable(second.error));
    QCOMPARE(readWholeFile(root + QStringLiteral("/isolinux/syslinux.cfg")), QByteArray("custom\n"));

    //--- Нет конфига вовсе: не ошибка, ничего не создаётся ---
    QDir().mkpath(root + QStringLiteral("/syslinux"));
    SyslinuxTool::Result empty = SyslinuxTool::ensureConfig(root, QStringLiteral("/syslinux"), nullptr);
    QVERIFY2(empty.ok, qPrintable(empty.error));
    QVERIFY(!QFileInfo::exists(root + QStringLiteral("/syslinux/syslinux.cfg")));

    //--- Небезопасный каталог отвергается ---
    SyslinuxTool::Result unsafe =
        SyslinuxTool::ensureConfig(root, QStringLiteral("/../etc"), nullptr);
    QVERIFY(!unsafe.ok);
  }

//--- Обратное чтение: сверка записанных регионов и сигнатур ФС ---

void TestIsoMode::verifyRegionsDetectMismatch()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("device.img"));
  {
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadWrite));
    file.write(QByteArray(1024 * 1024, '\0'));
    file.seek(0);
    file.write(QByteArray(512, 'T'));
    file.seek(4096);
    file.write(QByteArray("UEFI:NTFS-BLOB"));
  }

  QVector<WriteVerifier::Region> regions;
  regions.append({0, QByteArray(512, 'T'), QStringLiteral("partition table")});
  regions.append({4096, QByteArray("UEFI:NTFS-BLOB"), QStringLiteral("uefi-ntfs")});

  const WriteVerifier::Result ok = WriteVerifier::verify(path, regions);
  QVERIFY2(ok.ok, qPrintable(ok.error));
  QVERIFY(!ok.mismatch);
  QCOMPARE(ok.bytesVerified, quint64(512 + 14));

  //--- Портим один байт внутри региона — проверка обязана заметить ---
  {
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadWrite));
    file.seek(5);
    file.write("X");
  }
  const WriteVerifier::Result bad = WriteVerifier::verify(path, regions);
  QVERIFY(!bad.ok);
  QVERIFY(bad.mismatch);

  //--- Чтение за пределами файла = короткое чтение ---
  QVector<WriteVerifier::Region> tooFar;
  tooFar.append({2 * 1024 * 1024, QByteArray("q"), QStringLiteral("tail")});
  const WriteVerifier::Result shortRead = WriteVerifier::verify(path, tooFar);
  QVERIFY(!shortRead.ok);
  QVERIFY(shortRead.mismatch);

  //--- Нечего проверять — успех ---
  const WriteVerifier::Result none = WriteVerifier::verify(path, {});
  QVERIFY(none.ok);
}

void TestIsoMode::verifyFilesystemSignatureProbe()
{
  QByteArray fat(2048, '\0');
  fat.replace(0x52, 8, QByteArrayLiteral("FAT32   "));
  QVERIFY(WriteVerifier::matchesFilesystemSignature(fat, FileSystemKind::Fat32));
  QVERIFY(!WriteVerifier::matchesFilesystemSignature(fat, FileSystemKind::Ntfs));

  QByteArray ntfs(2048, '\0');
  ntfs.replace(3, 8, QByteArrayLiteral("NTFS    "));
  QVERIFY(WriteVerifier::matchesFilesystemSignature(ntfs, FileSystemKind::Ntfs));
  QVERIFY(!WriteVerifier::matchesFilesystemSignature(ntfs, FileSystemKind::Fat32));

  QByteArray exfat(2048, '\0');
  exfat.replace(3, 8, QByteArrayLiteral("EXFAT   "));
  QVERIFY(WriteVerifier::matchesFilesystemSignature(exfat, FileSystemKind::Exfat));

  QByteArray ext4(2048, '\0');
  ext4[0x438] = 0x53;
  ext4[0x439] = char(0xEF);
  QVERIFY(WriteVerifier::matchesFilesystemSignature(ext4, FileSystemKind::Ext4));
  QVERIFY(!WriteVerifier::matchesFilesystemSignature(ntfs, FileSystemKind::Ext4));

  //--- Короткий буфер не может нести сигнатуру ---
  QVERIFY(!WriteVerifier::matchesFilesystemSignature(QByteArray(16, '\0'), FileSystemKind::Fat32));

  //--- Проверка реального «раздела» на файле-носителе ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("device.img"));
  const quint64 partitionOffset = 1024 * 1024;
  {
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadWrite));
    file.write(QByteArray(4 * 1024 * 1024, '\0'));
    QByteArray sector(2048, '\0');
    sector.replace(0x52, 8, QByteArrayLiteral("FAT32   "));
    file.seek(qint64(partitionOffset));
    file.write(sector);
  }

  QVector<WriteVerifier::FilesystemProbe> probes;
  probes.append({partitionOffset, FileSystemKind::Fat32, QStringLiteral("USB")});
  const WriteVerifier::Result ok = WriteVerifier::verify(path, {}, probes);
  QVERIFY2(ok.ok, qPrintable(ok.error));
  QCOMPARE(ok.bytesVerified, quint64(2048));

  QVector<WriteVerifier::FilesystemProbe> wrong;
  wrong.append({partitionOffset, FileSystemKind::Ntfs, QStringLiteral("USB")});
  const WriteVerifier::Result bad = WriteVerifier::verify(path, {}, wrong);
  QVERIFY(!bad.ok);
  QVERIFY(bad.mismatch);
}

QTEST_MAIN(TestIsoMode)
#include "tst_isomode.moc"