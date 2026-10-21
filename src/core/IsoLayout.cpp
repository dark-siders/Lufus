#include "core/IsoLayout.h"
#include "core/IsoImage.h"

#include "core/PartitionTable.h"
#include "core/Persistence.h"

#include <QCoreApplication>

#include <limits>

namespace lufus {

namespace {
/// МБ, ГБ и прочее — свои единицы вместо QLocale: в журнале числа должны быть одинаковыми
QString humanSize(quint64 bytes)
{
  //--- QString, а не const char*: кириллица «КиБ» в UTF-8 при QLatin1String
  //    превращалась в кракозябры («ÐÐ¸Ð») ---
  static const QString units[] = {QStringLiteral("Б"), QStringLiteral("КиБ"),
                                  QStringLiteral("МиБ"), QStringLiteral("ГиБ"),
                                  QStringLiteral("ТиБ")};
  double value = double(bytes);
  int unit = 0;
  while (value >= 1024.0 && unit < 4) {
    value /= 1024.0;
    unit += 1;
  }
  return QStringLiteral("%1 %2")
      .arg(value, 0, 'f', unit == 0 ? 0 : 1)
      .arg(units[unit]);
}

/// Объём содержимого с учётом файла persistence: складываем с защитой от
/// переполнения quint64 при невероятно больших запросах
quint64 contentWithPersistence(quint64 isoBytes, quint64 persistenceBytes)
{
  if (persistenceBytes == 0) {
    return isoBytes;
  }
  const quint64 limit = std::numeric_limits<quint64>::max();
  if (persistenceBytes > limit - isoBytes) {
    return limit;
  }
  return isoBytes + persistenceBytes;
}

} // namespace

quint64 IsoLayout::usedBytes() const
{
  quint64 total = 0;
  for (const PlannedPartition &partition : partitions) {
    total = qMax(total, partition.offsetBytes + partition.sizeBytes);
  }
  return total;
}

QString IsoLayout::describe() const
{
  QStringList lines;
  lines << QCoreApplication::translate("lufus::IsoLayout", "Scheme: %1, target: %2").arg(partitionSchemeName(scheme), targetSystemName(target));
  for (const PlannedPartition &partition : partitions) {
    lines << QCoreApplication::translate("lufus::IsoLayout", "%1: %2, offset %3, size %4 (%5 sectors)")
                 .arg(partition.name, fileSystemName(partition.kind),
                      humanSize(partition.offsetBytes), humanSize(partition.sizeBytes),
                      QString::number(partition.sectors));
  }
  return lines.join(QLatin1Char('\n'));
}

quint64 IsoLayoutPlanner::contentPartitionBytes(quint64 isoBytes, quint64 diskBytes)
{
  return contentPartitionBytes(isoBytes, diskBytes, 0);
}

quint64 IsoLayoutPlanner::contentPartitionBytes(quint64 isoBytes, quint64 diskBytes, quint64 extraReserveBytes)
{
  //--- Распакованное содержимое занимает примерно объём образа ---
  const quint64 base = isoBytes;

  //--- Запас 10 % и минимум 64 МиБ: FAT32 и NTFS теряют место на служебные структуры ---
  quint64 reserve = base / 10 + 64ull * 1024ull * 1024ull;
  if (extraReserveBytes > 0) {
    //--- Резерв под инъекции и замены: дельта × 1,2, но не меньше минимума.
    //    WIM при update растёт целыми блоками, unattend и appraiserres занимают
    //    clusters по 32 КиБ, поэтому «ровно по размеру файла» не хватит. ---
    reserve += qMax(quint64(qreal(extraReserveBytes) * 1.2), kMinTransformReserveBytes);
  }

  //--- Не забираем больше 95 % носителя: хвост оставляем для служебных вещей разделов ---
  const quint64 limit = quint64(double(diskBytes) * 0.95);
  if (base > limit || reserve > limit - qMin(base, limit)) {
    return limit;
  }
  return qMin(base + reserve, limit);
}

IsoLayout IsoLayoutPlanner::plan(const PartitionScheme scheme,
                                  const TargetSystem target,
                                  const FileSystemKind mainFs,
                                  const quint32 mainClusterSize,
                                  const quint64 diskBytes,
                                  const quint64 isoBytes,
                                  const bool isoBootable,
                                  const bool isoHybrid,
                                  const IsoImageInfo &isoInfo)
{
  return plan(scheme, target, mainFs, mainClusterSize, diskBytes, isoBytes, isoBootable, isoHybrid, 0, QString(), false, false, 0, false, PersistenceKind::None, isoInfo);
}

IsoLayout IsoLayoutPlanner::plan(const PartitionScheme scheme,
                                  const TargetSystem target,
                                  const FileSystemKind mainFs,
                                  const quint32 mainClusterSize,
                                  const quint64 diskBytes,
                                  const quint64 isoBytes,
                                  const bool isoBootable,
                                  const bool isoHybrid,
                                  const quint64 extraReserveBytes,
                                  const QString &volumeLabel,
                                  const bool windowsIso,
                                  const bool linuxIso,
                                  const quint64 persistenceBytes,
                                  const bool windowsInstallExceeds4GiB,
                                  const PersistenceKind persistenceKind,
                                  const IsoImageInfo &isoInfo)
{
  IsoLayout layout;
  layout.scheme = scheme;
  layout.target = target;
  layout.diskSectors = PartitionTable::sectorsForBytes(diskBytes);
  layout.hybridMbrAvailable = isoHybrid;

  constexpr quint64 sectorSize = GptLayout::kSectorSize;
  const quint64 alignmentSectors = kAlignment / sectorSize;

  //--- Первый раздел никогда не начинается с нулевого сектора: LBA0 — это сам MBR
  //    (для GPT данные доступны с kFirstUsableLba). Начинаем с выравнивания 1 МиБ. ---
  quint64 cursor = alignmentSectors;
  const auto addPartition = [&layout, &cursor, alignmentSectors, sectorSize](
                                const QString &name, FileSystemKind kind, quint64 sizeBytes,
                                bool bootable, bool extractContent, const QString &label,
                                bool isEsp = false, bool wholeContent = false,
                                bool rawImage = false) {
    if (sizeBytes < kAlignment) {
      return;
    }
    sizeBytes = PartitionTable::alignDown(sizeBytes, alignmentSectors * sectorSize);
    if (sizeBytes < kAlignment) {
      return;
    }

    PlannedPartition partition;
    partition.name = name;
    partition.kind = kind;
    partition.sectors = sizeBytes / sectorSize;
    partition.firstLba = cursor;
    partition.offsetBytes = cursor * sectorSize;
    partition.sizeBytes = sizeBytes;
    partition.bootable = bootable;
    partition.isEsp = isEsp;
    partition.wholeContent = wholeContent;
    partition.extractContent = extractContent;
    partition.rawImage = rawImage;
    partition.label = label.isEmpty() ? QStringLiteral("LUF") : label.left(11);

    cursor += partition.sectors;
    cursor = PartitionTable::alignUp(cursor, alignmentSectors);
    layout.partitions.append(partition);
  };

const bool needEsp = target == TargetSystem::Uefi;

  //--- Windows Setup ищет sources\\boot.wim через RAMDISK на том же томе, где
  //    лежат bootmgr и BCD. Поэтому Windows-образ (UEFI и BIOS) с явным
  //    выбором FAT32 раскладывается в ОДИН FAT32-раздел (как Rufus Alt-E),
  //    а не в ESP + отдельный контент-том: при двух разделах Boot Manager
  //    не находит boot.wim. Для install.wim > 4 GiB делаем сплит на .swm. ---
  const bool windowsFat32OneVolume = windowsIso && (mainFs == FileSystemKind::Fat32);

  //--- Windows-образ с install.wim/esd больше 4 ГиБ: если НЕ FAT32 (или авто
  //    без явного выбора) — используем схему Rufus: большой NTFS + UEFI:NTFS.
  //    Для явного FAT32 делаем сплит WIM и один FAT32 том. ---
  const bool windowsNtfs = windowsIso && windowsInstallExceeds4GiB && mainFs != FileSystemKind::Fat32;

  //--- Linux Live-образы (Fedora, Ubuntu, openSUSE, Arch и др.) в UEFI также
  //    требуют ОДИН FAT32-том: GRUB/isolinux ищут squashfs/LiveOS/casper
  //    на том же разделе, где лежит загрузчик. Split ESP+Main ломает загрузку.
  //    Как в Rufus — один том под всё, тип раздела Basic Data (не ESP),
  //    чтобы firmware нашёл EFI/BOOT/BOOTX64.EFI на любом FAT. ---
  const bool linuxOneVolume = needEsp && linuxIso;

  //--- live-boot (Debian Live): persistence — это ОТДЕЛЬНЫЙ раздел с меткой
  //    `persistence`, а не файл внутри контентного тома (casper). Поэтому
  //    оставляем место под trailing ext4-раздел, уменьшая основной том. ---
  const bool liveBootPersistence = linuxIso && persistenceKind == PersistenceKind::LiveBoot
                                   && persistenceBytes >= Persistence::kMinBytes;

  if (needEsp && !windowsFat32OneVolume && !linuxOneVolume && !windowsNtfs) {
    //--- ESP получается больше: туда уходит только каталог EFI, но ФС нужна полноценная ---
    addPartition(QCoreApplication::translate("lufus::IsoLayoutPlanner", "ESP"), FileSystemKind::Fat32, kEspBytes, true, true, QStringLiteral("ESP"), true);
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Creating an ESP (FAT32, %1) for UEFI bootloaders").arg(humanSize(kEspBytes));
  }

const quint64 reserved = scheme == PartitionScheme::Gpt
                                ? GptLayout::kBackupSectors
                                : alignmentSectors;

  //--- Метка тома из настроек пользователя; пустая заменяется на «LUF» внутри addPartition ---
  //    Windows-УЕFI: один том с isEsp (фирмваре находит EFI/BOOT/BOOTX64.EFI на любом FAT),
  //    но несущий весь образ, включая sources\\boot.wim рядом с bootmgr/BCD;
  //    в GPT он получает тип Basic Data, а не ESP — иначе Setup его не видит ---
  //    Linux Live: аналогично — один FAT32 том с isEsp+wholeContent, тип Basic Data. ---
  const bool oneVolume = windowsFat32OneVolume || linuxOneVolume;
  //--- Linux Live в BIOS: Syslinux/isolinux читают только FAT, а GRUB/ядро ищут
  //    LiveOS/squashfs/casper на том же разделе — принудительно FAT32. ---
  const bool forceFat32 = oneVolume || (linuxIso && !needEsp);
  //--- ФС главного раздела: FAT32 для единого тома, NTFS для крупного Windows.
  //    В остальных случаях — выбор пользователя. ---
  FileSystemKind mainKind = mainFs;
  if (forceFat32) {
    mainKind = FileSystemKind::Fat32;
  } else if (windowsNtfs) {
    mainKind = FileSystemKind::Ntfs;
  }
  const bool mainWholeContent = oneVolume || windowsNtfs;

  //--- Для Windows/Linux в один том — раздел на весь диск (минус выравнивание/резерв),
  //    иначе — по размеру ISO + 10% запас, не более 95% диска. ---
  //--- Для live-boot persistence резервируем хвост диска под отдельный раздел. ---
  const quint64 persistencePartSectors = liveBootPersistence
      ? PartitionTable::alignUp((persistenceBytes + kAlignment - 1) / sectorSize, alignmentSectors)
      : 0;
  quint64 mainBytes;
  if (oneVolume) {
    mainBytes = (layout.diskSectors - cursor - reserved - persistencePartSectors) * sectorSize;
  } else {
    //--- live-boot persistence — отдельный раздел, поэтому в основной том её
    //    байты не добавляем (иначе место резервируется дважды) ---
    const quint64 mainPersistence = liveBootPersistence ? 0 : persistenceBytes;
    mainBytes = contentPartitionBytes(contentWithPersistence(isoBytes, mainPersistence),
                                      qMax<quint64>(diskBytes, kAlignment),
                                      extraReserveBytes);
  }

  const bool fits = cursor + reserved + mainBytes / sectorSize <= layout.diskSectors;
  if (!fits && layout.partitions.size() > 1) {
    //--- Места для ESP нет: продолжаем одним разделом, чтобы не потерять загрузчик молча ---
    layout.partitions.removeFirst();
    cursor = alignmentSectors;
    layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Device is too small for both an ESP and a content partition: "
                        "created a single partition, UEFI boot may not work");
  }

