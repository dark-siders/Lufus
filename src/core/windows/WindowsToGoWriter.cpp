#include "core/windows/WindowsToGoWriter.h"

#include "core/FilesystemFormatter.h"
#include "core/IsoExtractor.h"
#include "core/IsoWriter.h"
#include "core/MountGuard.h"
#include "core/PartitionTable.h"
#include "core/RawWriter.h"
#include "core/windows/BcdBcdboot.h"
#include "core/windows/BcdBuilder.h"
#include "core/windows/RegistryHive.h"
#include "core/windows/WimTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QXmlStreamWriter>
#include <QtGlobal>

#include <cerrno>
#include <cstring>
#include <memory>
#include <utility>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace lufus {

namespace {

constexpr quint64 kSectorSize = GptLayout::kSectorSize;
constexpr quint64 kAlignmentBytes = 1024ull * 1024ull;
constexpr quint64 kAlignmentSectors = kAlignmentBytes / kSectorSize;
constexpr quint64 kStagingMarginBytes = 512ull * 1024ull * 1024ull;

bool copyDirectory(const QString &sourceDir, const QString &targetDir,
                   const WindowsToGoWriter::CancelFn &cancelled,
                   const WindowsToGoWriter::LogFn &log, QString *error, int *fileCount,
                   quint64 *byteCount);

QString memberPath(const QString &path)
{
  QString member = path;
  member.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (member.startsWith(QLatin1Char('/'))) {
    member.remove(0, 1);
  }
  return member;
}

/// Путь с тем регистром, который записан на NTFS.
///
/// Индекс NTFS регистронезависим, а монтирование в Linux — нет: `sysprep` и
/// `Sysprep` дадут два разных пути, и `QDir::mkpath` создаст второй каталог
/// рядом с настоящим. Поэтому перед созданием/чтением каталогов и файлов
/// применённого образа идём по компонентам и ищем совпадение без учёта регистра.
QString resolvePathInsensitive(const QString &root, const QString &relative)
{
  QString current = root;
  const QStringList parts = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    const QDir dir(current);
    if (!dir.exists()) {
      return QString();
    }
    QString match;
    const QStringList entries = dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
      if (entry.compare(part, Qt::CaseInsensitive) == 0) {
        match = entry;
        break;
      }
    }
    if (match.isEmpty()) {
      return QString();
    }
    current += QLatin1Char('/') + match;
  }
  return current;
}

/// Снять флаг dirty сразу после сырой записи образа (`ntfsfix -d`).
///
/// Если том успели смонтировать в обход нас (devmon/udisks), ntfs3 копит
/// метаданные в памяти и помечает том грязным. Windows на «грязном» томе
/// запускает autochk, а на съёмном носителе это лишний повод упасть до OOBE.
/// Утилита короткая и безопасная на свежераспакованном томе; ошибка фатальна:
/// лучше остановиться, чем отдать заведомо нездоровый носитель.
bool clearDirtyFlag(const QString &partitionPath,
                    const WindowsToGoWriter::LogFn &log,
                    const WindowsToGoWriter::CancelFn &cancelled, QString *error)
{
  const auto logLine = [&](const QString &line) {
    if (log) {
      log(line);
    }
  };
  const QString tool = QStandardPaths::findExecutable(QStringLiteral("ntfsfix"));
  if (tool.isEmpty()) {
    logLine(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "ntfsfix was not found; the volume dirty flag was not reset"));
    return true;
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Clearing the NTFS dirty flag..."));
  QProcess process;
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start(tool, {QStringLiteral("-d"), partitionPath});
  if (!process.waitForStarted(10000)) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                           "Failed to start ntfsfix: %1")
                   .arg(process.errorString());
    }
    return false;
  }
  //--- Утилиту не убиваем: прерывание посреди записи метаданных оставит том
  //    в худшем состоянии, чем был. Отмену проверяем между срезами ожидания. ---
  while (!process.waitForFinished(200)) {
    if (cancelled && cancelled()) {
      if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(5000);
      }
      break;
    }
  }
  const QString output = QString::fromLocal8Bit(process.readAll()).trimmed();
  for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
    logLine(QStringLiteral("  %1").arg(line.trimmed()));
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "The NTFS partition is not usable after applying the image "
          "(ntfsfix exit code %1)")
                   .arg(process.exitCode());
    }
    return false;
  }
  return true;
}

/// Ждём, пока ядро и udev создадут узел раздела (как в IsoWriter)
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
    *error = QCoreApplication::translate("lufus", "partition did not appear in the system: %1")
                 .arg(partitionPath);
  }
  return false;
}

/// Извлечь bootmgfw.efi напрямую из WIM на ESP (фоллбэк, если apply не создал
/// структуру Windows\\Boot\\EFI на смонтированном NTFS).
QString extractBootmgfwFromWim(const QString &wimPath, int imageIndex,
                               const QString &ntfsMount, const QString &espMount,
                               const std::function<void(const QString &)> &logLine,
                               const std::function<bool()> &isCancelled,
                               QString *error)
{
  const QString espBootDir = espMount + QStringLiteral("/EFI/Microsoft/Boot");
  if (!QDir().mkpath(espBootDir)) {
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Failed to create EFI\\Microsoft\\Boot on ESP");
    return QString();
  }

  //--- Извлекаем bootmgfw.efi из образа: путь внутри WIM обычно
  //    /Windows/Boot/EFI/bootmgfw.efi ---
  const QString srcInWim = QStringLiteral("/Windows/Boot/EFI/bootmgfw.efi");
  const QString dstPath = espBootDir + QStringLiteral("/bootmgfw.efi");

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Extracting %1 from WIM image %2...")
              .arg(srcInWim, QString::number(imageIndex)));

  //--- Используем wimlib-imagex extract с --dest-dir (сохраняет структуру
  //    каталогов), затем перемещаем файл на нужное место ---
  QStringList args = {QStringLiteral("extract"), wimPath, QString::number(imageIndex),
                      srcInWim, QStringLiteral("--dest-dir=") + espBootDir};
  const QString wimlib = WimTool::executablePath();
  if (wimlib.isEmpty()) {
    if (error) *error = WimTool::missingReason();
    return QString();
  }

  QProcess proc;
  proc.start(wimlib, args);
  if (!proc.waitForStarted(5000)) {
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Failed to start wimlib-imagex");
    return QString();
  }
  while (!proc.waitForFinished(1000)) {
    if (isCancelled && isCancelled()) {
      proc.kill();
      proc.waitForFinished(2000);
      if (error) *error = QCoreApplication::translate("lufus", "Write cancelled");
      return QString();
    }
  }
  if (proc.exitCode() != 0) {
    const QString err = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Failed to extract bootmgfw.efi from WIM: %1")
                           .arg(err.isEmpty() ? proc.readAllStandardOutput() : err);
    return QString();
  }

  //--- Файл извлечён в espBootDir/Windows/Boot/EFI/bootmgfw.efi ---
  const QString extractedPath = espBootDir + QStringLiteral("/Windows/Boot/EFI/bootmgfw.efi");
  if (!QFileInfo::exists(extractedPath)) {
    //--- Иногда wimlib кладёт в другой подкаталог, ищем ---
    QDirIterator it(espBootDir, QStringList() << QStringLiteral("bootmgfw.efi"), QDir::Files,
                    QDirIterator::Subdirectories);
    bool found = false;
    while (it.hasNext()) {
      it.next();
      if (QFileInfo(it.filePath()).fileName() == QStringLiteral("bootmgfw.efi")) {
        if (it.filePath() != dstPath) {
          QFile::remove(dstPath);
          if (!QFile::rename(it.filePath(), dstPath)) {
            if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                            "Failed to move bootmgfw.efi to ESP");
            return QString();
          }
        }
        found = true;
        break;
      }
    }
    if (!found) {
      if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                      "bootmgfw.efi was not extracted to ESP");
      return QString();
    }
  } else {
    //--- Перемещаем из extractedPath в dstPath ---
    if (extractedPath != dstPath) {
      QFile::remove(dstPath);
      if (!QFile::rename(extractedPath, dstPath)) {
        if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                        "Failed to move bootmgfw.efi to ESP");
        return QString();
      }
    }
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Successfully extracted bootmgfw.efi to ESP"));
  return dstPath;
}

