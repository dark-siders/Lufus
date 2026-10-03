#include "core/IsoWriter.h"

#include "core/FilesystemFormatter.h"
#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/MountGuard.h"
#include "core/PartitionTable.h"
#include "core/RawWriter.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace lufsus {

namespace {

QString tr(const char *text)
{
  return QCoreApplication::translate("IsoWriter", text);
}

bool writeAll(int fd, const char *data, quint64 size, quint64 offset, QString *error)
{
  quint64 done = 0;
  while (done < size) {
    const ssize_t written = ::pwrite(fd, data + done, size_t(size - done), off_t(offset + done));
    if (written < 0) {
      if (errno == EINTR) {
        continue;
      }
      if (error != nullptr) {
        *error = QString::fromLocal8Bit(strerror(errno));
      }
      return false;
    }
    if (written == 0) {
      if (error != nullptr) {
        *error = tr("устройство вернуло 0 байт");
      }
      return false;
    }
    done += quint64(written);
  }
  return true;
}

/// Ждём, пока ядро и udev создадут узел раздела: без этого mkfs может не найти путь
bool waitForPartitionNode(const QString &partitionPath, QString *error)
{
  const QString name = QFileInfo(partitionPath).fileName();
  const QString sysNode = QStringLiteral("/sys/class/block/%1").arg(name);

  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < 15000) {
    if (QFileInfo::exists(sysNode) && QFileInfo::exists(partitionPath)) {
      return true;
    }
    QThread::msleep(250);
  }

  const QString settle = QStandardPaths::findExecutable(QStringLiteral("udevadm"));
  if (!settle.isEmpty()) {
    QProcess process;
    process.start(settle, {QStringLiteral("settle")});
    process.waitForFinished(10000);
    if (QFileInfo::exists(sysNode)) {
      return true;
    }
  }

  if (error != nullptr) {
    *error = tr("раздел не появился в системе: %1").arg(partitionPath);
  }
  return false;
}

} // namespace

QString IsoWriter::partitionPath(const QString &devicePath, int index, QString *error)
{
  if (devicePath.isEmpty() || !devicePath.startsWith(QLatin1String("/dev/"))) {
    if (error != nullptr) {
      *error = tr("Некорректный путь носителя: %1").arg(devicePath);
    }
    return QString();
  }
  if (index < 1 || index > 4) {
    if (error != nullptr) {
      *error = tr("Недопустимый индекс раздела: %1").arg(index);
    }
    return QString();
  }

  const QString name = QFileInfo(devicePath).fileName();
  //--- nvme0n1 и mmcblk0 разделяют части буквой p, у sdb и sd* — сразу цифрой ---
  const bool needsP = name.startsWith(QLatin1String("nvme")) || name.startsWith(QLatin1String("mmcblk"));
  const QString candidate = needsP ? QStringLiteral("%1p%2").arg(devicePath).arg(index)
                                   : QStringLiteral("%1%2").arg(devicePath).arg(index);
  if (error != nullptr) {
    error->clear();
  }
  return candidate;
}