  addPartition(QCoreApplication::translate("lufus::IsoLayoutPlanner", "Main"),
               mainKind,
               mainBytes, !needEsp || oneVolume, true, volumeLabel,
               oneVolume, mainWholeContent);
  if (layout.partitions.isEmpty()) {
    layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Device is too small for a partition holding the image contents");
    return layout;
  }

  //--- live-boot persistence: отдельный ext4-раздел с меткой `persistence` в
  //    хвосте диска. live-boot ищет раздел по метке и читает из его корня
  //    `persistence.conf`. ---
  if (liveBootPersistence) {
    addPartition(QCoreApplication::translate("lufus::IsoLayoutPlanner", "Persistence"),
                 FileSystemKind::Ext4, persistenceBytes, false, false,
                 Persistence::partitionLabel());
  }

  //--- UEFI:NTFS: маленький FAT-раздел с загрузчиком, который учит прошивку UEFI
  //    читать NTFS. Идёт последним, как в Rufus; вместо распаковки ISO раздел
  //    получает готовый образ uefi-ntfs.img (rawImage). ---
  if (windowsNtfs && needEsp) {
    addPartition(QCoreApplication::translate("lufus::IsoLayoutPlanner", "UEFI:NTFS"),
                 FileSystemKind::Fat32, kUefiNtfsBytes, false, false,
                 QStringLiteral("UEFI_NTFS"), true, false, true);
  }

