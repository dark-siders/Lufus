//--- Полный CLI-режим записи: задание, проверки, прогресс без GUI ---
#include "cli/CliRunner.h"

#include "core/DeviceEnumerator.h"
#include "core/FilesystemFormatter.h"
#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/IsoLayout.h"
#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/MountInfo.h"
#include "core/Progress.h"
#include "core/RawWriter.h"
#include "core/RootAuthority.h"
#include "core/SystemDiskFilter.h"
#include "core/Types.h"
#include "core/windows/WindowsApplier.h"
#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WindowsToGoWriter.h"
#include "core/windows/WindowsUnattend.h"
#include "core/windows/WimTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStorageInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

#include <unistd.h>

namespace lufus {

namespace {

/// Флаг из обработчика сигнала. Сам обработчик не имеет права трогать Qt:
/// он только выставляет atomic, а QTimer в основном потоке замечает его и
/// отправляет воркеру команду отмены.
std::atomic<bool> g_signalRequested{false};

void onSignal(int)
{
  g_signalRequested.store(true);
}

WriteStage stageForKey(const QString &key)
{
  if (key == QLatin1String("analysing")) return WriteStage::Analysing;
  if (key == QLatin1String("unmounting")) return WriteStage::Unmounting;
  if (key == QLatin1String("partition_table")) return WriteStage::WritingPartitionTable;
  if (key == QLatin1String("filesystem")) return WriteStage::WritingFilesystem;
  if (key == QLatin1String("mounting")) return WriteStage::Mounting;
  if (key == QLatin1String("copying")) return WriteStage::CopyingFiles;
  if (key == QLatin1String("writing")) return WriteStage::Writing;
  if (key == QLatin1String("wiping")) return WriteStage::Wiping;
  if (key == QLatin1String("erasing")) return WriteStage::Erasing;
  if (key == QLatin1String("verifying")) return WriteStage::Verifying;
  if (key == QLatin1String("finalising")) return WriteStage::Finalising;
  if (key == QLatin1String("done")) return WriteStage::Done;
  if (key == QLatin1String("cancelled")) return WriteStage::Cancelled;
  if (key == QLatin1String("failed")) return WriteStage::Failed;
  return WriteStage::Idle;
}

QString normalizedWimMember(QString member)
{
  member.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (member.startsWith(QLatin1Char('/'))) {
    member.remove(0, 1);
  }
  return member;
}

} // namespace

CliRunner::CliRunner(const CliOptions &options, QObject *parent)
    : QObject(parent)
    , m_options(options)
{
}

CliRunner::~CliRunner()
{
  restoreSignalHandlers();
}

int CliRunner::run()
{
  g_signalRequested.store(false);
  return runInternal();
}

int CliRunner::runInternal()
{
  if (!m_options.error.isEmpty()) {
    printError(m_options.error, 1);
    return 1;
  }

  //--- Список редакций не требует носителя: это чтение WIM ---
  if (m_options.listEditions) {
    if (m_options.imagePath.isEmpty()) {
      printError(QCoreApplication::translate("lufus::CliRunner", "Option --list-editions requires --image"), 1);
      return 1;
    }
    const QFileInfo image(m_options.imagePath);
    if (!image.exists() || !image.isFile()) {
      printError(QCoreApplication::translate("lufus::CliRunner", "Image not found: %1").arg(m_options.imagePath), 2);
      return 2;
    }
    QString inspectError;
    const WindowsImageInfo info = WindowsImage::inspectIso(image.absoluteFilePath(), &inspectError);
    if (!inspectError.isEmpty()) {
      printError(inspectError, 2);
      return 2;
    }
    if (!info.isWindows || info.installImagePath.isEmpty()) {
      printError(QCoreApplication::translate("lufus::CliRunner", "The selected image is not a Windows installation image"), 2);
      return 2;
    }
    QString stageError;
    const int stageCode = stageWindowsImage(info, &stageError);
    if (stageCode != 0) {
      printError(stageError, stageCode);
      return stageCode;
    }
    printEditions();
    return 0;
  }

  if (m_options.devicePath.isEmpty()) {
    printError(QCoreApplication::translate("lufus::CliRunner", "No target device: use --device /dev/sdX"), 1);
    return 1;
  }

  const int deviceCode = probeDevice();
  if (deviceCode != 0) {
    return deviceCode;
  }

  WriteJob job;
  QString error;
  const int prepareCode = prepare(&job, &error);
  if (prepareCode != 0) {
    printError(error, prepareCode);
    return prepareCode;
  }

  //--- Пробный прогон: показываем задание и выходим, ничего не пишем ---
  if (m_options.dryRun) {
    printPlan(job);
    return 0;
  }

  const int confirmCode = confirmWrite(job);
  if (confirmCode != 0) {
    return confirmCode;
  }

  return execute(job);
}

int CliRunner::probeDevice()
{
  //--- Внутренние диски тоже перечисляем: иначе системный NVMe просто не
  //    попал бы в список, и защита не смогла бы его запретить ---
  DeviceEnumerator::Options probeOptions;
  probeOptions.includeInternal = true;
  const DeviceEnumerator::Result probe = DeviceEnumerator::probeDevices(probeOptions);
  if (!probe.error.isEmpty()) {
    printError(QCoreApplication::translate("lufus::CliRunner", "Device probe failed: %1").arg(probe.error), 5);
    return 5;
  }

  const QString canonical = QFileInfo(m_options.devicePath).canonicalFilePath();
  const DeviceInfo *target = nullptr;
  for (const DeviceInfo &device : probe.devices) {
    if (device.path == m_options.devicePath
        || (!canonical.isEmpty() && QFileInfo(device.path).canonicalFilePath() == canonical)) {
      target = &device;
      break;
    }
  }
  if (target == nullptr) {
    printError(QCoreApplication::translate("lufus::CliRunner", "Device is not in the system disk list: %1").arg(m_options.devicePath), 5);
    return 5;
  }

  m_device = *target;
  const QList<MountEntry> mounts = MountInfo::read();
  m_assessment = SystemDiskFilter::assess(m_device, mounts);

  if (m_assessment.isForbidden()) {
    printError(QCoreApplication::translate("lufus::CliRunner", "Write forbidden: %1").arg(m_assessment.reason), 5);
    return 5;
  }
  if (m_assessment.requiresConfirmation() && !m_options.allowInternal) {
    printError(QCoreApplication::translate("lufus::CliRunner", "Device requires confirmation: %1\nPass --allow-internal to confirm and write anyway.")
                   .arg(m_assessment.reason),
               5);
    return 5;
  }
  if (m_assessment.requiresConfirmation()) {
    printWarning(QCoreApplication::translate("lufus::CliRunner", "Writing to a device that requires confirmation: %1").arg(m_assessment.reason));
  }
  return 0;
}

int CliRunner::prepare(WriteJob *job, QString *error)
{
  job->mode = m_options.mode;
  job->devicePath = m_device.path;
  job->deviceModel = m_device.model;
  job->sectorSize = m_device.logicalSectorSize != 0 ? m_device.logicalSectorSize : 512;
  job->verifyAfterWrite = m_options.verify;

  const bool needsImage = job->mode != WriteMode::Format && job->mode != WriteMode::Erase;
  if (needsImage) {
    if (m_options.imagePath.isEmpty()) {
      *error = QCoreApplication::translate("lufus::CliRunner", "No image: use --image path/to/image.iso");
      return 1;
    }
    const QFileInfo image(m_options.imagePath);
    if (!image.exists() || !image.isFile()) {
      *error = QCoreApplication::translate("lufus::CliRunner", "Image not found: %1").arg(m_options.imagePath);
      return 2;
    }
    if (image.size() <= 0) {
      *error = QCoreApplication::translate("lufus::CliRunner", "Image is empty: %1").arg(m_options.imagePath);
      return 2;
    }
    job->imagePath = image.absoluteFilePath();
    job->imageSize = quint64(image.size());
  }

  if (m_device.size == 0) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Failed to determine device size: %1").arg(m_device.path);
    return 3;
  }

