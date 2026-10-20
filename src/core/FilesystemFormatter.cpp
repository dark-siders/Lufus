#include "core/FilesystemFormatter.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <sys/stat.h>

namespace lufus {

namespace {
bool isPowerOfTwo(quint32 value)
{
  return value != 0 && (value & (value - 1)) == 0;
}

/// Метка тома не должна содержать символов, которые mkfs трактует как опции
QString sanitizeLabel(const QString &label, int maxLength)
{
  QString result;
  for (const QChar &symbol : label) {
    if (symbol.isLetterOrNumber() || symbol == QLatin1Char('-') || symbol == QLatin1Char('_')
        || symbol == QLatin1Char(' ')) {
      result.append(symbol);
    }
    if (result.size() >= maxLength) {
      break;
    }
  }
  return result.trimmed().isEmpty() ? QStringLiteral("LUF") : result;
}

} // namespace

QString FilesystemFormatter::programFor(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return QStringLiteral("mkfs.vfat");
  case FileSystemKind::Ntfs:
    return QStringLiteral("mkfs.ntfs");
  case FileSystemKind::Ext4:
    return QStringLiteral("mkfs.ext4");
  case FileSystemKind::Exfat:
    return QStringLiteral("mkfs.exfat");
  }
  return QString();
}

QString FilesystemFormatter::filesystemType(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return QStringLiteral("vfat");
  case FileSystemKind::Ntfs:
    return QStringLiteral("ntfs");
  case FileSystemKind::Ext4:
    return QStringLiteral("ext4");
  case FileSystemKind::Exfat:
    return QStringLiteral("exfat");
  }
  return QStringLiteral("auto");
}

int FilesystemFormatter::maxLabelLength(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return 11;
  case FileSystemKind::Ntfs:
    return 32;
  case FileSystemKind::Ext4:
    return 16;
  case FileSystemKind::Exfat:
    return 15;
  }
  return 11;
}

quint32 FilesystemFormatter::minClusterSize(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return 512;
  case FileSystemKind::Ntfs:
    return 512;
  case FileSystemKind::Ext4:
    return 1024;
  case FileSystemKind::Exfat:
    return 4096;
  }
  return 512;
}

quint32 FilesystemFormatter::maxClusterSize(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    //--- 64 КБ разрешено (как в Rufus): mkfs.vfat -s 128; нужно Nintendo Switch ---
    return 65536;
  case FileSystemKind::Ntfs:
    return 65536;
  case FileSystemKind::Ext4:
    return 65536;
  case FileSystemKind::Exfat:
    //--- exfatprogs допускает крупные кластеры (проверено до 256 КБ);
    //    список в UI (Types.cpp) должен совпадать с этим максимумом ---
    return 262144;
  }
  return 32768;
}

quint32 FilesystemFormatter::suggestedClusterSize(FileSystemKind kind, quint64 partitionBytes)
{
  const quint32 maxSize = maxClusterSize(kind);
  const quint64 mib = 1024ull * 1024ull;
  const quint64 gib = 1024ull * mib;

  if (partitionBytes >= 16ull * gib) {
    return qMin(maxSize, quint32(65536));
  }
  if (partitionBytes >= 2ull * gib) {
    return qMin(maxSize, quint32(32768));
  }
  if (partitionBytes >= 256ull * mib) {
    return qMin(maxSize, quint32(8192));
  }
  return qMin(maxSize, quint32(4096));
}

QString FilesystemFormatter::validate(const Request &request)
{
  if (request.devicePath.trimmed().isEmpty()) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "No partition given for formatting");
  }
  if (!request.devicePath.startsWith(QLatin1String("/dev/"))) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "Partition path must start with /dev/: %1").arg(request.devicePath);
  }

  const quint32 minSize = minClusterSize(request.kind);
  const quint32 maxSize = maxClusterSize(request.kind);

  if (request.clusterSize < minSize || request.clusterSize > maxSize) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "Cluster size %1 is outside the %2-%3 range for %4")
        .arg(request.clusterSize)
        .arg(minSize)
        .arg(maxSize)
        .arg(fileSystemName(request.kind));
  }
  if (!isPowerOfTwo(request.clusterSize)) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "Cluster size %1 must be a power of two for %2")
        .arg(request.clusterSize)
        .arg(fileSystemName(request.kind));
  }
  if (request.sectorSize != 0 && (request.clusterSize % request.sectorSize) != 0) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "Cluster size %1 is not a multiple of the %2 sector size")
        .arg(request.clusterSize)
        .arg(request.sectorSize);
  }

  if (request.kind == FileSystemKind::Fat32 && request.clusterSize < 512) {
    return QCoreApplication::translate("lufus::FilesystemFormatter", "FAT32 does not support a cluster smaller than 512 bytes");
  }

  return QString();
}

