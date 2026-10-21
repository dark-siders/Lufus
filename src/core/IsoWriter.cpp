#include "core/IsoWriter.h"
#include "core/AutorunFiles.h"
#include "core/BootConfigPatcher.h"
#include "core/BootloaderInstaller.h"

#include "core/FilesystemFormatter.h"
#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/MountGuard.h"
#include "core/PartitionTable.h"
#include "core/Persistence.h"
#include "core/RawWriter.h"
#include "core/SyslinuxTool.h"
#include "core/WriteVerifier.h"
#include "core/windows/WindowsApplier.h"
#include "core/windows/WindowsCustomizer.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace lufus {

namespace {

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
        *error = QCoreApplication::translate("lufus", "device returned 0 bytes");
      }
      return false;
    }
    done += quint64(written);
  }
  return true;
}

/// Сброс буферов носителя: тот же жёсткий контур, что и запись —
/// O_NOFOLLOW и проверка блочности по fstat открытого дескриптора
void flushDeviceBuffers(const QString &devicePath)
{
  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) {
    return;
  }
  struct stat deviceStat {};
  if (::fstat(fd, &deviceStat) == 0 && S_ISBLK(deviceStat.st_mode)) {
    ::fsync(fd);
  }
  ::close(fd);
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
    *error = QCoreApplication::translate("lufus", "partition did not appear in the system: %1").arg(partitionPath);
  }
  return false;
}