  switch (job->mode) {
  case WriteMode::DdRaw: {
    job->scheme = m_options.scheme;
    job->target = m_options.target;
    job->fileSystem = m_options.fileSystem;
    job->clusterSize = m_options.clusterSize != 0 ? m_options.clusterSize
                                                  : defaultClusterSize(m_options.fileSystem).bytes;

    RawWriter::Options rawOptions;
    rawOptions.imagePath = job->imagePath;
    rawOptions.devicePath = job->devicePath;
    rawOptions.verify = m_options.verify;
    const RawWriter::Limits limits = RawWriter::checkLimits(rawOptions);
    if (!limits.error.isEmpty()) {
      *error = limits.error;
      return 3;
    }
    if (!limits.deviceSizeKnown) {
      printWarning(QCoreApplication::translate("lufus::CliRunner", "The device size is unknown: the image size is not checked against it"));
    }
    printInfo(QCoreApplication::translate("lufus::CliRunner", "DD write: %1 (%2) → %3")
                  .arg(job->imagePath, formatSize(job->imageSize), job->devicePath));
    return 0;
  }

  case WriteMode::Format: {
    job->scheme = m_options.scheme;
    job->fileSystem = m_options.fileSystem;
    job->clusterSize = m_options.clusterSize != 0 ? m_options.clusterSize
                                                  : defaultClusterSize(m_options.fileSystem).bytes;
    job->volumeLabel = m_options.volumeLabel;
    job->fullFormat = m_options.fullFormat;
    job->extendedLabel = m_options.extendedLabel;

    const QString clusterError = validateCluster(job->fileSystem, job->clusterSize, job->sectorSize);
    if (!clusterError.isEmpty()) {
      *error = clusterError;
      return 1;
    }

    const IsoLayout layout = IsoLayoutPlanner::planFormat(
        job->scheme, job->fileSystem, job->clusterSize, m_device.size, job->volumeLabel);
    if (!layout.ok()) {
      *error = QCoreApplication::translate("lufus::CliRunner", "Cannot plan the partition layout on this device");
      return 3;
    }
    for (const QString &warning : layout.warnings) {
      printWarning(warning);
    }
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Non bootable: %1, %2, cluster %3 bytes, label \u00ab%4\u00bb")
                  .arg(partitionSchemeName(job->scheme), fileSystemName(job->fileSystem))
                  .arg(job->clusterSize)
                  .arg(job->volumeLabel.isEmpty() ? QStringLiteral("LUF") : job->volumeLabel));
    return 0;
  }