FormatCommand FilesystemFormatter::buildCommand(const Request &request)
{
  FormatCommand command;
  const QString error = validate(request);
  if (!error.isEmpty()) {
    command.error = error;
    return command;
  }

  const QString label = sanitizeLabel(request.label, maxLabelLength(request.kind));
  command.program = programFor(request.kind);

  switch (request.kind) {
  case FileSystemKind::Fat32:
    //--- mkfs.vfat: число кластеров в секторах, -F 32 фиксирует FAT32 ---
    command.arguments << QStringLiteral("-F")
                      << QStringLiteral("32")
                      << QStringLiteral("-s")
                      << QString::number(request.clusterSize / request.sectorSize)
                      << QStringLiteral("-n") << label;
    break;
  case FileSystemKind::Ntfs:
    //--- ntfs-3g: -c — размер кластера (в байтах), -s — размер сектора.
    //    Кластер уходил в -s, из-за чего >4096 ntfs падал («sector size is invalid»).
    //    -Q без проверки и -f быстро ---
    command.arguments << QStringLiteral("-Q");
    if (request.force) {
      command.arguments << QStringLiteral("-f");
    }
    command.arguments << QStringLiteral("-c") << QString::number(request.clusterSize) << QStringLiteral("-L")
                      << label;
    break;
  case FileSystemKind::Exfat:
    command.arguments << QStringLiteral("-c") << QString::number(request.clusterSize)
                      << QStringLiteral("-n") << label;
    break;
  case FileSystemKind::Ext4:
    command.arguments << QStringLiteral("-F") << QStringLiteral("-b")
                      << QString::number(request.clusterSize) << QStringLiteral("-L") << label;
    break;
  }

  command.arguments << request.devicePath;
  return command;
}

FilesystemFormatter::Result FilesystemFormatter::run(const Request &request, const LogFn &log,
                                                     const CancelFn &cancelled)
{
  Result result;

  const FormatCommand command = buildCommand(request);
  if (!command.ok()) {
    result.error = command.error;
    return result;
  }

  if (!QFileInfo::exists(request.devicePath)) {
    result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "Partition not found: %1").arg(request.devicePath);
    return result;
  }

  //--- mkfs не должен запускаться на обычном файле или спецфайле: форматируется
  //    только настоящий блочный узел (раздел накопителя) ---
  struct stat deviceStat {};
  if (::stat(QFile::encodeName(request.devicePath).constData(), &deviceStat) != 0
      || !S_ISBLK(deviceStat.st_mode)) {
    result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "Not a block device: %1")
                       .arg(request.devicePath);
    return result;
  }

  const QString resolved =
      QStandardPaths::findExecutable(command.program);
  if (resolved.isEmpty()) {
    result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "Utility %1 not found: install %2 or dosfstools/exfatprogs/e2fsprogs")
                       .arg(command.program, fileSystemName(request.kind));
    return result;
  }

  result.commandLine = QStringLiteral("%1 %2").arg(command.program, command.arguments.join(QLatin1Char(' ')));
  if (log) {
    log(QCoreApplication::translate("lufus::FilesystemFormatter", "Creating %1: %2").arg(fileSystemName(request.kind), result.commandLine));
  }

  QProcess process;
  process.start(resolved, command.arguments);
  if (!process.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "Failed to launch %1: %2").arg(command.program, process.errorString());
    return result;
  }
  //--- Ожидание mkfs опрашивается срезу: раньше waitForFinished(10 мин) молча
  //    игнорировал отмену, и форматирование дожидалосься до конца ---
  QElapsedTimer waitTimer;
  waitTimer.start();
  while (!process.waitForFinished(200)) {
    if (cancelled && cancelled()) {
      process.kill();
      process.waitForFinished(2000);
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "%1 cancelled")
                         .arg(command.program);
      return result;
    }
    if (waitTimer.elapsed() > 10 * 60 * 1000) {
      process.kill();
      process.waitForFinished(2000);
      result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "%1 did not finish within 10 minutes").arg(command.program);
      return result;
    }
  }

  const QString output = QString::fromLocal8Bit(process.readAllStandardOutput())
                         + QString::fromLocal8Bit(process.readAllStandardError());
  if (log && !output.trimmed().isEmpty()) {
    log(output.trimmed());
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QCoreApplication::translate("lufus::FilesystemFormatter", "%1 exited with code %2: %3")
                       .arg(command.program)
                       .arg(process.exitCode())
                       .arg(output.trimmed());
    return result;
  }

  result.ok = true;
  return result;
}

QString FilesystemFormatter::sanitizedLabel(FileSystemKind kind, const QString &label)
{
  return sanitizeLabel(label, maxLabelLength(kind));
}

} // namespace lufus