/// Ядро не перечитывает таблицу разделов само: байты записаны, а старая разметка
/// остаётся в памяти до явного BLKRRPART. Без этого узлы разделов не появятся
/// и следующий шаг уйдёт в ошибку «partition did not appear».
bool rereadPartitionTable(const QString &devicePath, QString *error)
{
  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Failed to reread the partition table of %1: %2")
                   .arg(devicePath, QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

  //--- EBUSY/EAGAIN бывают, пока udisks или udev держат старые разделы: даём им отпустить ---
  int savedErrno = 0;
  bool ok = false;
  for (int attempt = 0; attempt < 10; ++attempt) {
    if (::ioctl(fd, BLKRRPART, 0) == 0) {
      ok = true;
      break;
    }
    savedErrno = errno;
    if (savedErrno != EBUSY && savedErrno != EAGAIN && savedErrno != EINTR) {
      break;
    }
    QThread::msleep(300);
  }
  ::close(fd);

  if (!ok && error != nullptr) {
    *error = QCoreApplication::translate("lufus::IsoWriter", "Failed to reread the partition table of %1: %2")
                 .arg(devicePath, QString::fromLocal8Bit(strerror(savedErrno)));
  }
  return ok;
}

/// Затирание начала диска нулями.
///
/// От прошлых записей в зазоре перед первым разделом остаются подписи
/// ISO9660/UDF/чужих ФС. Прошивка или Windows Setup могут принять носитель за
/// оптический диск и потребовать драйвер носителя («media driver is missing»).
/// Rufus затирает начало диска по той же причине.
bool wipeDiskStart(const QString &devicePath, quint64 bytes, QString *error)
{
  if (bytes == 0) {
    return true;
  }

  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_WRONLY | O_CLOEXEC);
  if (fd < 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Failed to open device for writing: %1")
                   .arg(QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

  const QByteArray zeros(1024 * 1024, '\0');
  bool ok = true;
  quint64 done = 0;
  while (done < bytes) {
    const quint64 chunk = qMin<quint64>(quint64(zeros.size()), bytes - done);
    if (!writeAll(fd, zeros.constData(), chunk, done, error)) {
      ok = false;
      break;
    }
    done += chunk;
  }
  ::fsync(fd);
  ::close(fd);
  return ok;
}

//--- Полное форматирование: затирание нулями диапазона [offset, offset+bytes)
//    перед созданием ФС. Пишем блоками, чтобы работали прогресс и отмена; уже
//    затирать нечего — цель здесь и есть затирание, откат не делается.
//    Прогресс отдаётся через stageProgress (done, total) — байты нужны GUI для
//    скорости и ETA: затирание десятков ГиБ длится минуты. ---
bool wipeRange(const QString &devicePath, quint64 offset, quint64 bytes, quint64 expectedRdev,
               const std::function<void(quint64, quint64)> &stageProgress,
               const std::function<bool()> &cancelled, QString *error, bool *wasCancelled)
{
  if (wasCancelled != nullptr) {
    *wasCancelled = false;
  }
  if (bytes == 0) {
    return true;
  }

  const QByteArray encodedPath = QFile::encodeName(devicePath);
  //--- O_DIRECT: затирание идёт мимо страничного кэша, поэтому отмена не ждёт
  //    сброса многогигабайтного грязного пакета (на USB 2.0 это минуты).
  //    Если носитель/ядро не поддерживает прямой ввод-вывод — откат на буферный ---
  int fd = ::open(encodedPath.constData(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_DIRECT);
  bool direct = fd >= 0;
  if (fd < 0) {
    fd = ::open(encodedPath.constData(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    direct = false;
  }
  if (fd < 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Failed to open device for writing: %1")
                   .arg(QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

  //--- Тот же жёсткий контур, что и у writeAt: блочность и идентичность rdev ---
  struct stat deviceStat {};
  if (::fstat(fd, &deviceStat) != 0 || !S_ISBLK(deviceStat.st_mode)) {
    ::close(fd);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Not a block device: %1").arg(devicePath);
    }
    return false;
  }
  if (expectedRdev != 0 && quint64(deviceStat.st_rdev) != expectedRdev) {
    ::close(fd);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Device identity mismatch: %1").arg(devicePath);
    }
    return false;
  }

  //--- O_DIRECT требует кратности логическому сектору у смещения и размера,
  //    включая хвостовой write. Размер раздела планировщик выравнивает всегда,
  //    но на всякий случай при некратности переоткрываем буферно ---
  if (direct) {
    int logicalSector = 0;
    if (::ioctl(fd, BLKSSZGET, &logicalSector) != 0 || logicalSector <= 0) {
      logicalSector = 512;
    }
    const quint64 sector = quint64(logicalSector);
    if ((offset % sector) != 0 || (bytes % sector) != 0) {
      ::close(fd);
      fd = ::open(encodedPath.constData(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
      direct = false;
      if (fd < 0 || ::fstat(fd, &deviceStat) != 0 || !S_ISBLK(deviceStat.st_mode)
          || (expectedRdev != 0 && quint64(deviceStat.st_rdev) != expectedRdev)) {
        if (fd >= 0) {
          ::close(fd);
        }
        if (error != nullptr) {
          *error = QCoreApplication::translate("lufus", "Failed to open device for writing: %1")
                       .arg(devicePath);
        }
        return false;
      }
    }
  }

  //--- Для O_DIRECT буфер и смещение должны быть выровнены на сектор.
  //    Физический сектор может быть 4096 — берём 1 МиБ: он всегда выровнен ---
  const quint64 blockBytes = quint64(1024 * 1024);
  void *raw = nullptr;
  if (::posix_memalign(&raw, 4096, size_t(blockBytes)) != 0 || raw == nullptr) {
    ::close(fd);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Failed to allocate the wipe buffer");
    }
    return false;
  }
  std::memset(raw, 0, size_t(blockBytes));
  const char *zeros = static_cast<const char *>(raw);

  quint64 done = 0;
  bool ok = true;
  bool aborted = false;
  while (done < bytes) {
    if (cancelled() ) {
      aborted = true;
      if (wasCancelled != nullptr) {
        *wasCancelled = true;
      }
      break;
    }
    const quint64 chunk = qMin<quint64>(blockBytes, bytes - done);
    if (!writeAll(fd, zeros, chunk, offset + done, error)) {
      ok = false;
      break;
    }
    done += chunk;
    if (stageProgress != nullptr) {
      stageProgress(done, bytes);
    }
  }

  //--- При O_DIRECT сбрасывать нечего; при буферном режиме и отмене не ждём
  //    сброса многогигабайтного кэша — цель затирания лишь уничтожить данные.
  //    fsync только при нормальном завершении буферного варианта ---
  if (ok && !aborted && !direct) {
    ::fsync(fd);
  }
  ::free(raw);
  ::close(fd);
  return ok;
}

//--- Обратное чтение после записи. Сверяем только то, что писали сами
//    (таблицы разделов, готовые образы разделов) и валидность ФС разделов.
//    Возвращает false, если проверка не прошла или была отменена. ---
bool verifyWritten(const WriteJob &job, const QVector<WriteVerifier::Region> &regions,
                   const QVector<WriteVerifier::FilesystemProbe> &probes,
                   const IsoWriter::ProgressFn &progress, const IsoWriter::CancelFn &cancelled,
                   IsoWriter::Result *result)
{
  if (!job.verifyAfterWrite || (regions.isEmpty() && probes.isEmpty())) {
    return true;
  }

  const QString verifying =
      QCoreApplication::translate("lufus::IsoWriter", "Verifying written data...");
  if (progress != nullptr) {
    progress(IsoWriter::Stage{97, verifying, WriteStage::Verifying});
  }
  const auto onProgress = [&progress, &verifying](quint64 done, quint64 total) {
    if (progress != nullptr && total > 0) {
      progress(IsoWriter::Stage{97 + int((2 * done) / total), verifying, WriteStage::Verifying});
    }
  };

  const WriteVerifier::Result verified =
      WriteVerifier::verify(job.devicePath, regions, probes, onProgress, cancelled, job.deviceRdev);
  if (verified.cancelled) {
    return false;
  }
  if (!verified.ok) {
    result->error = verified.error;
    return false;
  }

  result->verified = true;
  result->bytesVerified = verified.bytesVerified;
  result->log.append(QCoreApplication::translate("lufus::IsoWriter", "Verification passed: %1 bytes")
                         .arg(verified.bytesVerified));
  return true;
}

} // namespace

std::vector<IsoExtractor::Transform> IsoWriter::extractorTransforms(
    const QList<TransformAction> &actions)
{
  std::vector<IsoExtractor::Transform> transforms;
  transforms.reserve(size_t(actions.size()));

  for (const TransformAction &action : actions) {
    if (action.type == TransformAction::Type::PatchRegistry) {
      continue;
    }
    if (action.type == TransformAction::Type::InjectUnattend && action.injectIntoBootWim) {
      continue;
    }

    IsoExtractor::Transform transform;
    switch (action.type) {
    case TransformAction::Type::InjectFile:
    case TransformAction::Type::InjectUnattend:
      transform.type = IsoExtractor::TransformType::Inject;
      break;
    case TransformAction::Type::ReplaceFile:
      transform.type = IsoExtractor::TransformType::Replace;
      break;
    case TransformAction::Type::DeleteFile:
      transform.type = IsoExtractor::TransformType::Delete;
      break;
    case TransformAction::Type::RenameFile:
      transform.type = IsoExtractor::TransformType::Rename;
      transform.newPath = action.newName;
      break;
    case TransformAction::Type::PatchRegistry:
      break;
    }
    transform.targetPath = action.targetPath;
    transform.content = action.content;
    transforms.push_back(transform);
  }

  return transforms;
}

QString IsoWriter::partitionPath(const QString &devicePath, int index, QString *error)
{
  if (devicePath.isEmpty() || !devicePath.startsWith(QLatin1String("/dev/"))) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Invalid device path: %1").arg(devicePath);
    }
    return QString();
  }
  if (index < 1 || index > 4) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Invalid partition index: %1").arg(index);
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

bool IsoWriter::writeAt(const QString &devicePath, const quint64 offset, const QByteArray &data,
                        QString *error, const quint64 expectedRdev)
{
  //--- O_NOFOLLOW: симлинк в конце пути не принимаем, блочность проверяем по
  //    fstat уже открытого дескриптора — без гонки между stat() и open() ---
  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Failed to open device for writing: %1").arg(QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

  struct stat deviceStat {};
  if (::fstat(fd, &deviceStat) != 0 || !S_ISBLK(deviceStat.st_mode)) {
    ::close(fd);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter", "Not a block device: %1").arg(devicePath);
    }
    return false;
  }
  //--- Идентичность устройства: узел, подменённый после ревалидации, не пройдёт ---
  if (expectedRdev != 0 && quint64(deviceStat.st_rdev) != expectedRdev) {
    ::close(fd);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Device identity mismatch: %1").arg(devicePath);
    }
    return false;
  }

  const bool ok = writeAll(fd, data.constData(), quint64(data.size()), offset, error);
  ::fsync(fd);
  ::close(fd);

  if (!ok && error != nullptr) {
    *error = QCoreApplication::translate("lufus::IsoWriter", "Failed to write data to %1: %2").arg(devicePath, *error);
  }
  return ok;
}

bool IsoWriter::cleanupCancelledWrite(const WriteJob &job, QStringList *log)
{
  const auto note = [log](const QString &line) {
    if (log != nullptr) {
      log->append(line);
    }
  };

  //--- Сначала размонтирование: писать в носитель с активными ФС нельзя.
  //    Ошибку не считаем фатальной — чистим настолько, насколько возможно ---
  const MountGuard::Result unmounted =
      MountGuard::unmountAll(job.devicePath, [&note](const QString &line) { note(line); });
  if (!unmounted.ok) {
    note(QCoreApplication::translate("lufus::IsoWriter",
             "Warning: could not unmount the device before cleanup: %1").arg(unmounted.error));
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    note(QCoreApplication::translate("lufus::IsoWriter",
             "Warning: failed to determine device size for cleanup: %1").arg(job.devicePath));
    return false;
  }

  //--- Обнуляем начало (MBR/GPT + загрузочный код) и конец (резервная GPT):
  //    частично записанный образ перестаёт быть загрузочным, а «пустой»
  //    носитель в начале/конце — очевидный след отмены ---
  const quint64 chunk = 1024 * 1024;
  const QByteArray zeros(int(chunk), '\0');
  QString error;
  const quint64 startSize = qMin<quint64>(chunk, diskBytes);
  bool ok = writeAt(job.devicePath, 0, zeros.left(int(startSize)), &error, job.deviceRdev);
  if (!ok) {
    note(QCoreApplication::translate("lufus::IsoWriter",
             "Warning: failed to wipe the start of the device: %1").arg(error));
  }
  if (ok && diskBytes > startSize) {
    const quint64 tailSize = qMin<quint64>(chunk, diskBytes - chunk);
    ok = writeAt(job.devicePath, diskBytes - tailSize, zeros.left(int(tailSize)), &error, job.deviceRdev);
    if (!ok) {
      note(QCoreApplication::translate("lufus::IsoWriter",
               "Warning: failed to wipe the end of the device: %1").arg(error));
    }
  }

  if (ok) {
    note(QCoreApplication::translate("lufus::IsoWriter",
             "Cancelled write cleaned up: the first and last 1 MiB were wiped, "
             "the partial image is not bootable"));
  } else {
    note(QCoreApplication::translate("lufus::IsoWriter",
             "Warning: the device may contain a partial write and was not cleaned up"));
  }
  return ok;
}

IsoWriter::TableSet IsoWriter::buildTables(const IsoLayout &layout, const QString &imagePath,
                                           QString *error, const bool syslinuxBios)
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
      //--- Настоящий ESP (не единый Windows-том) в MBR — тип 0xEF: прошивка
      //    ищет EFI-раздел по этому типу. Единый Windows-том остаётся FAT32 LBA ---
      entry.type = (partition.isEsp && !partition.wholeContent)
                       ? quint8(0xEF)
                       : PartitionTable::mbrTypeFor(partition.kind);
      entry.firstLba = partition.firstLba;
      entry.sectors = partition.sectors;
      mbrParts.append(entry);
    }
    tables.primary = PartitionTable::buildMbr(mbrParts, false);
  } else {
    QVector<GptPartition> gptParts;
    for (const PlannedPartition &partition : layout.partitions) {
      GptPartition entry;
      //--- Единственный Windows-том помечен isEsp, но в GPT остаётся Basic Data:
      //    иначе Setup не назначает ему букву (см. gptTypeGuidFor) ---
      entry.typeGuid =
          PartitionTable::gptTypeGuidFor(partition.kind,
                                         partition.isEsp && !partition.wholeContent);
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
  if (layout.target == TargetSystem::Bios) {
    //--- Linux Live с Syslinux: гибридный MBR образа (isohdpfx) — это код isolinux,
    //    который ищет isolinux.bin в ISO-раскладке. После распаковки на FAT32 он
    //    падает с «isolinux.bin missing or corrupt». Вместо него пишем цепной MBR
    //    из поставки syslinux: он передаёт управление VBR активного раздела,
    //    который ставит `syslinux --install`. ---
    QByteArray bootstrap;
    if (syslinuxBios) {
      bootstrap = SyslinuxTool::mbrBootstrap(layout.scheme == PartitionScheme::Gpt);
    }
    if (bootstrap.size() == 440 && tables.primary.size() >= 512) {
      QByteArray table = tables.primary.left(512);
      table.replace(0, 440, bootstrap);
      table[510] = char(0x55);
      table[511] = char(0xAA);
      tables.primary.replace(0, 512, table);
    } else if (layout.hybridMbrAvailable) {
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
  }

  if (tables.primary.isEmpty()) {
    return fail(QCoreApplication::translate("lufus", "Failed to build the partition table"));
  }

  if (error != nullptr) {
    error->clear();
  }
  return tables;
}

QString IsoWriter::preflight(const WriteJob &job, const IsoImageInfo *isoInfo)
{
  if (job.mode != WriteMode::Iso) {
    return QCoreApplication::translate("lufus", "Job is not in ISO mode");
  }
  const QFileInfo image(job.imagePath);
  if (!image.exists() || !image.isFile()) {
    return QCoreApplication::translate("lufus", "Image not found: %1").arg(job.imagePath);
  }
  if (job.devicePath.isEmpty() || !job.devicePath.startsWith(QLatin1String("/dev/"))) {
    return QCoreApplication::translate("lufus::IsoWriter", "Invalid device path: %1").arg(job.devicePath);
  }
  if (!QFileInfo::exists(job.devicePath)) {
    return QCoreApplication::translate("lufus", "Device not found: %1").arg(job.devicePath);
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    return QCoreApplication::translate("lufus", "Failed to determine device size: %1").arg(job.devicePath);
  }

  quint64 contentBytes = image.size();
  if (isoInfo != nullptr && isoInfo->valid) {
    contentBytes = IsoImage::contentBytes(*isoInfo);
  }
  const quint64 uefiBootBytes =
      job.target == TargetSystem::Uefi
          ? (job.isWindows && job.windowsInstallExceeds4GiB ? IsoLayoutPlanner::kUefiNtfsBytes
                                                            : IsoLayoutPlanner::kEspBytes)
          : 0;
  const quint64 needed =
      IsoLayoutPlanner::contentPartitionBytes(contentBytes + job.persistenceBytes, diskBytes,
                                              job.transformReserveBytes)
      + IsoLayoutPlanner::kAlignment
      + uefiBootBytes;
  if (needed >= diskBytes) {
    return QCoreApplication::translate("lufus", "Device is too small: about %1 MB needed, %2 MB available")
        .arg(needed / (1024 * 1024))
        .arg(diskBytes / (1024 * 1024));
  }

  return QString();
}

IsoWriter::Result IsoWriter::run(const WriteJob &job, const ProgressFn &progress, const CancelFn &cancelled,
                                 const LogFn &logLine)
{
  Result result;

  //--- Живая трансляция: строка идёт и в журнал итога, и сразу в GUI ---
  const auto emitLog = [&result, &logLine](const QString &line) {
    result.log.append(line);
    if (logLine != nullptr) {
      logLine(line);
    }
  };

  const auto step = [&progress, &emitLog](int percent, WriteStage kind, const QString &message) {
    emitLog(message);
    if (progress != nullptr) {
      progress(Stage{percent, message, kind});
    }
  };

  const auto isCancelled = [&cancelled]() { return cancelled != nullptr && cancelled(); };
  //--- Носитель уже изменён (первый байт перезаписан): при отмене чистим края ---
  bool deviceTouched = false;
  const auto abort = [&result, isCancelled, &deviceTouched, &job, &emitLog]() {
    result.ok = false;
    if (isCancelled()) {
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufus", "Write cancelled");
      if (deviceTouched) {
        QStringList cleanupLog;
        cleanupCancelledWrite(job, &cleanupLog);
        for (const QString &line : cleanupLog) {
          emitLog(line);
        }
      }
    }
    return result;
  };

  //--- Этап 1: читаем образ и проверяем носитель ---
  step(0, WriteStage::Analysing, QCoreApplication::translate("lufus", "Reading image: %1").arg(job.imagePath));

  //--- Advanced format: на 4Kn разметка всё равно пишется в 512-байтовых LBA.
  //    Сектор 0/1/2 таблицы не кратен 4096, и ядро может отвергнуть запись.
  //    Честно предупреждаем: для 4Kn надёжнее DD или стирание. ---
  if (job.sectorSize == 4096) {
    step(1, WriteStage::Analysing, QCoreApplication::translate("lufus::IsoWriter",
                 "Warning: the device reports 4096-byte logical sectors (4Kn); the partition "
                 "table is written in 512-byte LBA and the write may be rejected"));
  }

  QString isoError;
  const IsoImageInfo isoInfo = IsoImage::inspect(job.imagePath, &isoError);
  if (!isoInfo.valid) {
    result.error = isoError;
    return result;
  }
  step(2, WriteStage::Analysing, QCoreApplication::translate("lufus", "ISO9660 image: label \u00ab%1\u00bb, size %2 bytes, bootable: %3")
              .arg(isoInfo.volumeLabel.isEmpty() ? QCoreApplication::translate("lufus", "no label") : isoInfo.volumeLabel)
              .arg(IsoImage::contentBytes(isoInfo))
              .arg(isoInfo.bootable ? QCoreApplication::translate("lufus", "yes") : QCoreApplication::translate("lufus", "no")));

  const QString preflightError = preflight(job, &isoInfo);
  if (!preflightError.isEmpty()) {
    result.error = preflightError;
    return result;
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    result.error = QCoreApplication::translate("lufus", "Failed to determine device size");
    return result;
  }

  //--- Этап 2: план разметки. Резерв под модификации образа входит в расчёт:
  //    иначе раздел с содержимым может оказаться теснее, чем нужно носителю ---
  IsoLayout layout = IsoLayoutPlanner::plan(job.scheme, job.target, job.fileSystem, job.clusterSize,
                                            diskBytes, IsoImage::contentBytes(isoInfo), isoInfo.bootable,
                                            isoInfo.hybrid, job.transformReserveBytes, job.volumeLabel,
                                            job.isWindows, isoInfo.isLive, job.persistenceBytes,
                                            job.windowsInstallExceeds4GiB,
                                            isoInfo.isLive ? Persistence::kindFor(isoInfo.distroId)
                                                           : PersistenceKind::None,
                                            isoInfo);
  result.layout = layout;
  for (const QString &note : layout.notes) {
    step(5, WriteStage::Analysing, note);
  }
  for (const QString &warning : layout.warnings) {
    step(5, WriteStage::Analysing, QCoreApplication::translate("lufus", "Warning: %1").arg(warning));
  }
  if (!layout.ok()) {
    result.error = layout.warnings.join(QStringLiteral(" "));
    return result;
  }

  //--- Этап 3: размонтирование носителя ---
  if (isCancelled()) {
    return abort();
  }
  step(8, WriteStage::Unmounting, QCoreApplication::translate("lufus", "Unmounting device %1").arg(job.devicePath));
  const MountGuard::Result unmount = MountGuard::unmountAll(job.devicePath, [&emitLog](const QString &line) {
    emitLog(line);
  });
  if (!unmount.ok) {
    result.error = unmount.error;
    return result;
  }

  //--- Этап 3.5: затирание начала диска. До первого раздела остаются подписи
  //    ISO9660/UDF/ФС от прошлых записей; прошивка или Windows Setup могут
  //    принять носитель за оптический диск («media driver is missing»). ---
  quint64 firstPartitionLba = 0;
  for (const PlannedPartition &partition : layout.partitions) {
    if (partition.firstLba > 0 && (firstPartitionLba == 0 || partition.firstLba < firstPartitionLba)) {
      firstPartitionLba = partition.firstLba;
    }
  }
  if (firstPartitionLba == 0) {
    firstPartitionLba = IsoLayoutPlanner::kAlignment / GptLayout::kSectorSize;
  }
  const quint64 wipeBytes = firstPartitionLba * GptLayout::kSectorSize;
  step(9, WriteStage::WritingPartitionTable, QCoreApplication::translate("lufus::IsoWriter",
              "Clearing the beginning of the device (%1 KiB)...").arg(wipeBytes / 1024));
  deviceTouched = true;  //--- wipe — первая запись в носитель ---
  if (!wipeDiskStart(job.devicePath, wipeBytes, &result.error)) {
    return result;
  }

  //--- Этап 4: таблица разделов ---
  QString tableError;
  //--- Linux Live с Syslinux/isolinux в BIOS: в LBA0 пойдёт цепной MBR syslinux,
  //    а не гибридный MBR образа (иначе BIOS ищет isolinux.bin в ISO-раскладке) ---
  const QString liveBootloader = isoInfo.bootloader.toLower();
  const bool syslinuxBios = job.target == TargetSystem::Bios && isoInfo.isLive
                            && (liveBootloader == QLatin1String("syslinux")
                                || liveBootloader == QLatin1String("isolinux"));
  const TableSet tables = buildTables(layout, job.imagePath, &tableError, syslinuxBios);
  if (tables.isEmpty()) {
    result.error = tableError;
    return result;
  }
  if (!writeAt(job.devicePath, 0, tables.primary, &result.error, job.deviceRdev)) {
    return result;
  }
  if (!tables.backup.isEmpty() && !writeAt(job.devicePath, tables.backupOffset, tables.backup, &result.error, job.deviceRdev)) {
    return result;
  }
  //--- Таблица записана байтами: просим ядро перечитать её, иначе разделы не появятся ---
  if (!rereadPartitionTable(job.devicePath, &result.error)) {
    return result;
  }
  step(20, WriteStage::WritingPartitionTable, QCoreApplication::translate("lufus", "Partition table written (%1, %2 bytes)")
             .arg(job.scheme == PartitionScheme::Gpt ? QCoreApplication::translate("lufus", "GPT") : QCoreApplication::translate("lufus", "MBR"))
             .arg(tables.primary.size()));

  //--- Что писали сами — то и прочитаем обратно при проверке: байты таблиц
  //    разделов и готовые образы разделов (UEFI:NTFS). Содержимое ФС
  //    распаковывается библиотекой, поэтому его проверяем по сигнатуре ФС. ---
  QVector<WriteVerifier::Region> verifyRegions;
  QVector<WriteVerifier::FilesystemProbe> verifyProbes;
  const QString liveBootloaderVerify = isoInfo.bootloader.toLower();
  const bool grubBiosVerify = job.target == TargetSystem::Bios && isoInfo.isLive
                              && liveBootloaderVerify == QLatin1String("grub");
  if (!grubBiosVerify) {
    verifyRegions.append(
        {0, tables.primary, QCoreApplication::translate("lufus::IsoWriter", "partition table")});
  }
  if (!tables.backup.isEmpty()) {
    verifyRegions.append({tables.backupOffset, tables.backup,
                          QCoreApplication::translate("lufus::IsoWriter", "backup partition table")});
  }

  //--- Этап 5: создание ФС и распаковка содержимого по разделам ---
  const int partitionCount = layout.partitions.size();
  //--- BIOS-загрузчик Linux Live: модули (Syslinux/GRUB) копируются на
  //    смонтированный раздел, а загрузочный сектор ставится после
  //    размонтирования. Для GRUB сохраняем и ФС: grub-install нужно видеть
  //    файловую систему (search.fs_uuid в core.img). ---
  QString biosInstallPartition;
  QString biosInstallDirectory;
  FileSystemKind biosInstallFilesystem = FileSystemKind::Fat32;
  bool biosInstallPending = false;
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
    step(base, WriteStage::WritingFilesystem, QCoreApplication::translate("lufus::IsoWriter", "Partition %1/%2: %3 (%4)")
                .arg(i + 1)
                .arg(partitionCount)
                .arg(partition.devicePath, partitionSchemeName(layout.scheme)));

    if (!waitForPartitionNode(partition.devicePath, &result.error)) {
      return result;
    }

    //--- Готовый образ раздела (UEFI:NTFS): пишем байтами, без mkfs и
    //    распаковки — образ уже содержит FAT-ФС с загрузчиком. ---
    if (partition.rawImage) {
      QFile raw(QStringLiteral(":/uefi/uefi-ntfs.img"));
      if (!raw.open(QIODevice::ReadOnly)) {
        result.error = QCoreApplication::translate("lufus::IsoWriter",
            "Cannot read the UEFI:NTFS boot image from resources");
        return result;
      }
      const QByteArray blob = raw.readAll();
      if (quint64(blob.size()) > partition.sizeBytes) {
        result.error = QCoreApplication::translate("lufus::IsoWriter",
            "UEFI:NTFS boot image (%1 bytes) does not fit into the partition (%2 bytes)")
            .arg(blob.size()).arg(partition.sizeBytes);
        return result;
      }
      step(base + 10, WriteStage::Writing, QCoreApplication::translate("lufus::IsoWriter",
                   "Writing the UEFI:NTFS bootloader (%1 bytes)...").arg(blob.size()));
      if (!writeAt(job.devicePath, partition.offsetBytes, blob, &result.error, job.deviceRdev)) {
        return result;
      }
      verifyRegions.append({partition.offsetBytes, blob,
                            QCoreApplication::translate("lufus::IsoWriter", "UEFI:NTFS bootloader")});
      result.bytesWritten += partition.sizeBytes;
      continue;
    }

    //--- Раздел мог быть автоматически примонтирован udev/udisks после reread.
    //    Форматирование примонтированного раздела недопустимо (ядро продолжит
    //    работать со старой ФС) — поэтому неудача размонтирования фатальна ---
    const MountGuard::Result unmountPart = MountGuard::unmountAll(job.devicePath, [&emitLog](const QString &line) {
      emitLog(line);
    });
    if (!unmountPart.ok) {
      result.error = unmountPart.error;
      return result;
    }

    FilesystemFormatter::Request format;
    format.devicePath = partition.devicePath;
    format.kind = partition.kind;
    format.label = partition.label;
    format.sectorSize = job.sectorSize != 0 ? job.sectorSize : 512;
    //--- Кластер не меньше сектора: на 4Kn FAT32 с кластером < 4096 mkfs отвергнет ---
    format.clusterSize = partition.kind == FileSystemKind::Fat32
                             ? qMax<quint32>(format.sectorSize, qMin<quint32>(4096, job.clusterSize))
                             : job.clusterSize;

    //--- Полное форматирование: затираем область раздела нулями до mkfs.
    //    Отмена между блоками; прогресс держим внутри окна раздела ---
    if (job.fullFormat) {
      step(base + 1, WriteStage::Wiping, QCoreApplication::translate("lufus::IsoWriter",
                   "Full format: wiping partition %1 (%2)...")
                   .arg(partition.devicePath, formatSize(partition.sizeBytes)));
      const auto wipeProgress = [&progress, base](quint64 done, quint64 total) {
        if (progress != nullptr) {
          const int inner = total > 0 ? int((100 * done) / total) : 0;
          progress(Stage{base + 1 + (2 * inner) / 100,
                         QCoreApplication::translate("lufus::IsoWriter", "Full format: wiping the partition..."),
                         WriteStage::Wiping, done, total});
        }
      };
      bool wipeCancelled = false;
      const bool wiped = wipeRange(job.devicePath, partition.offsetBytes, partition.sizeBytes,
                                   job.deviceRdev, wipeProgress, isCancelled, &result.error, &wipeCancelled);
      if (wipeCancelled) {
        return abort();
      }
      if (!wiped) {
        return result;
      }
    }

    const FilesystemFormatter::Result formatted = FilesystemFormatter::run(
        format, [&emitLog](const QString &line) { emitLog(line); }, isCancelled);
    if (!formatted.ok) {
      result.error = formatted.error;
      return abort();
    }

    //--- После mkfs ядру может потребоваться время, чтобы увидеть новую ФС.
    //    Особенно важно для persistence-раздела, который монтируется сразу. ---
    const QString settle = QStandardPaths::findExecutable(QStringLiteral("udevadm"));
    if (!settle.isEmpty()) {
      QProcess process;
      process.start(settle, {QStringLiteral("settle")});
      process.waitForFinished(5000);
    }

    verifyProbes.append({partition.offsetBytes, partition.kind, partition.name});

    if (!partition.extractContent) {
      //--- live-boot persistence: раздел уже размечен ext4 с меткой `persistence`;
      //    остаётся смонтировать его и положить `persistence.conf` (`/ union`) ---
      if (partition.kind == FileSystemKind::Ext4 && partition.label == Persistence::partitionLabel()) {
        step(base + 4, WriteStage::Mounting, QCoreApplication::translate("lufus::IsoWriter",
                     "Mounting persistence partition %1...").arg(partition.devicePath));
        QString pMountError;
        const QString pMountPoint = MountGuard::createTempDir(QStringLiteral("lufus-mnt-"), &pMountError);
        if (pMountPoint.isEmpty()) {
          result.error = pMountError;
          return result;
        }
        const MountGuard::Result pMounted =
            MountGuard::mount(partition.devicePath, pMountPoint, partition.kind,
                              [&emitLog](const QString &line) { emitLog(line); });
        if (!pMounted.ok) {
          QDir(pMountPoint).rmdir(pMountPoint);
          result.error = pMounted.error;
          return result;
        }
        step(base + 14, WriteStage::WritingFilesystem, QCoreApplication::translate("lufus::IsoWriter",
                     "Creating the persistence config (%1)...").arg(Persistence::liveBootConfigName()));
        const Persistence::Result prepared =
            Persistence::prepareLiveBoot(pMountPoint,
                                         [&emitLog](const QString &line) { emitLog(line); },
                                         isCancelled);
        MountGuard::unmount(pMountPoint, true);
        QDir(pMountPoint).rmdir(pMountPoint);
        if (prepared.cancelled) {
          return abort();
        }
        if (!prepared.ok) {
          result.error = prepared.error;
          return result;
        }
      }
      result.bytesWritten += partition.sizeBytes;
      continue;
    }

    //--- ESP берёт только каталог EFI: целиком образ туда не помещается.
    //    Исключение — Windows-единый том (wholeContent): он сам помечен как ESP,
    //    но несёт весь образ, поэтому префикс пустой ---
    const QString prefix = partition.isEsp && !partition.wholeContent ? QStringLiteral("EFI") : QString();

    step(base + 4, WriteStage::Mounting, QCoreApplication::translate("lufus::IsoWriter",
                 "Mounting partition %1...").arg(partition.devicePath));
    QString mountError;
    const QString mountPoint = MountGuard::createTempDir(QStringLiteral("lufus-mnt-"), &mountError);
    if (mountPoint.isEmpty()) {
      result.error = mountError;
      return result;
    }

    const MountGuard::Result mounted =
        MountGuard::mount(partition.devicePath, mountPoint, partition.kind,
                          [&emitLog](const QString &line) { emitLog(line); });
    if (!mounted.ok) {
      QDir(mountPoint).rmdir(mountPoint);
      result.error = mounted.error;
      return result;
    }

    //--- Файловые модификации (appraiserres, unattend на носитель) выполняются
    //    вместе с распаковкой: тот же проход, тот же префикс каталога ---
    const std::vector<IsoExtractor::Transform> transforms = extractorTransforms(job.transforms);
    const auto extractorLog = [&emitLog](const QString &line) { emitLog(line); };
    step(base + 8, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                 "Extracting image contents to partition %1...").arg(partition.devicePath));
    //--- Байтовый прогресс распаковки: как при затирании, GUI считает скорость и ETA.
    //    Якорь — размер файла образа: ISO9660/UDF хранят файлы без сжатия, поэтому
    //    распакованное содержимое не больше образа, и «X of Y» читается как
    //    «распаковано от образа», а не «заполнено от раздела». Размер раздела (чаще
    //    больше) давал бы ETA в разы завышенным и почти неподвижные проценты. ---
    const quint64 extractTotal = quint64(QFileInfo(job.imagePath).size());
    const auto extractProgress = [&progress, base, extractTotal](quint64 done, quint64) {
      if (progress != nullptr) {
        const int inner = extractTotal > 0
                              ? qBound(0, int((100 * done) / extractTotal), 100)
                              : 0;
        progress(Stage{base + 8 + (11 * inner) / 100,
                       QCoreApplication::translate("lufus::IsoWriter", "Extracting image contents..."),
                       WriteStage::CopyingFiles, done, extractTotal});
      }
    };
    const IsoExtractor::Result extracted =
        transforms.empty()
            ? IsoExtractor::extract(job.imagePath, mountPoint, extractorLog, prefix, job.fileSystem,
                                    isCancelled, extractProgress)
            : IsoExtractor::extractWithTransforms(job.imagePath, mountPoint, transforms,
                                                  extractorLog, prefix, job.fileSystem, isCancelled,
                                                  extractProgress);
    if (!extracted.ok) {
      result.error = extracted.error;
      MountGuard::unmount(mountPoint, true);
      QDir(mountPoint).rmdir(mountPoint);
      return abort();
    }

    //--- Правки в WIM выполняются на примонтированном носителе и до
    //    размонтирования: hive и unattend возвращаются в образ на месте.
    //    Для Windows-единого тома (isEsp + wholeContent) правки нужны, поэтому
    //    исключаем только чистый ESP, куда уходит лишь каталог EFI ---
    const bool isContentPartition = !(partition.isEsp && !partition.wholeContent);
    const bool patchWim = isContentPartition
                          && WindowsCustomizer::needsWimTools(job.transforms);

    //--- Расширенная метка тома (autorun.inf + иконка): косметика для
    //    Проводника Windows. Только на контентном разделе; при сбое —
    //    предупреждение в журнал, запись продолжается (как в Rufus). ---
    if (job.extendedLabel && isContentPartition) {
      if (isCancelled()) {
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return abort();
      }
      QString autorunError;
      if (AutorunFiles::write(mountPoint, partition.label, &autorunError)) {
        step(base + 9, WriteStage::CopyingFiles,
             QCoreApplication::translate("lufus::IsoWriter",
                                         "Extended label files written (autorun.inf)"));
      } else {
        step(base + 9, WriteStage::CopyingFiles,
             QCoreApplication::translate("lufus::IsoWriter",
                                         "Warning: failed to write extended label files: %1")
                 .arg(autorunError));
      }
    }

    if (patchWim) {
      if (isCancelled()) {
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return abort();
      }
      step(base + 12, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                   "Applying Windows modifications to the boot image..."));
      const WindowsApplier::Result applied =
          WindowsApplier::applyWimActions(job.transforms, mountPoint, extractorLog, isCancelled);
      if (applied.cancelled) {
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return abort();
      }
      if (!applied.ok) {
        result.error = applied.error;
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return result;
      }
      for (const QString &warning : applied.warnings) {
        result.warnings << warning;
      }
      step(base + 18, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                   "Windows modifications applied: %1 image(s) patched").arg(applied.patchedWims));
    }

    //--- Persistence (casper): файл с ext4 в корне контентного раздела и
    //    токен `persistent` в командной строке ядра. Casper 20.04+/Mint 20+
    //    ищет файл с именем `writable` (см. Persistence::storeFileName);
    //    старое имя `casper-rw` — только для раздела с такой меткой. ---
    const PersistenceKind persistenceKind = isoInfo.isLive
                                                ? Persistence::kindFor(isoInfo.distroId)
                                                : PersistenceKind::None;
    const bool persistenceEnabled =
        isContentPartition && job.persistenceBytes > 0 && persistenceKind == PersistenceKind::Casper;
    if (persistenceEnabled) {
      if (isCancelled()) {
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return abort();
      }
      step(base + 14, WriteStage::WritingFilesystem, QCoreApplication::translate("lufus::IsoWriter",
                   "Creating the persistence file (%1, %2)...")
                   .arg(Persistence::storeFileName())
                   .arg(job.persistenceBytes / (1024 * 1024)));
      const Persistence::Result store =
          Persistence::createStore(mountPoint, job.persistenceBytes,
                                   [&emitLog](const QString &line) { emitLog(line); },
                                   isCancelled);
      if (store.cancelled) {
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return abort();
      }
      if (!store.ok) {
        result.error = store.error;
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
        return result;
      }
    }

    // Патчим загрузочные конфиги под актуальную метку тома (Linux Live)
    {
      QString isoLabel = isoInfo.volumeLabel;
      if (isoLabel.isEmpty()) {
        isoLabel = job.volumeLabel;
      }
      QString mediaLabel = FilesystemFormatter::sanitizedLabel(partition.kind, partition.label);
      const QString persistenceToken = job.persistenceBytes > 0 && isContentPartition
                                           ? Persistence::kernelToken(persistenceKind)
                                           : QString();
      BootConfigPatcher::Result patchRes = BootConfigPatcher::patch(
          mountPoint, isoLabel, mediaLabel,
          [&emitLog](const QString &line) { emitLog(line); }, persistenceToken);
      if (patchRes.filesPatched > 0) {
        step(base + 19, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                     "Patched boot configs: %1 file(s)").arg(patchRes.filesPatched));
      }
    }

    //--- BIOS-загрузчик Linux Live (Syslinux/isolinux/GRUB): модули копируются
    //    на раздел, пока он смонтирован. Сам загрузочный сектор пишется после
    //    размонтирования, иначе загрузчик не получит монопольный доступ. ---
    if (isContentPartition && job.target == TargetSystem::Bios && isoInfo.isLive) {
      BootloaderInstaller::Input boot;
      boot.distroId = isoInfo.distroId;
      boot.bootloader = isoInfo.bootloader;
      boot.target = job.target;
      boot.fileSystem = partition.kind;
      boot.mountPoint = mountPoint;
      boot.partitionPath = partition.devicePath;
      boot.diskPath = job.devicePath;

      const auto bootLog = [&emitLog](const QString &line) { emitLog(line); };
      QString skipReason;
      if (BootloaderInstaller::supports(boot, &skipReason)) {
        const BootloaderInstaller::Result staged = BootloaderInstaller::stage(boot, bootLog, isCancelled);
        if (staged.cancelled) {
          MountGuard::unmount(mountPoint, true);
          QDir(mountPoint).rmdir(mountPoint);
          return abort();
        }
        if (!staged.ok) {
          result.error = staged.error;
          MountGuard::unmount(mountPoint, true);
          QDir(mountPoint).rmdir(mountPoint);
          return result;
        }
        if (staged.applied) {
          biosInstallPartition = partition.devicePath;
          biosInstallDirectory = staged.directory;
          biosInstallPending = true;
          biosInstallFilesystem = partition.kind;
          step(base + 13, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                       "BIOS bootloader files staged"));
        } else {
          step(base + 13, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                       "Warning: BIOS bootloader files were not staged"));
        }
      } else if (!skipReason.isEmpty()) {
        result.warnings << skipReason;
        step(base + 13, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter", "Warning: %1").arg(skipReason));
      }
    }

    //--- Сброс кэша на носитель и НЕленивое размонтирование. `umount -l`
    //    возвращает управление немедленно и не ждёт, пока драйвер ФС
    //    зафиксирует метаданные: у NTFS остаётся несинхронный $MFTMirr и
    //    «грязный» том, из-за чего Windows Setup не читает установочные файлы
    //    («A media driver your computer needs is missing»). Даём sync время и
    //    размонтируем честно; отложенно — только аварийный откат. ---
    step(base + 5, WriteStage::Unmounting, QCoreApplication::translate("lufus::IsoWriter",
                 "Flushing data to the device..."));

    QProcess sync;
    sync.start(QStringLiteral("sync"), {QStringLiteral("-f"), mountPoint});
    const bool synced = sync.waitForFinished(30 * 60 * 1000);
    if (!synced && sync.state() != QProcess::NotRunning) {
      sync.kill();
      sync.waitForFinished(2000);
    }

    MountGuard::Result unmounted = MountGuard::unmount(mountPoint, false);
    if (!unmounted.ok) {
      step(base + 5, WriteStage::Unmounting, QCoreApplication::translate("lufus::IsoWriter",
                   "Warning: clean unmount failed (%1), falling back to lazy unmount").arg(unmounted.error));
      unmounted = MountGuard::unmount(mountPoint, true);
    }
    QDir(mountPoint).rmdir(mountPoint);

    if (!synced) {
      step(base + 5, WriteStage::Unmounting, QCoreApplication::translate("lufus", "Warning: failed to flush partition data to the device"));
    }
    if (!unmounted.ok) {
      result.error = unmounted.error;
      return result;
    }

    //--- Раздел размонтирован: можно ставить BIOS-загрузочный сектор ---
    if (biosInstallPending && biosInstallPartition == partition.devicePath) {
      biosInstallPending = false;
      if (isCancelled()) {
        return abort();
      }
      BootloaderInstaller::Input boot;
      boot.distroId = isoInfo.distroId;
      boot.bootloader = isoInfo.bootloader;
      boot.partitionPath = partition.devicePath;
      boot.diskPath = job.devicePath;
      boot.fileSystem = biosInstallFilesystem;
      boot.directory = biosInstallDirectory;
      const auto bootLog = [&emitLog](const QString &line) { emitLog(line); };
      step(base + 16, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                   "Installing the BIOS boot sector..."));
      const BootloaderInstaller::Result installed =
          BootloaderInstaller::installBootSector(boot, bootLog, isCancelled);
      if (installed.cancelled) {
        return abort();
      }
      if (!installed.ok) {
        result.error = installed.error;
        return result;
      }
      step(base + 17, WriteStage::CopyingFiles, QCoreApplication::translate("lufus::IsoWriter",
                   "BIOS boot sector installed"));
    }

    emitLog(IsoExtractor::describe(extracted));
    result.bytesWritten += extracted.bytes > 0 ? extracted.bytes : partition.sizeBytes;
    step(base + 20, WriteStage::CopyingFiles, QCoreApplication::translate("lufus", "Partition %1 ready: %2").arg(i + 1).arg(IsoExtractor::describe(extracted)));

    if (partition.isEsp && extracted.files == 0) {
      result.warnings << QCoreApplication::translate("lufus", "Image has no EFI directory: UEFI boot may not work");
      step(base + 22, WriteStage::CopyingFiles, QCoreApplication::translate("lufus", "Warning: image has no EFI directory, UEFI boot may not work"));
    }
  }

  //--- Этап 6: сброс буферов и итог ---
  step(95, WriteStage::Finalising, QCoreApplication::translate("lufus", "Flushing device buffers"));
  flushDeviceBuffers(job.devicePath);

  if (!verifyWritten(job, verifyRegions, verifyProbes, progress, cancelled, &result)) {
    return abort();
  }

  step(100, WriteStage::Done, QCoreApplication::translate("lufus", "Done: %1 partitions, %2 bytes written")
               .arg(layout.partitions.size())
               .arg(result.bytesWritten));
  result.ok = true;
  return result;
}