  case WriteMode::Erase:
    job->eraseRandom = m_options.eraseRandom;
    printWarning(QCoreApplication::translate("lufus::CliRunner", "Secure erase: the whole device %1 will be overwritten with %2")
                     .arg(job->devicePath,
                          m_options.eraseRandom ? QCoreApplication::translate("lufus::CliRunner", "random data") : QCoreApplication::translate("lufus::CliRunner", "zeros")));
    return 0;

  case WriteMode::WindowsToGo: {
    //--- WTG всегда GPT + UEFI + NTFS; ФС и метку выбирает писатель ---
    job->scheme = PartitionScheme::Gpt;
    job->target = TargetSystem::Uefi;
    job->fileSystem = FileSystemKind::Ntfs;
    job->clusterSize = 0;
    job->extendedLabel = false;
    job->fullFormat = false;
    job->persistenceBytes = 0;
    job->isWindows = true;

    QString inspectError;
    const WindowsImageInfo info = WindowsImage::inspectIso(job->imagePath, &inspectError);
    if (!inspectError.isEmpty()) {
      *error = inspectError;
      return 2;
    }
    return prepareWindowsToGo(job, info, error);
  }

  case WriteMode::Iso:
  default:
    return [&]() -> int {
      job->scheme = m_options.scheme;
      job->target = m_options.target;
      job->fileSystem = m_options.fileSystem;
      job->clusterSize = m_options.clusterSize != 0 ? m_options.clusterSize
                                                    : defaultClusterSize(m_options.fileSystem).bytes;
      job->volumeLabel = m_options.volumeLabel;
      job->fullFormat = m_options.fullFormat;
      job->persistenceBytes = m_options.persistenceBytes;
      job->extendedLabel = m_options.extendedLabel;

      const QString clusterError = validateCluster(job->fileSystem, job->clusterSize, job->sectorSize);
      if (!clusterError.isEmpty()) {
        *error = clusterError;
        return 1;
      }

      QString isoError;
      const IsoImageInfo isoInfo = IsoImage::inspect(job->imagePath, &isoError);
      if (!isoInfo.valid) {
        *error = isoError;
        return 2;
      }

      //--- Windows-образ: разметка зависит от isWindows/размера install.wim,
      //    даже если пользователь не просил модификаций ---
      QString winError;
      const WindowsImageInfo winInfo = WindowsImage::inspectIso(job->imagePath, &winError);
      if (winInfo.valid && winInfo.isWindows) {
        job->isWindows = true;
        job->windowsInstallExceeds4GiB = winInfo.installImageExceeds4GiB;
        printInfo(QCoreApplication::translate("lufus::CliRunner", "Windows image detected: %1").arg(WindowsImage::describe(winInfo)));
        if (m_options.windowsOptionsSet) {
          const int winCode = prepareWindows(job, winInfo, error);
          if (winCode != 0) {
            return winCode;
          }
          //--- Windows 11 не установится на этой машине без обхода проверок;
          //    если опции Windows заданы, а --win-bypass забыт, это почти
          //    всегда ошибка ввода, а не осознанный выбор ---
          if (!m_options.winBypass) {
            printWarning(QCoreApplication::translate(
                "lufus::CliRunner",
                "Hardware-check bypass is off: add --win-bypass to install Windows 11 "
                "without TPM, Secure Boot and RAM requirements"));
          }
        } else {
          printWarning(QCoreApplication::translate("lufus::CliRunner", "Windows options were not requested: the image will be written as is"));
        }
      }

      const QString preflightError = IsoWriter::preflight(*job, &isoInfo);
      if (!preflightError.isEmpty()) {
        *error = preflightError;
        return 3;
      }
      printInfo(QCoreApplication::translate("lufus::CliRunner", "ISO write: %1 (%2) → %3, %4, %5, %6")
                    .arg(job->imagePath, formatSize(job->imageSize), job->devicePath,
                         partitionSchemeName(job->scheme), targetSystemName(job->target),
                         fileSystemName(job->fileSystem)));
      return 0;
    }();
  }
}