  //--- Windows Setup должен помещаться в один FAT32-том: FAT32 не хранит
  //    файлы крупнее 4 ГиБ, а Boot Manager читает только FAT32 ---
  if (windowsFat32OneVolume) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Windows image: using a single FAT32 partition so that the boot "
                     "manager and the boot image share the same volume");
    if (mainFs != FileSystemKind::Fat32) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                       "Windows boot files require FAT32: the whole image is written to a FAT32 partition");
    }
  }

  //--- Крупный Windows: содержимое на NTFS, а прошивке UEFI помогает загрузчик
  //    UEFI:NTFS с отдельного маленького FAT-раздела (схема Rufus). ---
  if (windowsNtfs) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Windows image: the install image is larger than 4 GB, using NTFS");
    if (needEsp) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                       "UEFI boot from NTFS uses the UEFI:NTFS bootloader (FAT32, %1)")
                       .arg(humanSize(kUefiNtfsBytes));
    } else {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                          "BIOS boot from NTFS is not guaranteed: prefer the UEFI target");
    }
  }

  //--- Linux Live (Fedora, Ubuntu, openSUSE, Arch и др.): один FAT32 том,
  //    чтобы GRUB/isolinux нашли LiveOS/squashfs/casper на том же разделе. ---
  if (linuxOneVolume) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Linux Live image: using a single FAT32 partition so that the "
                     "bootloader and live system share the same volume");
    if (mainFs != FileSystemKind::Fat32) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                       "Live boot requires FAT32: the whole image is written to a FAT32 partition");
    }
  }

  //--- Linux Live в BIOS: FAT32 принудительно — это нужно для установки Syslinux
  //    с последующим поиском LiveOS/squashfs/casper на том же разделе. ---
  if (linuxIso && !needEsp && mainFs != FileSystemKind::Fat32) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Linux Live image: using FAT32 so that the Syslinux BIOS "
                     "bootloader and the live system share the same volume");
  }

  //--- Предупреждение: squashfs > 4 ГБ на FAT32 невозможен ---
  //    В BIOS-режиме Linux Live форсится FAT32 (forceFat32), поэтому запись
  //    упадёт. В UEFI можно использовать NTFS.
  const bool linuxLargeSquashfs = linuxIso && isoInfo.hasLargeSquashfs;
  if (linuxLargeSquashfs) {
    if (target == TargetSystem::Bios) {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
              "This image contains a squashfs file larger than 4 GB (%1). "
              "FAT32 cannot store files > 4 GB. "
              "BIOS boot in ISO mode will fail. "
              "Recommended: use DD mode instead.")
              .arg(humanSize(isoInfo.maxFileSize));
    } else {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
              "This image contains a squashfs file larger than 4 GB (%1). "
              "FAT32 cannot store files > 4 GB. "
              "Consider using NTFS filesystem for UEFI boot.")
              .arg(humanSize(isoInfo.maxFileSize));
    }
  }

  if (persistenceBytes > 0 && persistenceKind == PersistenceKind::LiveBoot) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Persistence partition: %1 (ext4 `persistence` partition, live-boot)")
                     .arg(humanSize(persistenceBytes));
    if (persistencePartSectors * sectorSize > diskBytes) {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                          "Persistence does not fit on the device together with the image: reduce its size");
    }
  } else if (persistenceBytes > 0) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                     "Persistence file: %1 (ext4 image `writable` inside the content partition)")
                     .arg(humanSize(persistenceBytes));
    if (mainBytes < contentWithPersistence(isoBytes, persistenceBytes)) {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                          "Persistence does not fit on the device together with the image: reduce its size");
    }
  }

  if (mainBytes < isoBytes) {
    layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Image contents do not fit on the device: %1 needed, %2 available")
                            .arg(humanSize(isoBytes), humanSize(diskBytes));
  }

  //--- Про BIOS: MBR и активный раздел для legacy-загрузки ---
  if (target == TargetSystem::Bios) {
    if (isoHybrid) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Writing the hybrid MBR from the image: legacy BIOS boot is possible");
      layout.biosBootGuaranteed = true;
    } else if (isoBootable) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Image is bootable (El Torito) but has no hybrid MBR");
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Image contains no hybrid MBR: legacy BIOS boot may not work");
      layout.biosBootGuaranteed = false;
    } else {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Image has no El Torito boot record: legacy BIOS boot is impossible");
      layout.biosBootGuaranteed = false;
    }

    if (scheme != PartitionScheme::Mbr) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "GPT scheme selected: the content partition is flagged active in the MBR "
                             "for compatibility with legacy bootloaders");
    }
  } else {
    layout.biosBootGuaranteed = isoHybrid;
    if (!isoHybrid) {
      layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "No hybrid MBR found in the image: BIOS boot is not provided");
    }
  }

  //--- Совместимость ФС и загрузчика: предупреждаем, но не запрещаем ---
  //    Для Windows-образа ФС выбирается принудительно (FAT32 или NTFS),
  //    поэтому проверки по mainFs здесь не применимы ---
  if (!windowsFat32OneVolume && !windowsNtfs && !forceFat32) {
    if (mainFs != FileSystemKind::Fat32 && mainFs != FileSystemKind::Ntfs) {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Filesystem %1 is not readable by Windows: installation from this device will fail")
                           .arg(fileSystemName(mainFs));
    }
    if (target == TargetSystem::Uefi && mainFs == FileSystemKind::Ntfs) {
      layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Windows bootloader expects an NTFS or FAT32 partition: ESP stays FAT32, "
                              "main partition stays NTFS");
    }
  }
  if (mainClusterSize != 0) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Main partition cluster size: %1").arg(humanSize(mainClusterSize));
  }

  layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Device usage: %1 of %2")
                     .arg(humanSize(layout.usedBytes()), humanSize(diskBytes));

  return layout;
}