/// Извлечь полное дерево Windows\\Boot\\EFI из WIM на ESP (фоллбэк).
/// Нужно не только bootmgfw.efi: bootmgr, memtest, boot.stl, MUI-языки и
/// Resources лежат там же, и без них bootmgr может не показать меню.
QString extractBootTreeFromWim(const QString &wimPath, int imageIndex,
                               const QString &espMount,
                               const std::function<void(const QString &)> &logLine,
                               const std::function<bool()> &isCancelled,
                               QString *error)
{
  const QString espBootDir = espMount + QStringLiteral("/EFI/Microsoft/Boot");
  if (!QDir().mkpath(espBootDir)) {
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Failed to create EFI\\Microsoft\\Boot on ESP");
    return QString();
  }

  QTemporaryDir temp(QDir::tempPath() + QStringLiteral("/lufus-wtg-boot-XXXXXX"));
  if (!temp.isValid()) {
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Failed to create a temporary directory");
    return QString();
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Extracting Windows\\Boot\\EFI from WIM image %1...")
              .arg(imageIndex));

  QString extractError;
  if (!WimTool::extractPath(wimPath, imageIndex, QStringLiteral("/Windows/Boot/EFI"),
                            temp.path(), &extractError)) {
    if (error) *error = extractError;
    return QString();
  }

  const QString source = temp.path() + QStringLiteral("/Windows/Boot/EFI");
  if (!QFileInfo(source).isDir()) {
    if (error) *error = QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                    "Windows\\Boot\\EFI was not extracted from WIM");
    return QString();
  }

  int files = 0;
  quint64 bytes = 0;
  if (!copyDirectory(source, espBootDir, isCancelled, logLine, error, &files, &bytes)) {
    return QString();
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Successfully extracted the full boot tree to ESP"));
  return espBootDir + QStringLiteral("/bootmgfw.efi");
}

/// Извлечь шрифты загрузчика (Windows\\Boot\\Fonts) из WIM на ESP (фоллбэк).
bool extractFontsFromWim(const QString &wimPath, int imageIndex,
                         const QString &espMount,
                         const std::function<void(const QString &)> &logLine,
                         const std::function<bool()> &isCancelled,
                         QString *error)
{
  const QString espFontsDir = espMount + QStringLiteral("/EFI/Microsoft/Boot/Fonts");
  if (!QDir().mkpath(espFontsDir)) {
    return false;
  }

  QTemporaryDir temp(QDir::tempPath() + QStringLiteral("/lufus-wtg-fonts-XXXXXX"));
  if (!temp.isValid()) {
    return false;
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Extracting Windows\\Boot\\Fonts from WIM image %1...")
              .arg(imageIndex));

  QString extractError;
  if (!WimTool::extractPath(wimPath, imageIndex, QStringLiteral("/Windows/Boot/Fonts"),
                            temp.path(), &extractError)) {
    if (error) *error = extractError;
    return false;
  }

  const QString source = temp.path() + QStringLiteral("/Windows/Boot/Fonts");
  if (!QFileInfo(source).isDir()) {
    return false;
  }

  int files = 0;
  quint64 bytes = 0;
  //--- Копируем содержимое Fonts напрямую в EFI/Microsoft/Boot/Fonts:
  //    вложенного Fonts/Fonts быть не должно ---
  if (!copyDirectory(source, espFontsDir, isCancelled, logLine, error, &files, &bytes)) {
    return false;
  }

  logLine(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Successfully extracted fonts to ESP"));
  return true;
}

/// Ядро не перечитывает таблицу разделов само: нужен BLKRRPART (как в IsoWriter)
bool rereadPartitionTable(const QString &devicePath, QString *error)
{
  const int fd = ::open(QFile::encodeName(devicePath).constData(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::IsoWriter",
                                           "Failed to reread the partition table of %1: %2")
                   .arg(devicePath, QString::fromLocal8Bit(strerror(errno)));
    }
    return false;
  }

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
    *error = QCoreApplication::translate("lufus::IsoWriter",
                                         "Failed to reread the partition table of %1: %2")
                 .arg(devicePath, QString::fromLocal8Bit(strerror(savedErrno)));
  }
  return ok;
}

} // namespace

bool WindowsToGoWriter::isTrustedStagedWim(const QString &wimPath, quint64 expectedBytes)
{
  if (wimPath.isEmpty() || expectedBytes == 0) {
    return false;
  }
  const QFileInfo info(wimPath);
  if (!info.isAbsolute() || !info.isFile()) {
    return false;
  }
  if (static_cast<quint64>(info.size()) != expectedBytes) {
    return false;
  }
  bool ok = false;
  const uint owner = qEnvironmentVariable("PKEXEC_UID").toUInt(&ok);
  if (!ok) {
    return false;
  }
  struct stat st {};
  const QByteArray directory = QFile::encodeName(info.absolutePath());
  if (::stat(directory.constData(), &st) != 0 || !S_ISDIR(st.st_mode)) {
    return false;
  }
  return st.st_uid == owner;
}

namespace {

/// Каталог под временный WIM: достаточно места, ФС не FAT (файл > 4 ГиБ)
QString stagingParentFor(const QString &imagePath, quint64 requiredBytes, QString *error)
{
  const quint64 needed = requiredBytes + kStagingMarginBytes;
  QStringList candidates;
  const QString imageDir = QFileInfo(imagePath).absolutePath();
  if (!imageDir.isEmpty()) {
    candidates << imageDir;
  }
  candidates << QStringLiteral("/var/tmp") << QDir::tempPath() << QDir::homePath();

  quint64 bestFree = 0;
  QString bestPath;
  for (const QString &candidate : std::as_const(candidates)) {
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
      continue;
    }
    const quint64 free = quint64(storage.bytesAvailable());
    if (free > bestFree) {
      bestFree = free;
      bestPath = candidate;
    }
    if (free >= needed) {
      return candidate;
    }
  }

  if (error != nullptr) {
    if (bestPath.isEmpty()) {
      *error = QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "No filesystem with enough space for the temporary WIM (about %1 required)")
                   .arg(formatSize(needed));
    } else {
      *error = QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "Not enough free space for the temporary WIM: %1 required, %2 available in %3")
                   .arg(formatSize(needed), formatSize(bestFree), bestPath);
    }
  }
  return QString();
}

bool copyDirectory(const QString &sourceDir, const QString &targetDir,
                   const WindowsToGoWriter::CancelFn &cancelled,
                   const WindowsToGoWriter::LogFn &log, QString *error, int *fileCount,
                   quint64 *byteCount)
{
  int files = 0;
  quint64 bytes = 0;
  QDirIterator it(sourceDir, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    if (cancelled && cancelled()) {
      if (error != nullptr) {
        *error = QCoreApplication::translate("lufus", "Cancelled");
      }
      return false;
    }
    const QString source = it.next();
    const QString relative = source.mid(sourceDir.size() + 1);
    const QString target = targetDir + QLatin1Char('/') + relative;
    if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
      if (error != nullptr) {
        *error = QCoreApplication::translate("lufus", "Failed to create directory: %1")
                     .arg(QFileInfo(target).absolutePath());
      }
      return false;
    }
    QFile::remove(target);
    if (!QFile::copy(source, target)) {
      if (error != nullptr) {
        *error = QCoreApplication::translate("lufus", "Failed to copy %1 to %2")
                     .arg(source, target);
      }
      return false;
    }
    ++files;
    bytes += quint64(QFileInfo(source).size());
  }

  if (fileCount != nullptr) {
    *fileCount = files;
  }
  if (byteCount != nullptr) {
    *byteCount = bytes;
  }
  if (log) {
    log(QCoreApplication::translate("lufus::WindowsToGoWriter", "Copied %1 files (%2)")
            .arg(files)
            .arg(formatSize(bytes)));
  }
  return true;
}

}  // namespace

const WtgPartition *WtgLayout::esp() const
{
  for (const WtgPartition &partition : partitions) {
    if (partition.isEsp) {
      return &partition;
    }
  }
  return nullptr;
}

const WtgPartition *WtgLayout::windows() const
{
  for (const WtgPartition &partition : partitions) {
    if (!partition.isEsp) {
      return &partition;
    }
  }
  return nullptr;
}

quint64 WtgLayout::usedBytes() const
{
  quint64 bytes = 0;
  for (const WtgPartition &partition : partitions) {
    bytes += partition.sizeBytes;
  }
  return bytes;
}