int CliRunner::prepareWindows(WriteJob *job, const WindowsImageInfo &info, QString *error)
{
  UnattendOptions options;
  options.bypassHardwareChecks = m_options.winBypass;
  options.bypassOnlineAccount = !m_options.winUser.isEmpty();
  options.localUsername =
      m_options.winUser.isEmpty() ? QStringLiteral("User") : m_options.winUser;
  options.localPassword = m_options.winPassword;
  options.disableTelemetry = m_options.winTelemetry;
  options.applySkuSiPolicy = m_options.winSkuSiPolicy;

  QString validateError;
  if (!WindowsUnattend::validate(options, &validateError)) {
    *error = validateError;
    return 1;
  }

  const QString missingTools = WindowsApplier::missingReason();
  if (!missingTools.isEmpty()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Windows modifications are unavailable: %1").arg(missingTools);
    return 2;
  }

  WindowsCustomizer::Input input;
  input.unattendOpts = options;
  input.imageInfo = info;
  input.isoSize = qint64(job->imageSize);
  input.targetMediaSize = qint64(m_device.size);

  QString planError;
  const TransformPlan plan = WindowsCustomizer::buildPlan(input, &planError);
  if (!planError.isEmpty()) {
    *error = planError;
    return 2;
  }

  for (const QString &warning : plan.warnings) {
    printWarning(warning);
  }

  job->transforms = plan.actions;
  job->transformReserveBytes = WindowsCustomizer::reserveBytesFor(plan.actions);

  if (job->transforms.isEmpty()) {
    printWarning(QCoreApplication::translate("lufus::CliRunner", "Windows options produced no modifications: the image will be written as is"));
    return 0;
  }
  printInfo(QCoreApplication::translate("lufus::CliRunner", "Windows modifications: %1 action(s), about %2 reserved on the device")
                .arg(job->transforms.size())
                .arg(formatSize(job->transformReserveBytes)));
  return 0;
}

int CliRunner::prepareWindowsToGo(WriteJob *job, const WindowsImageInfo &info, QString *error)
{
  if (!info.valid || !info.isWindows || info.installImagePath.isEmpty()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "The selected image is not a Windows installation image");
    return 2;
  }

  UnattendOptions options;
  options.bypassOnlineAccount = !m_options.wtgNoBypass;
  options.localUsername =
      m_options.wtgUser.isEmpty() ? QStringLiteral("User") : m_options.wtgUser;
  options.localPassword = m_options.wtgPassword;
  options.disableTelemetry = m_options.wtgDisableTelemetry;
  options.bypassHardwareChecks = false;
  options.applySkuSiPolicy = false;

  if (options.bypassOnlineAccount) {
    QString validateError;
    if (!WindowsUnattend::validate(options, &validateError)) {
      *error = validateError;
      return 1;
    }
  }
  job->unattendOptions = options;
  job->wimIndex = m_options.wimIndex;

  const WtgLayout layout = WindowsToGoWriter::planLayout(m_device.size, info.contentSize);
  for (const QString &note : layout.notes) {
    printInfo(note);
  }
  for (const QString &warning : layout.warnings) {
    printWarning(warning);
  }
  if (!layout.ok()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Windows To Go needs a device of at least %1 (available %2)")
                 .arg(formatSize(WindowsToGoWriter::kMinDeviceBytes), formatSize(m_device.size));
    return 3;
  }

  if (job->wimIndex < 1) {
    QString stageError;
    const int stageCode = stageWindowsImage(info, &stageError);
    if (stageCode != 0) {
      *error = stageError;
      return stageCode;
    }
    printEditions();
    *error = QCoreApplication::translate("lufus::CliRunner", "No Windows edition selected: pass --wim-index (1-%1)")
                 .arg(m_editions.size());
    return 2;
  }

  if (!m_options.dryRun) {
    QString stageError;
    const int stageCode = stageWindowsImage(info, &stageError);
    if (stageCode != 0) {
      *error = stageError;
      return stageCode;
    }

    bool found = false;
    for (const WimImageInfo &edition : m_editions) {
      if (edition.index == job->wimIndex) {
        found = true;
        break;
      }
    }
    if (!found) {
      printEditions();
      *error = QCoreApplication::translate("lufus::CliRunner", "No Windows edition with index %1 in the image").arg(job->wimIndex);
      return 2;
    }
    job->stagedWimPath = m_stagedWimPath;
  }

  printInfo(QCoreApplication::translate("lufus::CliRunner", "Windows To Go: edition %1, ESP %2 + NTFS, GPT + UEFI")
                .arg(job->wimIndex)
                .arg(formatSize(WindowsToGoWriter::kEspBytes)));
  if (options.bypassOnlineAccount) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "First start: the local account \u00ab%1\u00bb will be created")
                  .arg(options.localUsername));
  } else {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "First start: OOBE account creation is not bypassed"));
  }
  return 0;
}

QString CliRunner::validateCluster(FileSystemKind kind, quint32 clusterSize, quint32 sectorSize) const
{
  FilesystemFormatter::Request request;
  //--- validate проверяет только префикс /dev/ и параметры ФС; раздел ещё
  //    неизвестен, поэтому передаём само устройство ---
  request.devicePath = m_device.path;
  request.kind = kind;
  request.clusterSize = clusterSize;
  request.sectorSize = sectorSize;
  return FilesystemFormatter::validate(request);
}