bool IsoWriter::writeAt(const QString &devicePath, const quint64 offset, const QByteArray &data, QString *error)
{
  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_WRONLY | O_CLOEXEC);
  if (fd < 0) {
    if (error != nullptr) {
      *error = tr("Не удалось открыть носитель на запись: %1").arg(QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

  const bool ok = writeAll(fd, data.constData(), quint64(data.size()), offset, error);
  ::fsync(fd);
  ::close(fd);

  if (!ok && error != nullptr) {
    *error = tr("Ошибка записи разметки в %1: %2").arg(devicePath, *error);
  }
  return ok;
}

IsoWriter::TableSet IsoWriter::buildTables(const IsoLayout &layout, const QString &imagePath,
                                           QString *error)
{
  TableSet tables;

  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return TableSet();
  };

  const quint64 diskSectors =
      layout.diskSectors > 0 ? layout.diskSectors : PartitionTable::sectorsForBytes(IsoLayoutPlanner::kEspBytes * 4);
  //--- Один GUID диска на обе копии GPT: иначе резервная таблица считается чужой ---
  const QByteArray diskGuid = PartitionTable::uuidV4();

  if (layout.scheme == PartitionScheme::Mbr) {
    QVector<MbrPartition> mbrParts;
    for (const PlannedPartition &partition : layout.partitions) {
      MbrPartition entry;
      entry.bootable = partition.bootable;
      entry.type = PartitionTable::mbrTypeFor(partition.kind);
      entry.firstLba = partition.firstLba;
      entry.sectors = partition.sectors;
      mbrParts.append(entry);
    }
    tables.primary = PartitionTable::buildMbr(mbrParts, false);
  } else {
    QVector<GptPartition> gptParts;
    for (const PlannedPartition &partition : layout.partitions) {
      GptPartition entry;
      entry.typeGuid = PartitionTable::gptTypeGuidFor(partition.kind);
      entry.uniqueGuid = PartitionTable::uuidV4();
      entry.firstLba = partition.firstLba;
      entry.lastLba = partition.firstLba + (partition.sectors > 0 ? partition.sectors - 1 : 0);
      entry.name = partition.name;
      gptParts.append(entry);
    }

    tables.primary = PartitionTable::buildGpt(gptParts, diskSectors, diskGuid);
    tables.backup = PartitionTable::buildGptBackup(gptParts, diskSectors, diskGuid);
    tables.backupOffset = (diskSectors - GptLayout::kBackupSectors) * GptLayout::kSectorSize;
  }

  //--- Гибридная MBR нужна обеим схемам: без неё legacy BIOS не увидит загрузчик ---
  if (layout.target == TargetSystem::Bios && layout.hybridMbrAvailable) {
    QString mbrError;
    const QByteArray hybrid = PartitionTable::hybridMbrFrom(imagePath, &mbrError);
    if (hybrid.size() == 512) {
      QByteArray table = tables.primary.left(512);
      table.replace(0, 440, hybrid.left(440));
      table[510] = char(0x55);
      table[511] = char(0xAA);
      tables.primary.replace(0, 512, table);
    }
  }

  if (tables.primary.isEmpty()) {
    return fail(tr("Не удалось собрать таблицу разделов"));
  }

  if (error != nullptr) {
    error->clear();
  }
  return tables;
}

QString IsoWriter::preflight(const WriteJob &job, const IsoImageInfo *isoInfo)
{
  if (job.mode != WriteMode::Iso) {
    return tr("Задание не в режиме ISO");
  }
  const QFileInfo image(job.imagePath);
  if (!image.exists() || !image.isFile()) {
    return tr("Образ не найден: %1").arg(job.imagePath);
  }
  if (job.devicePath.isEmpty() || !job.devicePath.startsWith(QLatin1String("/dev/"))) {
    return tr("Некорректный путь носителя: %1").arg(job.devicePath);
  }
  if (!QFileInfo::exists(job.devicePath)) {
    return tr("Носитель не найден: %1").arg(job.devicePath);
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    return tr("Не удалось определить размер носителя: %1").arg(job.devicePath);
  }

  quint64 contentBytes = image.size();
  if (isoInfo != nullptr && isoInfo->valid) {
    contentBytes = IsoImage::contentBytes(*isoInfo);
  }
  const quint64 needed =
      IsoLayoutPlanner::contentPartitionBytes(contentBytes, diskBytes) + IsoLayoutPlanner::kAlignment
      + (job.target == TargetSystem::Uefi ? IsoLayoutPlanner::kEspBytes : 0);
  if (needed >= diskBytes) {
    return tr("Носитель мал: нужно около %1 МБ, доступно %2 МБ")
        .arg(needed / (1024 * 1024))
        .arg(diskBytes / (1024 * 1024));
  }

  return QString();
}

IsoWriter::Result IsoWriter::run(const WriteJob &job, const ProgressFn &progress, const CancelFn &cancelled)
{
  Result result;

  const auto step = [&progress, &result](int percent, const QString &message) {
    result.log.append(message);
    if (progress != nullptr) {
      progress(Stage{percent, message});
    }
  };

  const auto isCancelled = [&cancelled]() { return cancelled != nullptr && cancelled(); };
  const auto abort = [&result, isCancelled]() {
    result.ok = false;
    if (isCancelled()) {
      result.cancelled = true;
      result.error = tr("Запись отменена");
    }
    return result;
  };

  //--- Этап 1: читаем образ и проверяем носитель ---
  step(0, tr("Читаю образ: %1").arg(job.imagePath));

  QString isoError;
  const IsoImageInfo info = IsoImage::inspect(job.imagePath, &isoError);
  if (!info.valid) {
    result.error = isoError;
    return result;
  }
  step(2, tr("Образ ISO9660: метка «%1», объём %2 байт, загрузочный: %3")
              .arg(info.volumeLabel.isEmpty() ? tr("без метки") : info.volumeLabel)
              .arg(IsoImage::contentBytes(info))
              .arg(info.bootable ? tr("да") : tr("нет")));

  const QString preflightError = preflight(job, &info);
  if (!preflightError.isEmpty()) {
    result.error = preflightError;
    return result;
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    result.error = tr("Не удалось определить размер носителя");
    return result;
  }

  //--- Этап 2: план разметки ---
  IsoLayout layout = IsoLayoutPlanner::plan(job.scheme, job.target, job.fileSystem, job.clusterSize,
                                            diskBytes, IsoImage::contentBytes(info), info.bootable,
                                            info.hybrid);
  result.layout = layout;
  for (const QString &note : layout.notes) {
    step(5, note);
  }
  for (const QString &warning : layout.warnings) {
    step(5, tr("Внимание: %1").arg(warning));
  }
  if (!layout.ok()) {
    result.error = layout.warnings.join(QStringLiteral(" "));
    return result;
  }

  //--- Этап 3: размонтирование носителя ---
  if (isCancelled()) {
    return abort();
  }
  step(8, tr("Размонтирую носитель %1").arg(job.devicePath));
  const MountGuard::Result unmount = MountGuard::unmountAll(job.devicePath, [&result](const QString &line) {
    result.log.append(line);
  });
  if (!unmount.ok) {
    result.error = unmount.error;
    return result;
  }

  //--- Этап 4: таблица разделов ---
  QString tableError;
  const TableSet tables = buildTables(layout, job.imagePath, &tableError);
  if (tables.isEmpty()) {
    result.error = tableError;
    return result;
  }
  if (!writeAt(job.devicePath, 0, tables.primary, &result.error)) {
    return result;
  }
  if (!tables.backup.isEmpty() && !writeAt(job.devicePath, tables.backupOffset, tables.backup, &result.error)) {
    return result;
  }
  step(20, tr("Записана таблица разделов (%1, %2 байт)")
             .arg(job.scheme == PartitionScheme::Gpt ? tr("GPT") : tr("MBR"))
             .arg(tables.primary.size()));

  //--- Этап 5: создание ФС и распаковка содержимого по разделам ---
  const int partitionCount = layout.partitions.size();
  for (int i = 0; i < partitionCount; ++i) {
    if (isCancelled()) {
      return abort();
    }

    PlannedPartition partition = layout.partitions.at(i);
    QString pathError;
    partition.devicePath = partitionPath(job.devicePath, i + 1, &pathError);
    if (partition.devicePath.isEmpty()) {
      result.error = pathError;
      return result;
    }

    const int base = 20 + (60 * i) / qMax(1, partitionCount);
    step(base, tr("Раздел %1/%2: %3 (%4)")
                .arg(i + 1)
                .arg(partitionCount)
                .arg(partition.devicePath, partitionSchemeName(layout.scheme)));

    if (!waitForPartitionNode(partition.devicePath, &result.error)) {
      return result;
    }

    FilesystemFormatter::Request format;
    format.devicePath = partition.devicePath;
    format.kind = partition.kind;
    format.label = partition.label;
    format.clusterSize = partition.kind == FileSystemKind::Fat32
                             ? qMax<quint32>(512, qMin<quint32>(4096, job.clusterSize))
                             : job.clusterSize;

    const FilesystemFormatter::Result formatted = FilesystemFormatter::run(
        format, [&result](const QString &line) { result.log.append(line); });
    if (!formatted.ok) {
      result.error = formatted.error;
      return result;
    }

    if (!partition.extractContent) {
      result.bytesWritten += partition.sizeBytes;
      continue;
    }

    //--- ESP берёт только каталог EFI: целиком образ туда не помещается ---
    const QString prefix = partition.isEsp ? QStringLiteral("EFI") : QString();

    QString mountError;
    const QString mountPoint = MountGuard::createTempDir(QStringLiteral("lufsus-mnt-"), &mountError);
    if (mountPoint.isEmpty()) {
      result.error = mountError;
      return result;
    }

    const MountGuard::Result mounted =
        MountGuard::mount(partition.devicePath, mountPoint, partition.kind,
                          [&result](const QString &line) { result.log.append(line); });
    if (!mounted.ok) {
      QDir(mountPoint).rmdir(mountPoint);
      result.error = mounted.error;
      return result;
    }

    const IsoExtractor::Result extracted =
        IsoExtractor::extract(job.imagePath, mountPoint,
                              [&result](const QString &line) { result.log.append(line); }, prefix);
    const bool synced = [&]() {
      QProcess sync;
      sync.start(QStringLiteral("sync"), {QStringLiteral("-f"), mountPoint});
      return sync.waitForFinished(120000);
    }();

    const MountGuard::Result unmounted = MountGuard::unmount(mountPoint, true);
    QDir(mountPoint).rmdir(mountPoint);

    if (!extracted.ok) {
      result.error = extracted.error;
      return result;
    }
    if (!synced) {
      step(base + 5, tr("Внимание: не удалось принудительно сбросить данные раздела на носитель"));
    }
    if (!unmounted.ok) {
      result.error = unmounted.error;
      return result;
    }

    result.log.append(IsoExtractor::describe(extracted));
    result.bytesWritten += extracted.bytes > 0 ? extracted.bytes : partition.sizeBytes;
    step(base + 20, tr("Раздел %1 готов: %2").arg(i + 1).arg(IsoExtractor::describe(extracted)));

    if (partition.isEsp && extracted.files == 0) {
      result.warnings << tr("В образе нет каталога EFI: загрузка в UEFI может не заработать");
      step(base + 22, tr("Внимание: в образе нет каталога EFI, загрузка в UEFI может не заработать"));
    }
  }

  //--- Этап 6: сброс буферов и итог ---
  step(95, tr("Сбрасываю буферы носителя"));
  QFile device(job.devicePath);
  if (device.open(QIODevice::WriteOnly)) {
    ::fsync(device.handle());
    device.close();
  }

  step(100, tr("Готово: разделов %1, записано %2 байт")
               .arg(layout.partitions.size())
               .arg(result.bytesWritten));
  result.ok = true;
  return result;
}

} // namespace lufsus