QString WtgLayout::describe() const
{
  QStringList parts;
  for (const WtgPartition &partition : partitions) {
    parts << QStringLiteral("%1 (%2, %3)")
                 .arg(partition.name,
                      formatSize(partition.sizeBytes),
                      FilesystemFormatter::filesystemType(partition.kind));
  }
  return QCoreApplication::translate("lufus::WindowsToGoWriter", "GPT: %1")
      .arg(parts.join(QStringLiteral(", ")));
}

quint32 WindowsToGoWriter::clusterSizeFor(const quint32 sectorSize)
{
  //--- Не меньше 4 КиБ и не меньше логического сектора: 4 КиБ — минимум для
  //    4Kn и одновременно 76800 кластеров на 300-МиБ ESP (FAT32 требует
  //    не меньше 65525). Для NTFS это ещё и кластер по умолчанию у mkntfs на
  //    больших томах: с 1 КиБ wimlib применяет образ в разы медленнее. ---
  if (sectorSize <= kFormatClusterBytes) {
    return kFormatClusterBytes;
  }
  return sectorSize;
}

bool WindowsToGoWriter::fat32HasEnoughClusters(const quint64 partitionBytes,
                                                const quint32 clusterSize)
{
  return clusterSize != 0
      && (partitionBytes / clusterSize) >= FilesystemFormatter::kFat32MinClusters;
}

QString WindowsToGoWriter::bootLocaleFor(const QString &windowsRoot, const WimImageInfo &image)
{
  //--- Локаль в BCD — языковой тег Windows (xx-YY), а не имя локали glibc:
  //    «ru_RU.UTF-8» hivexsh запишет, но winload его не поймёт, а 7-bit
  //    ASCII дополнительно требует сам `hivexsh string:`. ---
  static const QRegularExpression localePattern(
      QStringLiteral("^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8})+$"));
  const auto validLocale = [](const QString &locale) {
    return !locale.isEmpty() && localePattern.match(locale).hasMatch();
  };

  QStringList candidates;
  if (!image.defaultLanguage.isEmpty()) {
    candidates << image.defaultLanguage;
  }
  for (const QString &language : image.languages) {
    if (!candidates.contains(language, Qt::CaseInsensitive)) {
      candidates << language;
    }
  }

  //--- Каталоги MUI применённого образа: Windows/Boot/EFI/<locale>/ ---
  QStringList bootLocales;
  if (!windowsRoot.isEmpty()) {
    const QDir efiDir(windowsRoot + QStringLiteral("/Windows/Boot/EFI"));
    if (efiDir.exists()) {
      bootLocales = efiDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    }
  }

  if (!bootLocales.isEmpty()) {
    for (const QString &candidate : candidates) {
      if (!validLocale(candidate)) {
        continue;
      }
      for (const QString &dir : bootLocales) {
        if (dir.compare(candidate, Qt::CaseInsensitive) == 0) {
          return candidate;
        }
      }
    }
  }

  //--- Язык WIM не подтверждён каталогами (или каталогов нет): всё равно
  //    предпочитаем его «чужому» en-US, иначе тексты загрузчика не совпадут
  //    с языком установленной системы. ---
  for (const QString &candidate : candidates) {
    if (validLocale(candidate)) {
      return candidate;
    }
  }
  return QStringLiteral("en-US");
}

QString WindowsToGoWriter::sysprepUnattendXml(const UnattendOptions &options)
{
  //--- Проверено по гайду Microsoft «Deploy Windows To Go»: файл кладётся в
  //    Windows\System32\Sysprep\ и обрабатывается в проходе oobeSystem.
  //    WinRE-компонент указан для обеих архитектур, как в эталонном примере.
  //
  //    Собираем QXmlStreamWriter, а не строкой: имя учётной записи приходит
  //    из диалога и должно быть экранировано. WindowsUnattend::generate() тут
  //    не переиспользуется: он добавляет проходы windowsPE и specialize с
  //    RunSynchronousCommand, а в применённом образе windowsPE не выполняется
  //    вовсе, specialize же с командами ронял установку на 24H2 (§9.5). ---
  QString xml;
  QXmlStreamWriter writer(&xml);
  writer.setAutoFormatting(true);
  writer.setAutoFormattingIndent(4);

  //--- Декларацию пишем сами — как WindowsUnattend: Qt ставит «UTF-8», а файл
  //    должен быть в нижнем регистре, как у Rufus. ---
  writer.writeStartElement("unattend");
  writer.writeDefaultNamespace("urn:schemas-microsoft-com:unattend");
  //--- wcm нужен для атрибута wcm:action у LocalAccount ---
  writer.writeAttribute(QStringLiteral("xmlns:wcm"),
                        QStringLiteral("http://schemas.microsoft.com/WMIConfig/2002/State"));

  writer.writeStartElement("settings");
  writer.writeAttribute("pass", "oobeSystem");

  //--- Windows RE: компонент для каждой архитектуры, как в эталонном примере ---
  for (const char *architecture : {"x86", "amd64"}) {
    writer.writeStartElement("component");
    writer.writeAttribute("name", "Microsoft-Windows-WinRE-RecoveryAgent");
    writer.writeAttribute("processorArchitecture", QLatin1String(architecture));
    writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
    writer.writeAttribute("language", "neutral");
    writer.writeAttribute("versionScope", "nonSxS");
    writer.writeStartElement("UninstallWindowsRE");
    writer.writeCharacters("true");
    writer.writeEndElement(); // UninstallWindowsRE
    writer.writeEndElement(); // component (WinRE-RecoveryAgent)
  }

  //--- Обход OOBE: предсозданная локальная учётная запись плюс скрытые экраны
  //    онлайн-учётки. Windows 10 на съёмном носителе без этого падает с
  //    OOBESETTINGS сразу после создания пользователя. ---
  if (options.bypassOnlineAccount) {
    writer.writeStartElement("component");
    writer.writeAttribute("name", "Microsoft-Windows-Shell-Setup");
    writer.writeAttribute("processorArchitecture", "amd64");
    writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
    writer.writeAttribute("language", "neutral");
    writer.writeAttribute("versionScope", "nonSxS");

    writer.writeStartElement("UserAccounts");
    writer.writeStartElement("LocalAccounts");
    writer.writeStartElement("LocalAccount");
    writer.writeAttribute(QStringLiteral("wcm:action"), QStringLiteral("add"));
    writer.writeStartElement("Name");
    writer.writeCharacters(options.localUsername.trimmed());
    writer.writeEndElement(); // Name
    writer.writeStartElement("DisplayName");
    writer.writeCharacters(options.localUsername.trimmed());
    writer.writeEndElement(); // DisplayName
    writer.writeStartElement("Description");
    writer.writeCharacters("Local account created by Lufus");
    writer.writeEndElement(); // Description
    writer.writeStartElement("Group");
    writer.writeCharacters("Administrators");
    writer.writeEndElement(); // Group
    writer.writeStartElement("Password");
    writer.writeStartElement("Value");
    writer.writeCharacters(options.localPassword);
    writer.writeEndElement(); // Value
    writer.writeStartElement("PlainText");
    writer.writeCharacters("true");
    writer.writeEndElement(); // PlainText
    writer.writeEndElement(); // Password
    writer.writeEndElement(); // LocalAccount
    writer.writeEndElement(); // LocalAccounts
    writer.writeEndElement(); // UserAccounts

    writer.writeStartElement("OOBE");
    writer.writeStartElement("HideOnlineAccountScreens");
    writer.writeCharacters("true");
    writer.writeEndElement(); // HideOnlineAccountScreens
    writer.writeStartElement("HideWirelessSetupInOOBE");
    writer.writeCharacters("true");
    writer.writeEndElement(); // HideWirelessSetupInOOBE
    if (options.disableTelemetry) {
      writer.writeStartElement("ProtectYourPC");
      writer.writeCharacters("3"); // 3 = Disable telemetry
      writer.writeEndElement(); // ProtectYourPC
    }
    writer.writeEndElement(); // OOBE

    writer.writeEndElement(); // component (Shell-Setup)
  }

  writer.writeEndElement(); // settings
  writer.writeEndElement(); // unattend
  writer.writeEndDocument();

  return QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n") + xml;
}