int CliRunner::stageWindowsImage(const WindowsImageInfo &info, QString *error)
{
  if (!m_editions.isEmpty() && !m_stagedWimPath.isEmpty()) {
    return 0;
  }

  if (info.installImagePath.isEmpty()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "The image has no install.wim/install.esd");
    return 2;
  }
  if (!WimTool::isAvailable()) {
    *error = WimTool::missingReason();
    return 2;
  }

  const QFileInfo image(m_options.imagePath);
  const QString imagePath = image.absoluteFilePath();
  if (!image.exists() || !image.isFile()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Image not found: %1").arg(m_options.imagePath);
    return 2;
  }

  const quint64 needed = info.installImageSize + 512ull * 1024ull * 1024ull;
  QString parentError;
  const QString parent = findStagingParent(needed, &parentError);
  if (parent.isEmpty()) {
    *error = parentError;
    return 2;
  }

  m_staging = std::make_unique<QTemporaryDir>(parent + QStringLiteral("/lufus-cli-XXXXXX"));
  if (!m_staging->isValid()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Failed to create a temporary directory in %1").arg(parent);
    return 2;
  }
  m_staging->setAutoRemove(true);

  printInfo(QCoreApplication::translate("lufus::CliRunner", "Extracting %1 for staging (this can take a while)...")
                .arg(info.installImagePath));

  const auto stageProgress = [this](quint64 done, quint64 total) {
    if (total == 0) {
      return;
    }
    const int percent = int((done * 100) / total);
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("progress"));
    event.insert(QStringLiteral("stage"), QStringLiteral("analysing"));
    event.insert(QStringLiteral("percent"), percent);
    event.insert(QStringLiteral("done"), double(done));
    event.insert(QStringLiteral("total"), double(total));
    event.insert(QStringLiteral("message"), QCoreApplication::translate("lufus::CliRunner", "Extracting the Windows image"));
    if (m_options.json) {
      printJson(event);
    } else if (!m_options.quiet) {
      printProgress(event);
    }
  };

  const IsoExtractor::Result extracted = IsoExtractor::extractSingleFile(
      imagePath, info.installImagePath, m_staging->path(),
      [this](const QString &line) {
        if (!m_options.quiet) {
          printInfo(line);
        }
      },
      [this]() { return cancelled(); }, stageProgress);

  finishProgressLine();
  if (cancelled()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "Write cancelled");
    return 130;
  }
  if (!extracted.ok) {
    *error = extracted.error;
    return 2;
  }

  const QString member = normalizedWimMember(info.installImagePath);
  m_stagedWimPath = m_staging->path() + QLatin1Char('/') + member;
  if (!QFileInfo::exists(m_stagedWimPath)) {
    *error = QCoreApplication::translate("lufus::CliRunner", "The extracted Windows image is missing: %1").arg(m_stagedWimPath);
    return 2;
  }

  QString listError;
  m_editions = WimTool::listImages(m_stagedWimPath, &listError);
  if (!listError.isEmpty()) {
    *error = listError;
    return 2;
  }
  if (m_editions.isEmpty()) {
    *error = QCoreApplication::translate("lufus::CliRunner", "No Windows editions were found in the image");
    return 2;
  }
  return 0;
}

QString CliRunner::findStagingParent(quint64 needed, QString *error) const
{
  const QStringList candidates{QFileInfo(m_options.imagePath).absolutePath(),
                               QStringLiteral("/var/tmp"), QDir::tempPath(),
                               QDir::homePath()};
  QString best;
  quint64 bestFree = 0;
  for (const QString &candidate : candidates) {
    if (candidate.isEmpty()) {
      continue;
    }
    const QStorageInfo storage(candidate);
    if (!storage.isValid() || !storage.isReady() || storage.isReadOnly()) {
      continue;
    }
    const QString fsType = QString::fromLatin1(storage.fileSystemType()).toLower();
    if (fsType == QLatin1String("vfat") || fsType == QLatin1String("fat")
        || fsType == QLatin1String("msdos") || fsType == QLatin1String("exfat")) {
      continue;   //--- FAT32 не держит install.wim больше 4 ГиБ ---
    }
    const quint64 free = quint64(storage.bytesAvailable());
    if (free > bestFree) {
      bestFree = free;
      best = candidate;
    }
    if (free >= needed) {
      return candidate;
    }
  }
  if (!best.isEmpty() && bestFree >= needed) {
    return best;
  }
  *error = QCoreApplication::translate("lufus::CliRunner", "No filesystem with enough space for the temporary WIM (%1 needed)")
               .arg(formatSize(needed));
  return QString();
}

int CliRunner::confirmWrite(const WriteJob &job)
{
  if (m_options.assumeYes) {
    return 0;
  }

  //--- Без терминала подтверждение получить неоткуда: молча писать нельзя ---
  if (::isatty(STDIN_FILENO) == 0) {
    printError(QCoreApplication::translate("lufus::CliRunner", "Refusing to write without --yes in a non-interactive session"), 5);
    return 5;
  }

  printWarning(QCoreApplication::translate("lufus::CliRunner", "All data on %1 will be destroyed permanently").arg(job.devicePath));
  QTextStream out(stdout);
  out << QCoreApplication::translate("lufus::CliRunner", "Type \"yes\" to continue: ");
  out.flush();

  QTextStream in(stdin);
  const QString answer = in.readLine().trimmed();
  if (answer.compare(QStringLiteral("yes"), Qt::CaseInsensitive) != 0) {
    printWarning(QCoreApplication::translate("lufus::CliRunner", "Cancelled"));
    return 130;
  }
  return 0;
}

