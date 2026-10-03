#include "core/IsoLayout.h"

#include "core/PartitionTable.h"

#include <QCoreApplication>

namespace lufsus {

namespace {

QString tr(const char *text)
{
  return QCoreApplication::translate("IsoLayout", text);
}

/// МБ, ГБ и прочее — свои единицы вместо QLocale: в журнале числа должны быть одинаковыми
QString humanSize(quint64 bytes)
{
  const char *units[] = {"Б", "КиБ", "МиБ", "ГиБ", "ТиБ"};
  double value = double(bytes);
  int unit = 0;
  while (value >= 1024.0 && unit < 4) {
    value /= 1024.0;
    unit += 1;
  }
  return QStringLiteral("%1 %2")
      .arg(value, 0, 'f', unit == 0 ? 0 : 1)
      .arg(QLatin1String(units[unit]));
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
  lines << tr("Схема: %1, цель: %2").arg(partitionSchemeName(scheme), targetSystemName(target));
  for (const PlannedPartition &partition : partitions) {
    lines << tr("%1: %2, смещение %3, размер %4 (%5 секторов)")
                 .arg(partition.name, fileSystemName(partition.kind),
                      humanSize(partition.offsetBytes), humanSize(partition.sizeBytes),
                      QString::number(partition.sectors));
  }
  return lines.join(QLatin1Char('\n'));
}

quint64 IsoLayoutPlanner::contentPartitionBytes(quint64 isoBytes, quint64 diskBytes)
{
  //--- Распакованное содержимое занимает примерно объём образа ---
  const quint64 base = isoBytes;

  //--- Запас 10 % и минимум 64 МиБ: FAT32 и NTFS теряют место на служебные структуры ---
  const quint64 needed = base + base / 10 + 64ull * 1024ull * 1024ull;

  //--- Не забираем больше 95 % носителя: хвост оставляем для служебных вещей разделов ---
  const quint64 limit = quint64(double(diskBytes) * 0.95);
  return qMin(needed, limit);
}

IsoLayout IsoLayoutPlanner::plan(const PartitionScheme scheme,
                                 const TargetSystem target,
                                 const FileSystemKind mainFs,
                                 const quint32 mainClusterSize,
                                 const quint64 diskBytes,
                                 const quint64 isoBytes,
                                 const bool isoBootable,
                                 const bool isoHybrid)
{
  IsoLayout layout;
  layout.scheme = scheme;
  layout.target = target;
  layout.diskSectors = PartitionTable::sectorsForBytes(diskBytes);
  layout.hybridMbrAvailable = isoHybrid;

  constexpr quint64 sectorSize = GptLayout::kSectorSize;
  const quint64 alignmentSectors = kAlignment / sectorSize;

  quint64 cursor = 0;
  const auto addPartition = [&layout, &cursor, alignmentSectors, sectorSize](
                                const QString &name, FileSystemKind kind, quint64 sizeBytes,
                                bool bootable, bool extractContent, const QString &label,
                                bool isEsp = false) {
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
    partition.extractContent = extractContent;
    partition.label = label.isEmpty() ? QStringLiteral("LUF") : label.left(11);

    cursor += partition.sectors;
    cursor = PartitionTable::alignUp(cursor, alignmentSectors);
    layout.partitions.append(partition);
  };

  const bool needEsp = target == TargetSystem::Uefi;

  if (needEsp) {
    //--- ESP получается больше: туда уходит только каталог EFI, но ФС нужна полноценная ---
    addPartition(tr("ESP"), FileSystemKind::Fat32, kEspBytes, true, true, QStringLiteral("ESP"), true);
    layout.notes << tr("Создаётся ESP (FAT32, %1) для загрузчиков UEFI").arg(humanSize(kEspBytes));
  }

  const quint64 mainBytes = contentPartitionBytes(isoBytes, qMax<quint64>(diskBytes, kAlignment));
  const quint64 reserved =
      PartitionTable::alignUp(needEsp ? 0 : 1 * alignmentSectors, alignmentSectors);
  const bool fits = cursor + reserved + mainBytes / sectorSize <= layout.diskSectors;
  if (!fits && layout.partitions.size() > 1) {
    //--- Места для ESP нет: продолжаем одним разделом, чтобы не потерять загрузчик молча ---
    layout.partitions.removeFirst();
    cursor = 0;
    layout.warnings << tr("Носитель мал для ESP и раздела с содержимым: создан один раздел, "
                          "загрузка UEFI может не заработать");
  }

  addPartition(tr("Основной"), mainFs, mainBytes, !needEsp, true, QStringLiteral("LUF"));
  if (layout.partitions.isEmpty()) {
    layout.warnings << tr("Носитель слишком мал для раздела с содержимым образа");
    return layout;
  }

  if (mainBytes < isoBytes) {
    layout.warnings << tr("Содержимое образа не помещается на носитель: потребуется %1, доступно %2")
                            .arg(humanSize(isoBytes), humanSize(diskBytes));
  }

  //--- Про BIOS: MBR и активный раздел для legacy-загрузки ---
  if (target == TargetSystem::Bios) {
    if (isoHybrid) {
      layout.notes << tr("Записывается гибридная MBR из образа: загрузка в legacy BIOS возможна");
      layout.biosBootGuaranteed = true;
    } else if (isoBootable) {
      layout.notes << tr("Образ загрузочный (El Torito), но без гибридной MBR");
      layout.warnings << tr("Образ не содержит гибридной MBR: загрузка в legacy BIOS, "
                            "возможно, не заработает");
      layout.biosBootGuaranteed = false;
    } else {
      layout.warnings << tr("В образе нет загрузочной записи El Torito: загрузка в legacy BIOS невозможна");
      layout.biosBootGuaranteed = false;
    }

    if (scheme != PartitionScheme::Mbr) {
      layout.notes << tr("Схема выбрана GPT: раздел с содержимым отмечен активным в MBR "
                         "для совместимости с legacy-загрузчиками");
    }
  } else {
    layout.biosBootGuaranteed = isoHybrid;
    if (!isoHybrid) {
      layout.notes << tr("Гибридная MBR в образе не найдена: BIOS-загрузка не обеспечивается");
    }
  }

  //--- Совместимость ФС и загрузчика: предупреждаем, но не запрещаем ---
  if (mainFs != FileSystemKind::Fat32 && mainFs != FileSystemKind::Ntfs) {
    layout.warnings << tr("ФС %1 не читается Windows: установка с носителя не получится")
                         .arg(fileSystemName(mainFs));
  }
  if (target == TargetSystem::Uefi && mainFs == FileSystemKind::Ntfs) {
    layout.warnings << tr("Загрузчик Windows ожидает на разделе NTFS или FAT32: ESP остаётся FAT32, "
                          "основной раздел NTFS");
  }
  if (mainClusterSize != 0) {
    layout.notes << tr("Размер кластера основного раздела: %1").arg(humanSize(mainClusterSize));
  }

  layout.notes << tr("Занято носителя: %1 из %2")
                     .arg(humanSize(layout.usedBytes()), humanSize(diskBytes));

  return layout;
}

} // namespace lufsus