WtgLayout WindowsToGoWriter::planLayout(const quint64 diskBytes, const quint64 contentBytes)
{
  WtgLayout layout;
  layout.diskSectors = diskBytes / kSectorSize;

  if (diskBytes < kMinDeviceBytes) {
    layout.warnings << QCoreApplication::translate(
                           "lufus::WindowsToGoWriter",
                           "Windows To Go requires a device of at least %1")
                           .arg(formatSize(kMinDeviceBytes));
    return layout;
  }

  if (contentBytes == 0) {
    layout.warnings << QCoreApplication::translate(
                           "lufus::WindowsToGoWriter",
                           "The image content size is unknown; cannot plan the layout");
    return layout;
  }

  const quint64 lastUsableLba = GptLayout::lastUsableLba(layout.diskSectors);
  if (lastUsableLba <= kAlignmentSectors) {
    layout.warnings << QCoreApplication::translate(
                           "lufus::WindowsToGoWriter",
                           "The device is too small for the GPT layout");
    return layout;
  }

  const QByteArray diskGuid = PartitionTable::uuidV4();
  if (diskGuid.size() != 16) {
    layout.warnings << QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                   "Failed to generate the disk GUID");
    return layout;
  }
  layout.diskGuid = diskGuid;

  WtgPartition esp;
  esp.name = QCoreApplication::translate("lufus::WindowsToGoWriter", "EFI system partition");
  esp.kind = FileSystemKind::Fat32;
  esp.isEsp = true;
  //--- Руководствуясь советом Rufus: ESP нельзя давать метку ---
  esp.label.clear();
  esp.firstLba = kAlignmentSectors;
  esp.sectors = kEspBytes / kSectorSize;
  esp.offsetBytes = esp.firstLba * kSectorSize;
  esp.sizeBytes = esp.sectors * kSectorSize;
  esp.uniqueGuid = PartitionTable::uuidV4();
  if (esp.uniqueGuid.size() != 16) {
    layout.warnings << QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                   "Failed to generate the ESP GUID");
    return layout;
  }

  WtgPartition windows;
  windows.name = QCoreApplication::translate("lufus::WindowsToGoWriter", "Windows");
  windows.kind = FileSystemKind::Ntfs;
  windows.isEsp = false;
  windows.label = QStringLiteral("Windows");
  windows.firstLba = PartitionTable::alignUp(esp.firstLba + esp.sectors, kAlignmentSectors);
  if (windows.firstLba >= lastUsableLba) {
    layout.warnings << QCoreApplication::translate(
                           "lufus::WindowsToGoWriter",
                           "The device is too small for the Windows partition");
    return layout;
  }
  windows.sectors = lastUsableLba - windows.firstLba + 1;
  windows.offsetBytes = windows.firstLba * kSectorSize;
  windows.sizeBytes = windows.sectors * kSectorSize;
  windows.uniqueGuid = PartitionTable::uuidV4();
  if (windows.uniqueGuid.size() != 16) {
    layout.warnings << QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                   "Failed to generate the Windows GUID");
    return layout;
  }

  const quint64 required = contentBytes + kWindowsReserveBytes;
  if (windows.sizeBytes < required) {
    layout.warnings << QCoreApplication::translate(
                           "lufus::WindowsToGoWriter",
                           "Not enough space: about %1 is required, the Windows partition is %2")
                           .arg(formatSize(required), formatSize(windows.sizeBytes));
    return layout;
  }

  layout.partitions << esp << windows;
  layout.notes << QCoreApplication::translate(
                      "lufus::WindowsToGoWriter",
                      "Device usage: %1 of %2")
                      .arg(formatSize(layout.usedBytes()), formatSize(diskBytes));
  return layout;
}