int CliRunner::execute(const WriteJob &job)
{
  m_authority = new RootAuthority(this);
  QEventLoop loop;

  connect(m_authority, &RootAuthority::workerEvent, this, [this](const QJsonObject &event) {
    const QString type = event.value(QStringLiteral("event")).toString();
    if (type == QStringLiteral("progress")) {
      if (m_options.json) {
        printJson(event);
      } else if (!m_options.quiet) {
        printProgress(event);
      }
      return;
    }
    if (type == QStringLiteral("log")) {
      const QString message = event.value(QStringLiteral("message")).toString();
      if (m_options.json) {
        printJson(event);
      } else if (!m_options.quiet) {
        printInfo(message);
      }
      return;
    }
    if (type == QStringLiteral("done") || type == QStringLiteral("error")
        || type == QStringLiteral("cancelled") || type == QStringLiteral("unsupported")) {
      m_sawTerminalEvent = true;
      m_finalEvent = event;
      if (type == QStringLiteral("cancelled")) {
        m_cancelled = true;
      }
      if (m_options.json) {
        printJson(event);
      } else {
        finishProgressLine();
        if (type == QStringLiteral("done")) {
          printInfo(QCoreApplication::translate("lufus::CliRunner", "Write completed successfully"));
        } else if (type == QStringLiteral("cancelled")) {
          printWarning(QCoreApplication::translate("lufus::CliRunner", "Write cancelled"));
        } else {
          printError(event.value(QStringLiteral("message")).toString(), 4);
        }
      }
    }
  });

  connect(m_authority, &RootAuthority::finished, this,
          [this](const QString &error, const IsoWriter::Result &result, quint64 written) {
            if (!error.isEmpty() && m_fallbackError.isEmpty()) {
              m_fallbackError = error;
            }
            if (written > 0) {
              m_fallbackWritten = written;
            }
            if (result.cancelled) {
              m_cancelled = true;
            }
          });

  //--- processFinished приходит раньше, чем RootAuthority дочитывает последнюю
  //    строку stdout. Выходим из цикла через singleShot(0): к этому моменту
  //    завершающее событие уже разобрано ---
  connect(m_authority, &RootAuthority::processFinished, this,
          [this, &loop](int exitCode, bool crashed) {
            m_workerExitCode = exitCode;
            m_processCrashed = crashed;
            QTimer::singleShot(0, &loop, &QEventLoop::quit);
          });

  m_cancelTimer = new QTimer(this);
  m_cancelTimer->setInterval(200);
  connect(m_cancelTimer, &QTimer::timeout, this, [this]() {
    if (!g_signalRequested.load() || m_cancelRequested.load()) {
      return;
    }
    m_cancelRequested.store(true);
    finishProgressLine();
    printWarning(QCoreApplication::translate("lufus::CliRunner", "Cancelling the write..."));
    if (m_authority != nullptr) {
      m_authority->cancel();
    }
  });
  m_cancelTimer->start();
  installSignalHandlers();

  const RootAuthority::LaunchMode launchMode =
      (::geteuid() == 0) ? RootAuthority::LaunchMode::Direct
                         : RootAuthority::LaunchMode::Pkexec;
  m_authority->start(job, launchMode);
  loop.exec();

  m_cancelTimer->stop();
  restoreSignalHandlers();
  finishProgressLine();
  return reportResult();
}

int CliRunner::reportResult()
{
  if (m_cancelled || m_cancelRequested.load()) {
    return 130;
  }
  if (m_processCrashed) {
    return 4;
  }

  const QString type = m_finalEvent.value(QStringLiteral("event")).toString();
  if (type == QStringLiteral("done")) {
    return 0;
  }
  if (type == QStringLiteral("error") || type == QStringLiteral("unsupported")) {
    //--- Воркер уже вернул точный код: 2 — задание/образ, 3 — лимиты,
    //    4 — запись, 5 — защита носителя ---
    if (m_workerExitCode == 2 || m_workerExitCode == 3 || m_workerExitCode == 4
        || m_workerExitCode == 5) {
      return m_workerExitCode;
    }
    return 4;
  }
  if (m_workerExitCode >= 0) {
    return m_workerExitCode;
  }
  return m_fallbackError.isEmpty() ? 4 : 4;
}

