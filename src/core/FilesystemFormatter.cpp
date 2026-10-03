#include "core/FilesystemFormatter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace lufsus {

namespace {

QString tr(const char *text)
{
  return QCoreApplication::translate("FilesystemFormatter", text);
}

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
    return 32768;
  case FileSystemKind::Ntfs:
    return 65536;
  case FileSystemKind::Ext4:
    return 65536;
  case FileSystemKind::Exfat:
    return 32768;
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
    return tr("Не указан раздел для форматирования");
  }
  if (!request.devicePath.startsWith(QLatin1String("/dev/"))) {
    return tr("Путь к разделу должен начинаться с /dev/: %1").arg(request.devicePath);
  }

  const quint32 minSize = minClusterSize(request.kind);
  const quint32 maxSize = maxClusterSize(request.kind);

  if (request.clusterSize < minSize || request.clusterSize > maxSize) {
    return tr("Размер кластера %1 вне диапазона %2–%3 для %4")
        .arg(request.clusterSize)
        .arg(minSize)
        .arg(maxSize)
        .arg(fileSystemName(request.kind));
  }
  if (!isPowerOfTwo(request.clusterSize)) {
    return tr("Размер кластера %1 должен быть степенью двойки для %2")
        .arg(request.clusterSize)
        .arg(fileSystemName(request.kind));
  }
  if (request.sectorSize != 0 && (request.clusterSize % request.sectorSize) != 0) {
    return tr("Размер кластера %1 не кратен размеру сектора %2")
        .arg(request.clusterSize)
        .arg(request.sectorSize);
  }

  if (request.kind == FileSystemKind::Fat32 && request.clusterSize < 512) {
    return tr("FAT32 не поддерживает кластер меньше 512 байт");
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
    //--- ntfs-3g: -s в байтах, -Q без проверки и -f быстро ---
    command.arguments << QStringLiteral("-Q");
    if (request.force) {
      command.arguments << QStringLiteral("-f");
    }
    command.arguments << QStringLiteral("-s") << QString::number(request.clusterSize) << QStringLiteral("-L")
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

FilesystemFormatter::Result FilesystemFormatter::run(const Request &request, const LogFn &log)
{
  Result result;

  const FormatCommand command = buildCommand(request);
  if (!command.ok()) {
    result.error = command.error;
    return result;
  }

  if (!QFileInfo::exists(request.devicePath)) {
    result.error = tr("Раздел не найден: %1").arg(request.devicePath);
    return result;
  }

  const QString resolved =
      QStandardPaths::findExecutable(command.program);
  if (resolved.isEmpty()) {
    result.error = tr("Утилита %1 не найдена: установите %2 или dosfstools/exfatprogs/e2fsprogs")
                       .arg(command.program, fileSystemName(request.kind));
    return result;
  }

  result.commandLine = QStringLiteral("%1 %2").arg(command.program, command.arguments.join(QLatin1Char(' ')));
  if (log) {
    log(tr("Создаю %1: %2").arg(fileSystemName(request.kind), result.commandLine));
  }

  QProcess process;
  process.start(resolved, command.arguments);
  if (!process.waitForStarted(10000)) {
    result.error = tr("Не удалось запустить %1: %2").arg(command.program, process.errorString());
    return result;
  }
  if (!process.waitForFinished(10 * 60 * 1000)) {
    process.kill();
    process.waitForFinished(2000);
    result.error = tr("%1 не завершился за 10 минут").arg(command.program);
    return result;
  }

  const QString output = QString::fromLocal8Bit(process.readAllStandardOutput())
                         + QString::fromLocal8Bit(process.readAllStandardError());
  if (log && !output.trimmed().isEmpty()) {
    log(output.trimmed());
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = tr("%1 завершился с кодом %2: %3")
                       .arg(command.program)
                       .arg(process.exitCode())
                       .arg(output.trimmed());
    return result;
  }

  result.ok = true;
  return result;
}

} // namespace lufsus