WindowsToGoWriter::Result WindowsToGoWriter::run(const WriteJob &job,
                                                 const WindowsImageInfo &imageInfo,
                                                 const ProgressFn &progress,
                                                 const CancelFn &cancelled,
                                                 const LogFn &logLine)
{
  Result result;
  const auto isCancelled = [&]() { return cancelled && cancelled(); };
  const auto emitLog = [&](const QString &line) {
    result.log.append(line);
    if (logLine) {
      logLine(line);
    }
  };
  const auto emitProgress = [&](int percent, WriteStage kind, const QString &message,
                                quint64 done = 0, quint64 total = 0) {
    if (!progress) {
      return;
    }
    Progress event;
    event.stage = kind;
    event.percent = percent;
    event.message = message;
    event.bytesDone = done;
    event.bytesTotal = total;
    progress(event);
  };
  const auto step = [&](int percent, WriteStage kind, const QString &message,
                        quint64 done = 0, quint64 total = 0) {
    emitLog(message);
    emitProgress(percent, kind, message, done, total);
  };

  bool deviceTouched = false;
  bool partitionsMounted = false;
  QStringList mountPoints;
  const auto removeMountDirs = [&]() {
    for (const QString &point : std::as_const(mountPoints)) {
      QDir().rmdir(point);
    }
    mountPoints.clear();
  };
  const auto unmountDevice = [&]() -> QString {
    if (!partitionsMounted) {
      removeMountDirs();
      return QString();
    }
    const MountGuard::Result unmounted = MountGuard::unmountAll(job.devicePath, emitLog, true);
    if (!unmounted.ok) {
      return unmounted.error;
    }
    partitionsMounted = false;
    removeMountDirs();
    return QString();
  };

  const auto fail = [&](const QString &message) -> Result {
    const QString unmountError = unmountDevice();
    if (!unmountError.isEmpty()) {
      emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                          "Warning: could not unmount the device: %1")
                  .arg(unmountError));
    }
    result.ok = false;
    result.error = message;
    emitLog(message);
    return result;
  };
  const auto abort = [&]() -> Result {
    result.ok = false;
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufus", "Write cancelled");
    const QString unmountError = unmountDevice();
    if (!unmountError.isEmpty()) {
      emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                          "Warning: could not unmount the device: %1")
                  .arg(unmountError));
    }
    if (deviceTouched) {
      QStringList cleanupLog;
      IsoWriter::cleanupCancelledWrite(job, &cleanupLog);
      for (const QString &line : std::as_const(cleanupLog)) {
        emitLog(line);
      }
    }
    return result;
  };

  //--- Проверки до любых изменений на носителе ---
  if (job.mode != WriteMode::WindowsToGo) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "The job is not a Windows To Go job"));
  }
  if (job.scheme != PartitionScheme::Gpt || job.target != TargetSystem::Uefi) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Windows To Go requires GPT and UEFI"));
  }
  if (job.wimIndex < 1) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "No Windows edition is selected"));
  }
  if (!imageInfo.isWindows || imageInfo.installImagePath.isEmpty()) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "The image is not a Windows installation image"));
  }
  if (!WimTool::isAvailable()) {
    return fail(WimTool::missingReason());
  }
  if (!BcdBuilder::isAvailable()) {
    return fail(BcdBuilder::missingReason());
  }

  step(0, WriteStage::Analysing,
       QCoreApplication::translate("lufus::WindowsToGoWriter", "Preparing Windows To Go: %1")
           .arg(WindowsImage::describe(imageInfo)));
  if (isCancelled()) {
    return abort();
  }

  //--- Носитель: размонтировать всё, что держит udisks/автомонт ---
  step(2, WriteStage::Unmounting,
       QCoreApplication::translate("lufus", "Unmounting the device..."));
  const MountGuard::Result unmounted = MountGuard::unmountAll(job.devicePath, emitLog, true);
  if (!unmounted.ok) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to unmount the device: %1")
                    .arg(unmounted.error));
  }
  if (isCancelled()) {
    return abort();
  }

  const quint64 diskBytes = RawWriter::deviceSize(job.devicePath);
  if (diskBytes == 0) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to determine the device size: %1")
                    .arg(job.devicePath));
  }

  const WtgLayout layout = planLayout(diskBytes, imageInfo.contentSize);
  if (!layout.ok()) {
    return fail(layout.warnings.isEmpty()
                    ? QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                  "Cannot plan the Windows To Go layout")
                    : layout.warnings.join(QStringLiteral("; ")));
  }
  result.layout = layout;
  result.warnings = layout.warnings;
  emitLog(layout.describe());
  for (const QString &note : std::as_const(layout.notes)) {
    emitLog(note);
  }
  for (const QString &warning : std::as_const(layout.warnings)) {
    emitLog(warning);
  }

  //--- WIM: заранее подготовленный GUI-процессом либо извлечённый воркером ---
  QString wimPath = job.stagedWimPath;
  std::unique_ptr<QTemporaryDir> staging;
  if (!isTrustedStagedWim(wimPath, imageInfo.installImageSize)) {
    if (!wimPath.isEmpty()) {
      emitLog(QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "The prepared WIM was rejected; extracting the image again"));
    }
    wimPath.clear();
  }
  if (!wimPath.isEmpty()) {
    if (!QFileInfo(wimPath).isFile()) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "The prepared WIM was not found: %1")
                      .arg(wimPath));
    }
  } else {
    step(4, WriteStage::Analysing,
         QCoreApplication::translate("lufus", "Extracting %1 from the image...")
             .arg(imageInfo.installImagePath));
    QString stagingError;
    const QString parent = stagingParentFor(job.imagePath, imageInfo.installImageSize,
                                            &stagingError);
    if (parent.isEmpty()) {
      return fail(stagingError);
    }
    staging = std::make_unique<QTemporaryDir>(parent + QStringLiteral("/lufus-wtg-XXXXXX"));
    if (!staging->isValid()) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "Failed to create a temporary directory in %1")
                      .arg(parent));
    }

    const IsoExtractor::Result extracted = IsoExtractor::extractSingleFile(
        job.imagePath, imageInfo.installImagePath, staging->path(), emitLog, isCancelled,
        [&](quint64 done, quint64 total) {
          const int percent = total > 0 ? 4 + int((10 * done) / total) : 4;
          emitProgress(percent, WriteStage::Analysing,
                       QCoreApplication::translate("lufus", "Extracting %1 from the image...")
                           .arg(imageInfo.installImagePath),
                       done, total);
        });
    if (isCancelled()) {
      return abort();
    }
    if (!extracted.ok) {
      return fail(extracted.error);
    }
    wimPath = staging->path() + QLatin1Char('/') + memberPath(imageInfo.installImagePath);
    if (!QFileInfo(wimPath).isFile()) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "The extracted WIM was not found: %1")
                      .arg(wimPath));
    }
  }

  //--- Редакция проверяется до изменения носителя: номер из UI мог устареть ---
  step(15, WriteStage::Analysing,
       QCoreApplication::translate("lufus::WindowsToGoWriter", "Reading the WIM description..."));
  QString wimError;
  const QList<WimImageInfo> images = WimTool::listImages(wimPath, &wimError);
  if (!wimError.isEmpty()) {
    return fail(wimError);
  }
  if (isCancelled()) {
    return abort();
  }
  WimImageInfo selectedImage;
  int selectedIndex = -1;
  for (const WimImageInfo &image : images) {
    if (image.index == job.wimIndex) {
      selectedImage = image;
      selectedIndex = image.index;
      break;
    }
  }

  emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Available WIM images in the staged file:"));
  for (const WimImageInfo &image : images) {
    emitLog(QStringLiteral("  [%1] %2 (EDITIONID=%3, BUILD=%4)")
                .arg(image.index)
                .arg(WimTool::friendlyEditionName(image))
                .arg(image.editionId.isEmpty() ? QStringLiteral("-") : image.editionId)
                .arg(image.build));
  }

  QString productName;
  if (selectedIndex >= 1) {
    productName = WimTool::friendlyEditionName(selectedImage);
  }
  if (productName.isEmpty() || productName.startsWith(QStringLiteral("Edition "))) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Edition %1 was not found in the WIM")
                    .arg(job.wimIndex));
  }
  //--- Уточняем в журнале реальную сборку/редакцию из WIM: обёртка ISO
  //    (ei.cfg/idwbinfo.txt) не всегда содержит номер сборки, и ранняя
  //    строка «Preparing Windows To Go» может быть без версии. ---
  emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Selected edition: %1 (build %2)")
              .arg(WimTool::friendlyEditionName(selectedImage))
              .arg(selectedImage.build > 0 ? QString::number(selectedImage.build)
                                           : QStringLiteral("-")));
  //--- DISPLAYNAME может быть локализованным, а `hivexsh string:` пишет только
  //    7-bit ASCII. Имя редакции в BCD — лишь подпись пункта меню загрузчика,
  //    поэтому вместо отказа записи подставляем нейтральное «Windows». ---
  QString productNameError;
  if (!BcdBuilder::isValidProductName(productName, &productNameError)) {
    emitLog(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "The edition name cannot be stored in the BCD (%1); using \"Windows\"")
                .arg(productNameError));
    productName = QStringLiteral("Windows");
  }

  const WtgPartition *espPartition = layout.esp();
  const WtgPartition *windowsPartition = layout.windows();
  if (espPartition == nullptr || windowsPartition == nullptr) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "The layout has no ESP or Windows partition"));
  }

  //--- GPT: начало носителя очищаем, затем пишем основную и резервную таблицы ---
  step(18, WriteStage::WritingPartitionTable,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Clearing the beginning of the device..."));
  deviceTouched = true;
  if (!IsoWriter::writeAt(job.devicePath, 0, QByteArray(int(kAlignmentBytes), '\0'),
                          &result.error, job.deviceRdev)) {
    return fail(result.error);
  }
  if (isCancelled()) {
    return abort();
  }

  QVector<GptPartition> gptPartitions;
  for (const WtgPartition &partition : std::as_const(layout.partitions)) {
    GptPartition entry;
    entry.typeGuid = PartitionTable::gptTypeGuidFor(partition.kind, partition.isEsp);
    entry.uniqueGuid = partition.uniqueGuid;
    entry.firstLba = partition.firstLba;
    entry.lastLba = partition.firstLba + partition.sectors - 1;
    entry.attributes = 0;
    entry.name = partition.name;
    gptPartitions << entry;
  }
  const QByteArray primary = PartitionTable::buildGpt(gptPartitions, layout.diskSectors,
                                                      layout.diskGuid);
  const QByteArray backup = PartitionTable::buildGptBackup(gptPartitions, layout.diskSectors,
                                                           layout.diskGuid);
  if (primary.isEmpty() || backup.isEmpty()) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to build the GPT"));
  }
  if (!IsoWriter::writeAt(job.devicePath, 0, primary, &result.error, job.deviceRdev)) {
    return fail(result.error);
  }
  const quint64 backupOffset = (layout.diskSectors - GptLayout::kBackupSectors) * kSectorSize;
  if (!IsoWriter::writeAt(job.devicePath, backupOffset, backup, &result.error, job.deviceRdev)) {
    return fail(result.error);
  }
  if (!rereadPartitionTable(job.devicePath, &result.error)) {
    return fail(result.error);
  }

  step(22, WriteStage::WritingPartitionTable,
       QCoreApplication::translate("lufus::WindowsToGoWriter", "GPT written: %1")
           .arg(layout.describe()));
  if (isCancelled()) {
    return abort();
  }

  QString pathError;
  const QString espPath = IsoWriter::partitionPath(job.devicePath, 1, &pathError);
  if (espPath.isEmpty()) {
    return fail(pathError);
  }
  const QString windowsPath = IsoWriter::partitionPath(job.devicePath, 2, &pathError);
  if (windowsPath.isEmpty()) {
    return fail(pathError);
  }
  if (!waitForPartitionNode(espPath, &result.error)
      || !waitForPartitionNode(windowsPath, &result.error)) {
    return fail(result.error);
  }

  //--- ФС: ESP — FAT32 (SYSTEM), Windows — NTFS с меткой Windows ---
  const auto formatPartition = [&](const WtgPartition *partition, const QString &path,
                                   int percent, const QString &message) -> Result {
    step(percent, WriteStage::WritingFilesystem, message);
    FilesystemFormatter::Request request;
    request.devicePath = path;
    request.kind = partition->kind;
    request.label = partition->label;
    request.sectorSize = job.sectorSize == 0 ? 512 : job.sectorSize;
    //--- WTG всегда 4 КиБ: suggestedClusterSize для 300-МиБ ESP даёт 8 КиБ,
    //    а это 38360 кластеров — невалидный FAT32, который UEFI не читает.
    //    NTFS с 4 КиБ заодно перестаёт зависеть от 64-КиБ кластера. ---
    request.clusterSize = clusterSizeFor(request.sectorSize);
    request.force = true;

    if (partition->kind == FileSystemKind::Fat32
        && !fat32HasEnoughClusters(partition->sizeBytes, request.clusterSize)) {
      return fail(QCoreApplication::translate(
                      "lufus::WindowsToGoWriter",
                      "The EFI system partition is too small for FAT32 with a %1 KiB cluster "
                      "(fewer than %2 clusters)")
                      .arg(request.clusterSize / 1024)
                      .arg(FilesystemFormatter::kFat32MinClusters));
    }

    const QString invalid = FilesystemFormatter::validate(request);
    if (!invalid.isEmpty()) {
      return fail(invalid);
    }
    const FilesystemFormatter::Result formatted =
        FilesystemFormatter::run(request, emitLog, isCancelled);
    if (formatted.cancelled) {
      return abort();
    }
    if (!formatted.ok) {
      return fail(formatted.error);
    }
    //--- Успех: fail()/abort() выше уже выставили бы ok=false. Возвращаем
    //    копию с ok=true — пользователь проверяет именно её поле ---
    Result success = result;
    success.ok = true;
    return success;
  };

  Result formatted = formatPartition(
      espPartition, espPath, 24,
      QCoreApplication::translate("lufus::WindowsToGoWriter",
                                  "Formatting the EFI system partition..."));
  if (!formatted.ok) {
    return formatted;
  }
  if (isCancelled()) {
    return abort();
  }
  formatted = formatPartition(
      windowsPartition, windowsPath, 32,
      QCoreApplication::translate("lufus::WindowsToGoWriter",
                                  "Formatting the Windows partition..."));
  if (!formatted.ok) {
    return formatted;
  }
  if (isCancelled()) {
    return abort();
  }

  //--- devmon/udisks монтируют свежесозданную ФС через секунду после mkfs.
  //    Пока том смонтирован, wimlib пишет мимо драйвера: ntfs3 копит метадату
  //    в памяти и помечает том dirty, а наш следующий mount переиспользует тот
  //    же суперблок и показывает пустой корень. Поэтому перед сырой записью
  //    снимаем все чужие монтирования и сразу бронируем разделы под себя
  //    read-only: уже смонтированное устройство udisks не трогает, а ro-режим
  //    ничего не пишет — том остаётся чистым. ---
  const auto unmountBeforeRawWrite = [&](const QString &reason) -> QString {
    const MountGuard::Result unmounted = MountGuard::unmountAll(job.devicePath, emitLog, true);
    if (!unmounted.ok) {
      return QCoreApplication::translate(
                 "lufus::WindowsToGoWriter",
                 "Cannot %1: the partition is mounted by another program (%2)")
          .arg(reason, unmounted.error);
    }
    return QString();
  };

  QString autoMountError = unmountBeforeRawWrite(
      QCoreApplication::translate("lufus::WindowsToGoWriter",
                                  "apply the Windows image"));
  if (!autoMountError.isEmpty()) {
    return fail(autoMountError);
  }

  QString mountError;
  const QString ntfsMount = MountGuard::createTempDir(QStringLiteral("lufus-wtg-ntfs"),
                                                      &mountError);
  if (ntfsMount.isEmpty()) {
    return fail(mountError);
  }
  mountPoints << ntfsMount;
  const QString espMount = MountGuard::createTempDir(QStringLiteral("lufus-wtg-esp"),
                                                     &mountError);
  if (espMount.isEmpty()) {
    return fail(mountError);
  }
  mountPoints << espMount;

  step(33, WriteStage::Mounting,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Reserving the Windows and EFI partitions..."));
  const auto reservePartitions = [&]() -> QString {
    //--- Повторяем, потому что между unmount и mount чужой демон успевает
    //    смонтировать раздел заново: mount тогда падает, и цикл снимает
    //    чужое монтирование ещё раз. ---
    for (int attempt = 0; attempt < 6; ++attempt) {
      const MountGuard::Result ntfs = MountGuard::mount(
          windowsPath, ntfsMount, FileSystemKind::Ntfs, emitLog,
          MountGuard::Access::ReadOnly);
      if (ntfs.ok) {
        partitionsMounted = true;
        const MountGuard::Result esp = MountGuard::mount(
            espPath, espMount, FileSystemKind::Fat32, emitLog,
            MountGuard::Access::ReadOnly);
        if (esp.ok) {
          return QString();
        }
      }
      const MountGuard::Result unmounted = MountGuard::unmountAll(job.devicePath, emitLog, true);
      if (!unmounted.ok) {
        return unmounted.error;
      }
      QThread::msleep(300);
    }
    return QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "Cannot reserve the partitions: the device is mounted by another program");
  };
  autoMountError = reservePartitions();
  if (!autoMountError.isEmpty()) {
    return fail(autoMountError);
  }

  //--- Apply прямо в NTFS-раздел: смонтированный каталог теряет ACL/junctions ---
  step(36, WriteStage::CopyingFiles,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Applying the Windows image (%1)...")
           .arg(productName));
  const bool applied = WimTool::apply(
      wimPath, job.wimIndex, windowsPath,
      [&](int percent) {
        const int mapped = 36 + (percent * 50) / 100;
        emitProgress(mapped, WriteStage::CopyingFiles,
                     QCoreApplication::translate("lufus::WindowsToGoWriter",
                                                 "Applying the Windows image: %1%")
                         .arg(percent));
      },
      isCancelled, &wimError);
  if (!applied) {
    if (isCancelled()) {
      return abort();
    }
    return fail(wimError);
  }

  //--- Монтирование: копируем загрузчик Windows на ESP и собираем BCD ---
  autoMountError = unmountBeforeRawWrite(
      QCoreApplication::translate("lufus::WindowsToGoWriter",
                                  "mount the Windows partition"));
  if (!autoMountError.isEmpty()) {
    return fail(autoMountError);
  }
  //--- Сырая запись закончена, раздел не смонтирован: самое время снять флаг
  //    dirty. Windows на «грязном» томе запускает autochk, а на съёмном
  //    носителе это лишний шанс упасть до OOBE (0x8007001F). ---
  if (!clearDirtyFlag(windowsPath, emitLog, isCancelled, &result.error)) {
    if (isCancelled()) {
      return abort();
    }
    return fail(result.error);
  }
  if (isCancelled()) {
    return abort();
  }
  step(87, WriteStage::Mounting,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Mounting the Windows and EFI partitions..."));
  //--- NTFS монтируем с force: если том всё же успел получить флаг dirty
  //    (сырая запись мимо драйвера), ntfs3 без него отказывается монтировать. ---
  const MountGuard::Result mountedNtfs = MountGuard::mount(
      windowsPath, ntfsMount, FileSystemKind::Ntfs, emitLog,
      MountGuard::Access::ReadWrite, true);
  if (!mountedNtfs.ok) {
    return fail(mountedNtfs.error);
  }
  partitionsMounted = true;
  const MountGuard::Result mountedEsp = MountGuard::mount(espPath, espMount,
                                                          FileSystemKind::Fat32, emitLog);
  if (!mountedEsp.ok) {
    return fail(mountedEsp.error);
  }

  //--- Проверка применённого образа до правки реестра. Неполная или побитая
  //    распаковка (например, если том смонтировали во время apply) грузится,
  //    но падает уже в OOBE без внятных логов — лучше сказать сразу и не
  //    отдавать владельцу носитель, который «почти работает». ---
  const QStringList criticalFiles{
      QStringLiteral("Windows/System32/ntoskrnl.exe"),
      QStringLiteral("Windows/System32/oobe/Setup.exe"),
      QStringLiteral("Windows/System32/Sysprep/sysprep.exe"),
      QStringLiteral("Windows/System32/config/SYSTEM")};
  for (const QString &relative : criticalFiles) {
    const QString resolved = resolvePathInsensitive(ntfsMount, relative);
    if (resolved.isEmpty() || QFileInfo(resolved).size() == 0) {
      return fail(QCoreApplication::translate(
                      "lufus::WindowsToGoWriter",
                      "The applied image is incomplete: %1 is missing or empty")
                      .arg(relative));
    }
  }
  emitLog(QCoreApplication::translate(
      "lufus::WindowsToGoWriter",
      "Applied image check passed (%1 critical files present)")
              .arg(criticalFiles.size()));

  //--- WTG-ключи реестра. Rufus ставит их обязательно: без SanPolicy=4 диск
  //    считается внешним, и Windows падает с INACCESSIBLE_BOOT_DEVICE (0x7B)
  //    ещё до OOBE. SYSTEM hive правится офлайн, на примонтированном NTFS. ---
  step(88, WriteStage::CopyingFiles,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Patching the offline registry for Windows To Go..."));
  if (!RegistryHive::isAvailable()) {
    return fail(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "Cannot apply the Windows To Go registry settings: %1")
                    .arg(RegistryHive::missingReason()));
  }
  const QString systemHivePath =
      ntfsMount + QStringLiteral("/Windows/System32/config/SYSTEM");
  if (!QFileInfo(systemHivePath).isFile()) {
    //--- Страховка от устаревшего суперблока: если том успели смонтировать
    //    между нашим unmount и mount, ядро переиспользует чужой кэш и корень
    //    выглядит пустым. Перемонтируем один раз, прежде чем ругаться. ---
    emitLog(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "The SYSTEM hive is not visible after mounting; remounting the partitions..."));
    const MountGuard::Result unmountedAgain =
        MountGuard::unmountAll(job.devicePath, emitLog, true);
    if (!unmountedAgain.ok) {
      return fail(unmountedAgain.error);
    }
    partitionsMounted = false;
    const MountGuard::Result ntfsAgain = MountGuard::mount(
        windowsPath, ntfsMount, FileSystemKind::Ntfs, emitLog,
        MountGuard::Access::ReadWrite, true);
    if (!ntfsAgain.ok) {
      return fail(ntfsAgain.error);
    }
    partitionsMounted = true;
    const MountGuard::Result espAgain = MountGuard::mount(espPath, espMount,
                                                          FileSystemKind::Fat32, emitLog);
    if (!espAgain.ok) {
      return fail(espAgain.error);
    }
  }
  if (!QFileInfo(systemHivePath).isFile()) {
    //--- Диагностика: что реально видно в корне применённого раздела ---
    emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                        "Contents of the applied NTFS root:"));
    const QStringList rootEntries =
        QDir(ntfsMount).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QString &entry : rootEntries) {
      emitLog(QStringLiteral("  %1").arg(entry));
    }
    return fail(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "The applied image has no SYSTEM hive at %1")
                    .arg(systemHivePath));
  }
  {
    //--- ControlSet001 — текущий набор для свежераспакованного образа
    //    (Select\\Current = 1), поэтому офлайн-правка идёт прямо в него. ---
    const QString prefix = RegistryHive::defaultPrefix();
    const QString partmgrKey = QStringLiteral("\\ControlSet001\\Services\\partmgr\\Parameters");
    const QString controlKey = QStringLiteral("\\ControlSet001\\Control");

    QString registryError;
    if (!RegistryHive::applyDwords(
            systemHivePath, prefix, partmgrKey,
            {RegistryDword{QStringLiteral("SanPolicy"), 4}}, isCancelled, &registryError)) {
      if (isCancelled()) {
        return abort();
      }
      return fail(registryError);
    }
    emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                        "SanPolicy=4 written to the offline registry"));

    registryError.clear();
    if (!RegistryHive::applyDwords(
            systemHivePath, prefix, controlKey,
            {RegistryDword{QStringLiteral("PortableOperatingSystem"), 1}}, isCancelled,
            &registryError)) {
      if (isCancelled()) {
        return abort();
      }
      return fail(registryError);
    }
    emitLog(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "PortableOperatingSystem=1 written to the offline registry"));
  }

  //--- Ответный файл первого запуска. Windows RE на Windows To Go отключается
  //    только им: `recoveryenabled no` в BCD (так делает Rufus) в шаблоне
  //    BCD-RUFUS уже стоит, но WinRE-RecoveryAgent в проходе oobeSystem читает
  //    именно unattend.xml: без него он пытается развернуть Winre.wim на
  //    съёмный носитель без раздела восстановления, и setup.exe падает с
  //    0x8007001F ещё до OOBE («Компьютер неожиданно перезагрузился...»).
  //    Туда же кладём предсозданную локальную учётную запись — без неё
  //    Windows 10 на съёмном носителе падает с OOBESETTINGS после создания
  //    пользователя (обход как в ISO-режиме, см. UnattendOptions). ---
  step(89, WriteStage::CopyingFiles,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Preparing the Windows first-run answer file..."));
  QString sysprepDir = resolvePathInsensitive(
      ntfsMount, QStringLiteral("Windows/System32/Sysprep"));
  if (sysprepDir.isEmpty()) {
    sysprepDir = ntfsMount + QStringLiteral("/Windows/System32/Sysprep");
    if (!QDir().mkpath(sysprepDir)) {
      return fail(QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "Failed to create Windows\\System32\\Sysprep on the Windows partition"));
    }
  }
  //--- Старый unattend.xml в Panther перебивает наш файл: setup проверяет
  //    %SystemRoot%\Panther первым (об этом прямо предупреждает Microsoft). ---
  const QString staleUnattend = resolvePathInsensitive(
      ntfsMount, QStringLiteral("Windows/Panther/unattend.xml"));
  if (!staleUnattend.isEmpty() && QFile::remove(staleUnattend)) {
    emitLog(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "Removed a stale Windows\\Panther\\unattend.xml"));
  }
  const QString unattendPath = sysprepDir + QStringLiteral("/unattend.xml");
  QFile unattendFile(unattendPath);
  if (!unattendFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to create %1: %2")
                    .arg(unattendPath, unattendFile.errorString()));
  }
  const QByteArray unattendXml = sysprepUnattendXml(job.unattendOptions).toUtf8();
  const bool written = unattendFile.write(unattendXml) == unattendXml.size();
  unattendFile.close();
  if (!written || QFileInfo(unattendPath).size() == 0) {
    return fail(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "Failed to write %1").arg(unattendPath));
  }
  emitLog(QCoreApplication::translate(
      "lufus::WindowsToGoWriter",
      "Windows RE disabled for Windows To Go (Sysprep\\unattend.xml)"));
  if (job.unattendOptions.bypassOnlineAccount) {
    emitLog(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "OOBE account creation bypassed: the local account \u00ab%1\u00bb will be "
        "created at first start")
                .arg(job.unattendOptions.localUsername.trimmed()));
  }

  //--- Диагностика: что реально записался на NTFS-раздел после apply ---
  emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Contents of applied NTFS root:"));
  QDir ntfsRoot(ntfsMount);
  const QStringList entries = ntfsRoot.entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
  for (const QString &e : entries) {
    emitLog(QStringLiteral("  %1").arg(e));
  }

  step(90, WriteStage::CopyingFiles,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Copying the Windows boot files to the ESP..."));
  const QString bootEfiSource = ntfsMount + QStringLiteral("/Windows/Boot/EFI");
  const QString fontsSource = ntfsMount + QStringLiteral("/Windows/Boot/Fonts");
  const QString bootEfiTarget = espMount + QStringLiteral("/EFI/Microsoft/Boot");
  int copiedFiles = 0;
  quint64 copiedBytes = 0;
  if (QFileInfo(bootEfiSource).isDir()) {
    //--- Нормальный путь: копируем с примонтированного NTFS ---
    if (!copyDirectory(bootEfiSource, bootEfiTarget, isCancelled, emitLog, &result.error,
                       &copiedFiles, &copiedBytes)) {
      if (isCancelled()) {
        return abort();
      }
      return fail(result.error);
    }
    if (QFileInfo(fontsSource).isDir()) {
      if (!copyDirectory(fontsSource, bootEfiTarget + QStringLiteral("/Fonts"), isCancelled,
                         emitLog, &result.error, &copiedFiles, &copiedBytes)) {
        if (isCancelled()) {
          return abort();
        }
        return fail(result.error);
      }
    } else {
      const QString warning = QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "Windows\\Boot\\Fonts was not found; the boot menu will use the default font");
      result.warnings << warning;
      emitLog(warning);
    }
  } else {
    //--- Фоллбэк: Windows\\Boot\\EFI не найден на NTFS ---
    //     Сначала достаём всё дерево из WIM (bootmgr, memtest, MUI, Resources),
    //     и только если не вышло — один bootmgfw.efi и шрифты ---
    emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                        "Windows\\Boot\\EFI not found on applied partition; "
                                        "extracting the boot tree from WIM directly..."));
    const QString extractedTree = extractBootTreeFromWim(
        wimPath, job.wimIndex, espMount, emitLog, isCancelled, &result.error);
    if (extractedTree.isEmpty()) {
      if (isCancelled()) {
        return abort();
      }
      emitLog(QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "Full boot tree extraction failed; trying bootmgfw.efi only..."));
      const QString extractedBoot = extractBootmgfwFromWim(
          wimPath, job.wimIndex, ntfsMount, espMount, emitLog, isCancelled, &result.error);
      if (extractedBoot.isEmpty()) {
        return fail(result.error);
      }
    }
    //--- Пытаемся достать шрифты ---
    if (!extractFontsFromWim(wimPath, job.wimIndex, espMount, emitLog, isCancelled,
                             &result.error)) {
      if (isCancelled()) {
        return abort();
      }
      const QString warning = QCoreApplication::translate(
          "lufus::WindowsToGoWriter",
          "Windows\\Boot\\Fonts was not found; the boot menu will use the default font");
      result.warnings << warning;
      emitLog(warning);
    }
  }

  const QString bootmgfw = bootEfiTarget + QStringLiteral("/bootmgfw.efi");
  if (!QFileInfo::exists(bootmgfw)) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "bootmgfw.efi was not copied to the ESP"));
  }
  const QString fallbackDir = espMount + QStringLiteral("/EFI/BOOT");
  if (!QDir().mkpath(fallbackDir)) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to create EFI\\BOOT on the ESP"));
  }
  const QString fallbackLoader = fallbackDir + QStringLiteral("/bootx64.efi");
  QFile::remove(fallbackLoader);
  if (!QFile::copy(bootmgfw, fallbackLoader)) {
    return fail(QCoreApplication::translate(
        "lufus::WindowsToGoWriter",
        "Failed to copy bootmgfw.efi to EFI\\BOOT\\bootx64.efi"));
  }

  step(93, WriteStage::Finalising,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Building the boot configuration database..."));
  //--- Локаль загрузчика — из WIM, а не жёсткая: иначе winload не найдёт
  //    *.mui своего языка и экран ошибки останется пустым. ---
  const QString bootLocale = bootLocaleFor(ntfsMount, selectedImage);
  emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                      "Boot loader locale: %1")
              .arg(bootLocale));
  bool bcdBuilt = false;
  if (BcdBcdboot::isWineAvailable()) {
    emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                        "Using bcdboot.exe (like Rufus) to generate BCD..."));
    BcdBcdboot::Options bcdbootOptions;
    bcdbootOptions.wimPath = wimPath;
    bcdbootOptions.imageIndex = job.wimIndex;
    bcdbootOptions.windowsMount = ntfsMount;
    bcdbootOptions.espMount = espMount;
    bcdbootOptions.locale = bootLocale;
    bcdbootOptions.productName = productName;
    bcdBuilt = BcdBcdboot::build(bcdbootOptions, emitLog, isCancelled, &result.error);
    if (!bcdBuilt) {
      emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                          "bcdboot failed, falling back to template-based BCD"));
    }
  } else {
    emitLog(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                        "wine not found, using template-based BCD"));
  }

  if (!bcdBuilt) {
    const QString bcdTempDir = MountGuard::createTempDir(QStringLiteral("lufus-wtg-bcd"),
                                                         &mountError);
    if (bcdTempDir.isEmpty()) {
      return fail(mountError);
    }
    const QString bcdHive = bcdTempDir + QStringLiteral("/BCD");
    BcdBuilder::Options bcdOptions;
    //--- GUID объектов загрузчика и resume фиксированы в шаблоне BCD-RUFUS, а
    //    скрипт патча перезаписывает только ссылки на них. Случайный GUID даёт
    //    висячие ссылки: bootmgr.efi не находит загрузчик и падает до
    //    winload.efi — пустой синий экран без кода и без «:(». ---
    bcdOptions.loaderGuid = QString::fromLatin1(BcdBuilder::kTemplateLoaderGuid);
    bcdOptions.resumeGuid = QString::fromLatin1(BcdBuilder::kTemplateResumeGuid);
    bcdOptions.diskGuid = layout.diskGuid;
    bcdOptions.espPartitionGuid = espPartition->uniqueGuid;
    bcdOptions.windowsPartitionGuid = windowsPartition->uniqueGuid;
    bcdOptions.productName = productName;
    bcdOptions.locale = bootLocale;
    //--- Явно пишем GUID в журнал: при разборе «пустого синего экрана» первым
    //    делом сверяют 23000003/23000006 на носителе с этими строками. ---
    emitLog(QCoreApplication::translate(
                "lufus::WindowsToGoWriter",
                "Boot configuration references: loader %1, resume %2")
                .arg(bcdOptions.loaderGuid, bcdOptions.resumeGuid));

    bcdBuilt = BcdBuilder::build(
        QStringLiteral(":/windows/bcd/BCD-RUFUS"),
        QStringLiteral(":/windows/bcd/winload-patch-rufus.hivex"), bcdHive, bcdOptions, emitLog,
        isCancelled, &result.error);
    if (!bcdBuilt) {
      QDir(bcdTempDir).removeRecursively();
      if (isCancelled()) {
        return abort();
      }
      return fail(result.error);
    }

    const QString bcdTarget = bootEfiTarget + QStringLiteral("/BCD");
    QFile::remove(bcdTarget);
    if (!QFile::copy(bcdHive, bcdTarget)) {
      QDir(bcdTempDir).removeRecursively();
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "Failed to copy BCD to the ESP"));
    }
    //--- У некоторых прошивок UEFI при загрузке с removable-media BCD ищется рядом
    //    с fallback-загрузчиком EFI/BOOT/bootx64.efi ---
    const QString bcdFallback = fallbackDir + QStringLiteral("/BCD");
    QFile::remove(bcdFallback);
    QFile::copy(bcdTarget, bcdFallback);
    QDir(bcdTempDir).removeRecursively();
  } else {
    //--- bcdboot создал BCD на ESP, копируем в fallback ---
    const QString bcdTarget = bootEfiTarget + QStringLiteral("/BCD");
    if (!QFileInfo::exists(bcdTarget)) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "bcdboot did not create BCD on ESP"));
    }
    const QString bcdFallback = fallbackDir + QStringLiteral("/BCD");
    QFile::remove(bcdFallback);
    QFile::copy(bcdTarget, bcdFallback);
  }

  //--- Проверка содержимого ESP, пока разделы смонтированы ---
  step(96, WriteStage::Verifying,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Verifying the boot files on the ESP..."));
  const QString bcdTargetCheck = bootEfiTarget + QStringLiteral("/BCD");
  const QStringList requiredFiles{bcdTargetCheck, bootmgfw, fallbackLoader};
  for (const QString &file : requiredFiles) {
    if (!QFileInfo(file).isFile() || QFileInfo(file).size() == 0) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "Missing or empty file on the ESP: %1")
                      .arg(file));
    }
  }

  //--- Размонтирование перед проверкой разметки носителя ---
  step(97, WriteStage::Finalising,
       QCoreApplication::translate("lufus", "Unmounting the device..."));
  const QString unmountError = unmountDevice();
  if (!unmountError.isEmpty()) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to unmount the device: %1")
                    .arg(unmountError));
  }

  step(99, WriteStage::Verifying,
       QCoreApplication::translate("lufus::WindowsToGoWriter",
                                   "Verifying the partition table..."));
  QFile deviceFile(job.devicePath);
  if (!deviceFile.open(QIODevice::ReadOnly)) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "Failed to read the device for verification: %1")
                    .arg(deviceFile.errorString()));
  }
  const QByteArray head = deviceFile.read(static_cast<qint64>(GptLayout::totalBytes()));
  deviceFile.close();
  quint64 verifiedSectors = 0;
  QVector<GptPartition> verifiedPartitions;
  QString verifyError;
  if (!PartitionTable::parseGpt(head, &verifiedSectors, &verifiedPartitions, &verifyError)) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "GPT verification failed: %1")
                    .arg(verifyError));
  }
  if (verifiedSectors != layout.diskSectors || verifiedPartitions.size() != 2) {
    return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                            "GPT verification failed: the layout does not match"));
  }
  for (int i = 0; i < verifiedPartitions.size(); ++i) {
    const WtgPartition &expected = layout.partitions.at(i);
    const GptPartition &actual = verifiedPartitions.at(i);
    if (actual.typeGuid != PartitionTable::gptTypeGuidFor(expected.kind, expected.isEsp)
        || actual.uniqueGuid != expected.uniqueGuid
        || actual.firstLba != expected.firstLba || actual.sectors() != expected.sectors) {
      return fail(QCoreApplication::translate("lufus::WindowsToGoWriter",
                                              "GPT verification failed: partition %1 does not match")
                      .arg(i + 1));
    }
  }
  result.verified = true;

  result.ok = true;
  result.bytesWritten = layout.usedBytes();
  step(100, WriteStage::Done,
       QCoreApplication::translate("lufus::WindowsToGoWriter", "Windows To Go is ready: %1")
           .arg(layout.describe()));
  return result;
}

}  // namespace lufus