void CliRunner::printPlan(const WriteJob &job)
{
  if (m_options.json) {
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("plan"));
    event.insert(QStringLiteral("mode"), writeModeName(job.mode));
    event.insert(QStringLiteral("image"), job.imagePath);
    event.insert(QStringLiteral("imageSize"), double(job.imageSize));
    event.insert(QStringLiteral("device"), job.devicePath);
    event.insert(QStringLiteral("deviceModel"), job.deviceModel);
    event.insert(QStringLiteral("deviceSize"), double(m_device.size));
    event.insert(QStringLiteral("scheme"), partitionSchemeName(job.scheme));
    event.insert(QStringLiteral("target"), targetSystemName(job.target));
    event.insert(QStringLiteral("filesystem"), fileSystemName(job.fileSystem));
    event.insert(QStringLiteral("clusterSize"), int(job.clusterSize));
    event.insert(QStringLiteral("label"), job.volumeLabel);
    event.insert(QStringLiteral("fullFormat"), job.fullFormat);
    event.insert(QStringLiteral("verify"), job.verifyAfterWrite);
    event.insert(QStringLiteral("persistenceBytes"), double(job.persistenceBytes));
    event.insert(QStringLiteral("eraseRandom"), job.eraseRandom);
    event.insert(QStringLiteral("extendedLabel"), job.extendedLabel);
    event.insert(QStringLiteral("windows"), job.isWindows);
    event.insert(QStringLiteral("transforms"), job.transforms.size());
    event.insert(QStringLiteral("transformReserveBytes"), double(job.transformReserveBytes));
    if (job.mode == WriteMode::WindowsToGo) {
      event.insert(QStringLiteral("wimIndex"), job.wimIndex);
      event.insert(QStringLiteral("stagedWimPath"), job.stagedWimPath);
      event.insert(QStringLiteral("bypassOnlineAccount"),
                   job.unattendOptions.bypassOnlineAccount);
      event.insert(QStringLiteral("localUsername"), job.unattendOptions.localUsername);
    }
    printJson(event);
    return;
  }

  printInfo(QCoreApplication::translate("lufus::CliRunner", "Mode:      %1").arg(writeModeName(job.mode)));
  if (!job.imagePath.isEmpty()) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Image:     %1 (%2)").arg(job.imagePath, formatSize(job.imageSize)));
  }
  printInfo(QCoreApplication::translate("lufus::CliRunner", "Device:    %1 %2 (%3)")
                .arg(job.devicePath, m_device.model, formatSize(m_device.size)));
  printInfo(QCoreApplication::translate("lufus::CliRunner", "Scheme:    %1, target %2")
                .arg(partitionSchemeName(job.scheme), targetSystemName(job.target)));
  printInfo(QCoreApplication::translate("lufus::CliRunner", "Filesystem:%1, cluster %2 bytes")
                .arg(fileSystemName(job.fileSystem))
                .arg(job.clusterSize));
  if (!job.volumeLabel.isEmpty()) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Label:     %1").arg(job.volumeLabel));
  }
  if (job.mode == WriteMode::Iso) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Verify:    %1").arg(job.verifyAfterWrite ? QCoreApplication::translate("lufus::CliRunner", "yes") : QCoreApplication::translate("lufus::CliRunner", "no")));
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Full format: %1")
                  .arg(job.fullFormat ? QCoreApplication::translate("lufus::CliRunner", "yes") : QCoreApplication::translate("lufus::CliRunner", "no")));
    if (job.persistenceBytes > 0) {
      printInfo(QCoreApplication::translate("lufus::CliRunner", "Persistence: %1").arg(formatSize(job.persistenceBytes)));
    }
  }
  if (job.mode == WriteMode::Erase) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Erase data: %1")
                  .arg(job.eraseRandom ? QCoreApplication::translate("lufus::CliRunner", "random") : QCoreApplication::translate("lufus::CliRunner", "zeros")));
  }
  if (job.mode == WriteMode::WindowsToGo) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Edition:   index %1").arg(job.wimIndex));
    printInfo(QCoreApplication::translate("lufus::CliRunner", "First start account: %1")
                  .arg(job.unattendOptions.bypassOnlineAccount
                           ? job.unattendOptions.localUsername
                           : QCoreApplication::translate("lufus::CliRunner", "not bypassed")));
  }
  if (job.isWindows && job.mode == WriteMode::Iso) {
    printInfo(QCoreApplication::translate("lufus::CliRunner", "Windows modifications: %1 action(s), reserve %2")
                  .arg(job.transforms.size())
                  .arg(formatSize(job.transformReserveBytes)));
  }
}

void CliRunner::printEditions()
{
  if (m_options.json) {
    QJsonArray editions;
    for (const WimImageInfo &image : m_editions) {
      QJsonObject entry;
      entry.insert(QStringLiteral("index"), image.index);
      entry.insert(QStringLiteral("name"), image.name);
      entry.insert(QStringLiteral("displayName"), image.displayName);
      entry.insert(QStringLiteral("description"), image.description);
      entry.insert(QStringLiteral("editionId"), image.editionId);
      entry.insert(QStringLiteral("build"), image.build);
      entry.insert(QStringLiteral("size"), double(image.totalBytes));
      editions.append(entry);
    }
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("editions"));
    event.insert(QStringLiteral("image"), m_options.imagePath);
    event.insert(QStringLiteral("editions"), editions);
    printJson(event);
    return;
  }

  printInfo(QCoreApplication::translate("lufus::CliRunner", "Windows editions in %1:").arg(m_options.imagePath));
  for (const WimImageInfo &image : m_editions) {
    QString line = QCoreApplication::translate("lufus::CliRunner", "  %1: %2")
                       .arg(image.index)
                       .arg(WimTool::friendlyEditionName(image));
    if (!image.displayName.isEmpty() && image.displayName != image.name) {
      line += QStringLiteral(" [%1]").arg(image.displayName);
    }
    if (image.build > 0) {
      line += QCoreApplication::translate("lufus::CliRunner", ", build %1").arg(image.build);
    }
    if (!image.defaultLanguage.isEmpty()) {
      line += QCoreApplication::translate("lufus::CliRunner", ", language %1").arg(image.defaultLanguage);
    }
    printInfo(line);
  }
}