IsoWriter::Result IsoWriter::runFormat(const WriteJob &job, const ProgressFn &progress, const CancelFn &cancelled,
                                       const LogFn &logLine)
{
  Result result;

  //--- Живая трансляция: строка идёт и в журнал итога, и сразу в GUI ---
  const auto emitLog = [&result, &logLine](const QString &line) {
    result.log.append(line);
    if (logLine != nullptr) {
      logLine(line);
    }
  };

  const auto step = [&progress, &emitLog](int percent, WriteStage kind, const QString &message) {
    emitLog(message);
    if (progress != nullptr) {
      progress(Stage{percent, message, kind});
    }
  };

  const auto isCancelled = [&cancelled]() { return cancelled != nullptr && cancelled(); };
  //--- Носитель уже изменён (первый байт перезаписан): при отмене чистим края ---
  bool deviceTouched = false;
  const auto abort = [&result, isCancelled, &deviceTouched, &job, &emitLog]() {
    result.ok = false;
    if (isCancelled()) {
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufus", "Write cancelled");
      if (deviceTouched) {
        QStringList cleanupLog;
        cleanupCancelledWrite(job, &cleanupLog);
        for (const QString &line : cleanupLog) {
          emitLog(line);
        }
      }
    }
    return result;
  };

  //--- ФС ограничена читаемыми Windows (как в Rufus Non bootable) ---
  if (job.fileSystem == FileSystemKind::Ext4) {
    result.error = QCoreApplication::translate("lufus::IsoWriter",
        "ext4 is not available in non-bootable mode: choose FAT32, NTFS or exFAT");
    return result;
  }

  step(5, WriteStage::Analysing, QCoreApplication::translate("lufus::IsoWriter", "Preparing the device for formatting"));

  //--- Advanced format: см. комментарий в run() — 4Kn и 512-байтовые LBA ---
  if (job.sectorSize == 4096) {
    step(5, WriteStage::Analysing, QCoreApplication::translate("lufus::IsoWriter",
                 "Warning: the device reports 4096-byte logical sectors (4Kn); the partition "
                 "table is written in 512-byte LBA and the write may be rejected"));
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    result.error = QCoreApplication::translate("lufus", "Failed to determine device size: %1").arg(job.devicePath);
    return result;
  }

  IsoLayout layout = IsoLayoutPlanner::planFormat(job.scheme, job.fileSystem, job.clusterSize,
                                                  diskBytes, job.volumeLabel);
  result.layout = layout;
  for (const QString &note : layout.notes) {
    step(6, WriteStage::Analysing, note);
  }
  for (const QString &warning : layout.warnings) {
    step(6, WriteStage::Analysing, QCoreApplication::translate("lufus", "Warning: %1").arg(warning));
  }
  if (!layout.ok()) {
    result.error = layout.warnings.join(QStringLiteral(" "));
    return result;
  }

  const PlannedPartition &partition = layout.partitions.first();

  //--- FAT32 требует минимум 65525 кластеров: с крупным кластером маленький
  //    носитель mkfs.vfat -F 32 не примет — предупреждаем заранее ---
  if (job.fileSystem == FileSystemKind::Fat32 && job.clusterSize != 0) {
    const quint64 clusters = partition.sizeBytes / job.clusterSize;
    if (clusters < 65525) {
      step(6, WriteStage::Analysing, QCoreApplication::translate("lufus::IsoWriter",
                 "Warning: the device is too small for FAT32 with a %1 KB cluster "
                 "(fewer than 65525 clusters), mkfs.vfat may refuse the format")
                 .arg(job.clusterSize / 1024));
    }
  }

  step(12, WriteStage::Unmounting, QCoreApplication::translate("lufus", "Unmounting device %1").arg(job.devicePath));
  const MountGuard::Result unmounted =
      MountGuard::unmountAll(job.devicePath, [&emitLog](const QString &line) { emitLog(line); });
  if (!unmounted.ok) {
    result.error = unmounted.error;
    return result;
  }
  if (isCancelled()) {
    return abort();
  }

  step(16, WriteStage::WritingPartitionTable, QCoreApplication::translate("lufus::IsoWriter", "Clearing the partition table area"));
  deviceTouched = true;  //--- wipe — первая запись в носитель ---
  if (!wipeDiskStart(job.devicePath, partition.offsetBytes, &result.error)) {
    return result;
  }

  QString tableError;
  //--- Пустой imagePath и target Uefi: без гибридного MBR и кода загрузчика ---
  const TableSet tables = buildTables(layout, QString(), &tableError, false);
  if (tables.isEmpty()) {
    result.error = tableError;
    return result;
  }
  if (!writeAt(job.devicePath, 0, tables.primary, &result.error, job.deviceRdev)) {
    return result;
  }
  if (!tables.backup.isEmpty()) {
    if (!writeAt(job.devicePath, tables.backupOffset, tables.backup, &result.error, job.deviceRdev)) {
      return result;
    }
  }
  if (!rereadPartitionTable(job.devicePath, &result.error)) {
    return result;
  }
  step(25, WriteStage::WritingPartitionTable, QCoreApplication::translate("lufus", "Partition table created"));

  QVector<WriteVerifier::Region> verifyRegions;
  QVector<WriteVerifier::FilesystemProbe> verifyProbes;
  verifyRegions.append(
      {0, tables.primary, QCoreApplication::translate("lufus::IsoWriter", "partition table")});
  if (!tables.backup.isEmpty()) {
    verifyRegions.append({tables.backupOffset, tables.backup,
                          QCoreApplication::translate("lufus::IsoWriter", "backup partition table")});
  }

  if (isCancelled()) {
    return abort();
  }

  QString pathError;
  const QString partitionDevice = partitionPath(job.devicePath, 1, &pathError);
  if (partitionDevice.isEmpty()) {
    result.error = pathError;
    return result;
  }
  if (!waitForPartitionNode(partitionDevice, &result.error)) {
    return result;
  }

  //--- Раздел мог быть автоматически примонтирован udev после reread ---
  const MountGuard::Result unmountPart =
      MountGuard::unmountAll(job.devicePath, [&emitLog](const QString &line) { emitLog(line); });
  if (!unmountPart.ok) {
    result.error = unmountPart.error;
    return result;
  }

  FilesystemFormatter::Request format;
  format.devicePath = partitionDevice;
  format.kind = job.fileSystem;
  format.label = partition.label;
  format.clusterSize = job.clusterSize;
  //--- Advanced format: mkfs считает кластер в секторах носителя (-s len/sector) ---
  format.sectorSize = job.sectorSize != 0 ? job.sectorSize : 512;

  //--- Полное форматирование: затираем область раздела нулями до mkfs.
  //    Ход — по процентам, отмена прерывает между блоками (уже стёртое не
  //    восстанавливаем: цель и есть затирание). Прогресс держим в 26–33%. ---
  if (job.fullFormat) {
    step(26, WriteStage::Wiping, QCoreApplication::translate("lufus::IsoWriter",
                 "Full format: wiping the partition (%1)...").arg(formatSize(partition.sizeBytes)));
    const auto wipeProgress = [&progress](quint64 done, quint64 total) {
      if (progress != nullptr) {
        const int inner = total > 0 ? int((100 * done) / total) : 0;
        progress(Stage{26 + (7 * inner) / 100,
                       QCoreApplication::translate("lufus::IsoWriter", "Full format: wiping the partition..."),
                       WriteStage::Wiping, done, total});
      }
    };
    bool wipeCancelled = false;
    const bool wiped = wipeRange(job.devicePath, partition.offsetBytes, partition.sizeBytes,
                                 job.deviceRdev, wipeProgress, isCancelled, &result.error, &wipeCancelled);
    if (wipeCancelled) {
      return abort();
    }
    if (!wiped) {
      return result;
    }
    step(33, WriteStage::WritingFilesystem, QCoreApplication::translate("lufus::IsoWriter",
                 "Full format: partition wiped"));
  }

  step(35, WriteStage::WritingFilesystem, QCoreApplication::translate("lufus::IsoWriter", "Creating %1...").arg(fileSystemName(job.fileSystem)));
  const FilesystemFormatter::Result formatted =
      FilesystemFormatter::run(format, [&emitLog](const QString &line) { emitLog(line); },
                               isCancelled);
  if (!formatted.ok) {
    result.error = formatted.error;
    return abort();
  }

  verifyProbes.append({partition.offsetBytes, partition.kind, partition.name});

  if (isCancelled()) {
    return abort();
  }

  //--- Расширенная метка тома (autorun.inf + иконка) — в свежий том, до
  //    финального flush. При сбое только предупреждение: формат и так удался. ---
  if (job.extendedLabel) {
    QString mountError;
    const QString mountPoint =
        MountGuard::createTempDir(QStringLiteral("lufus-mnt-"), &mountError);
    const auto formatLog = [&emitLog](const QString &line) { emitLog(line); };
    QString autorunError;
    if (mountPoint.isEmpty()) {
      autorunError = mountError;
    } else {
      const MountGuard::Result mounted =
          MountGuard::mount(partitionDevice, mountPoint, job.fileSystem, formatLog);
      if (!mounted.ok) {
        QDir(mountPoint).rmdir(mountPoint);
        autorunError = mounted.error;
      } else {
        if (AutorunFiles::write(mountPoint, partition.label, &autorunError)) {
          autorunError.clear();
        }
        MountGuard::unmount(mountPoint, true);
        QDir(mountPoint).rmdir(mountPoint);
      }
    }
    if (autorunError.isEmpty()) {
      step(40, WriteStage::CopyingFiles,
           QCoreApplication::translate("lufus::IsoWriter",
                                       "Extended label files written (autorun.inf)"));
    } else {
      step(40, WriteStage::CopyingFiles,
           QCoreApplication::translate("lufus::IsoWriter",
                                       "Warning: failed to write extended label files: %1")
               .arg(autorunError));
    }
  }

  result.bytesWritten = partition.sizeBytes;

  step(95, WriteStage::Finalising, QCoreApplication::translate("lufus", "Flushing device buffers"));
  flushDeviceBuffers(job.devicePath);

  if (!verifyWritten(job, verifyRegions, verifyProbes, progress, cancelled, &result)) {
    return abort();
  }

  step(100, WriteStage::Done, QCoreApplication::translate("lufus::IsoWriter", "Formatting complete: %1, %2")
                .arg(fileSystemName(job.fileSystem), formatSize(partition.sizeBytes)));
  result.ok = true;
  return result;
}

} // namespace lufus