IsoLayout IsoLayoutPlanner::planFormat(const PartitionScheme scheme,
                                       const FileSystemKind mainFs,
                                       const quint32 mainClusterSize,
                                       const quint64 diskBytes,
                                       const QString &volumeLabel)
{
  IsoLayout layout;
  layout.scheme = scheme;
  //--- Загрузчика нет, поэтому цель неактуальна. Ставим Uefi, чтобы buildTables
  //    не добавлял гибридный MBR и активный раздел (он делает это для Bios). ---
  layout.target = TargetSystem::Uefi;
  layout.diskSectors = PartitionTable::sectorsForBytes(diskBytes);

  const quint64 alignment = kAlignment / GptLayout::kSectorSize;
  //--- GPT держит в конце резервную копию таблицы; MBR — ничего ---
  const quint64 reserved = scheme == PartitionScheme::Gpt ? GptLayout::kBackupSectors : 0;
  if (layout.diskSectors <= alignment + reserved) {
    layout.warnings << QCoreApplication::translate("lufus::IsoLayoutPlanner",
                        "Device is too small for a partition");
    return layout;
  }

  PlannedPartition partition;
  partition.name = QCoreApplication::translate("lufus::IsoLayoutPlanner", "Main");
  partition.kind = mainFs;
  partition.firstLba = alignment;
  partition.sectors = layout.diskSectors - alignment - reserved;
  partition.offsetBytes = partition.firstLba * GptLayout::kSectorSize;
  partition.sizeBytes = partition.sectors * GptLayout::kSectorSize;
  partition.bootable = false;
  partition.isEsp = false;
  partition.wholeContent = false;
  partition.extractContent = false;
  partition.rawImage = false;

  //--- Метка: предел зависит от ФС (FAT32 — 11, exFAT — 15, NTFS — 32) ---
  const int maxLabel = fileSystemOption(mainFs).maxLabelLength;
  const QString trimmed = volumeLabel.left(maxLabel);
  partition.label = trimmed.isEmpty() ? QStringLiteral("LUF") : trimmed;

  layout.partitions.append(partition);

  if (mainClusterSize != 0) {
    layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Main partition cluster size: %1")
                        .arg(humanSize(mainClusterSize));
  }

  layout.notes << QCoreApplication::translate("lufus::IsoLayoutPlanner", "Device usage: %1 of %2")
                     .arg(humanSize(layout.usedBytes()), humanSize(diskBytes));

  return layout;
}

} // namespace lufus