void CliRunner::printInfo(const QString &message)
{
  finishProgressLine();
  if (m_options.json) {
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("log"));
    event.insert(QStringLiteral("message"), message);
    printJson(event);
    return;
  }
  QTextStream(stdout) << message << Qt::endl;
}

void CliRunner::printWarning(const QString &message)
{
  finishProgressLine();
  if (m_options.json) {
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("warning"));
    event.insert(QStringLiteral("message"), message);
    printJson(event);
    return;
  }
  QTextStream(stderr) << QCoreApplication::translate("lufus::CliRunner", "lufus: warning: ") << message << Qt::endl;
}

void CliRunner::printError(const QString &message, int code)
{
  finishProgressLine();
  if (m_options.json) {
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("error"));
    event.insert(QStringLiteral("message"), message);
    event.insert(QStringLiteral("code"), code);
    printJson(event);
    return;
  }
  QTextStream(stderr) << QCoreApplication::translate("lufus::CliRunner", "lufus: error: ") << message << Qt::endl;
}

void CliRunner::printJson(const QJsonObject &event)
{
  QTextStream(stdout) << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact))
                      << Qt::endl;
}

void CliRunner::printProgress(const QJsonObject &event)
{
  const WriteStage stage = stageForKey(event.value(QStringLiteral("stage")).toString());
  const QString name = writeStageName(stage);
  const int percentRaw = event.value(QStringLiteral("percent")).toInt(-1);
  quint64 done = quint64(event.value(QStringLiteral("done")).toDouble(0));
  const quint64 total = quint64(event.value(QStringLiteral("total")).toDouble(0));
  const quint64 speed = quint64(event.value(QStringLiteral("speed")).toDouble(0));
  const QString message = event.value(QStringLiteral("message")).toString();

  int percent = percentRaw;
  if (percent < 0 && total > 0) {
    percent = int((done * 100) / total);
  }

  QString line;
  if (percent >= 0) {
    line = QStringLiteral("[%1%] %2").arg(percent, 3).arg(name);
  } else {
    line = name;
  }
  if (!message.isEmpty()) {
    line += QStringLiteral(" — ") + message;
  } else if (total > 0 && stage == WriteStage::Writing) {
    line += QStringLiteral(" %1 of %2").arg(formatSize(done), formatSize(total));
    if (speed > 0) {
      line += QStringLiteral(" %1").arg(formatSpeed(speed));
    }
  }

  //--- Строка прогресса живёт в stderr: stdout остаётся чистым для журнала ---
  const QByteArray chunk = line.toUtf8();
  const int width = line.size();
  QByteArray padding;
  if (m_lastProgressWidth > width) {
    padding = QByteArray(m_lastProgressWidth - width, ' ');
  }

  QTextStream err(stderr);
  err << QLatin1Char('\r') << line << QString::fromLatin1(padding) << Qt::flush;
  m_lastProgressWidth = qMax(width, m_lastProgressWidth);
  m_progressActive = true;
  if (!m_progressTimer.isValid()) {
    m_progressTimer.start();
  }
}

void CliRunner::finishProgressLine()
{
  if (!m_progressActive) {
    return;
  }
  QTextStream err(stderr);
  err << QLatin1Char('\n') << Qt::flush;
  m_progressActive = false;
  m_lastProgressWidth = 0;
}

bool CliRunner::cancelled() const
{
  return m_cancelRequested.load() || g_signalRequested.load();
}

void CliRunner::installSignalHandlers()
{
  struct sigaction action {};
  action.sa_handler = &onSignal;
  sigemptyset(&action.sa_mask);
  action.sa_flags = 0;

  if (::sigaction(SIGINT, &action, &m_oldInt) != 0) {
    return;
  }
  if (::sigaction(SIGTERM, &action, &m_oldTerm) != 0) {
    ::sigaction(SIGINT, &m_oldInt, nullptr);
    return;
  }
  m_handlersInstalled = true;
}

void CliRunner::restoreSignalHandlers()
{
  if (!m_handlersInstalled) {
    return;
  }
  ::sigaction(SIGINT, &m_oldInt, nullptr);
  ::sigaction(SIGTERM, &m_oldTerm, nullptr);
  m_handlersInstalled = false;
}

} // namespace lufus
