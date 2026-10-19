#include "core/Types.h"

#include <QCoreApplication>
#include <QLocale>

namespace lufus {

namespace {
/// Строки из QCoreApplication::translate, а не tr(): функция статическая,
/// вне QObject, но lupdate такие вызовы с литералами понимает.
QString fsText(const char *text)
{
  return QCoreApplication::translate("FileSystemOptions", text);
}

//--- Списки размеров кластера повторяют набор Rufus ---
QList<ClusterSizeOption> fat32Clusters()
{
  return {
    {QStringLiteral("Default (4 KB)"), 4096},
    {QStringLiteral("512 bytes"), 512},
    {QStringLiteral("1 KB"), 1024},
    {QStringLiteral("2 KB"), 2048},
    {QStringLiteral("4 KB"), 4096},
    {QStringLiteral("8 KB"), 8192},
    {QStringLiteral("16 KB"), 16384},
    {QStringLiteral("32 KB"), 32768},
    {QStringLiteral("64 KB"), 65536},
  };
}

QList<ClusterSizeOption> ntfsClusters()
{
  return {
    {QStringLiteral("Default (4 KB)"), 4096},
    {QStringLiteral("512 bytes"), 512},
    {QStringLiteral("1 KB"), 1024},
    {QStringLiteral("2 KB"), 2048},
    {QStringLiteral("4 KB"), 4096},
    {QStringLiteral("8 KB"), 8192},
    {QStringLiteral("16 KB"), 16384},
    {QStringLiteral("32 KB"), 32768},
    {QStringLiteral("64 KB"), 65536},
  };
}

QList<ClusterSizeOption> exfatClusters()
{
  return {
    {QStringLiteral("Default (32 KB)"), 32768},
    {QStringLiteral("4 KB"), 4096},
    {QStringLiteral("8 KB"), 8192},
    {QStringLiteral("16 KB"), 16384},
    {QStringLiteral("32 KB"), 32768},
    {QStringLiteral("64 KB"), 65536},
    {QStringLiteral("128 KB"), 131072},
    {QStringLiteral("256 KB"), 262144},
  };
}

QList<ClusterSizeOption> ext4Clusters()
{
  return {
    {QStringLiteral("Default (4 KB)"), 4096},
    {QStringLiteral("1 KB"), 1024},
    {QStringLiteral("2 KB"), 2048},
    {QStringLiteral("4 KB"), 4096},
    {QStringLiteral("8 KB"), 8192},
    {QStringLiteral("16 KB"), 16384},
    {QStringLiteral("32 KB"), 32768},
    {QStringLiteral("64 KB"), 65536},
    {QStringLiteral("128 KB"), 131072},
    {QStringLiteral("256 KB"), 262144},
  };
}

QList<FileSystemOption> makeFileSystemOptions()
{
  FileSystemOption fat32;
  fat32.kind = FileSystemKind::Fat32;
  fat32.id = QStringLiteral("vfat");
  fat32.label = fsText("Large FAT32 (default)");
  fat32.clusterSizes = fat32Clusters();
  fat32.maxLabelLength = 11;
  fat32.readableByWindows = true;
  fat32.readableByLinux = true;
  fat32.bootsWindows = true;
  fat32.note = fsText("Compatible with everything, including legacy BIOS and UEFI");

  FileSystemOption ntfs;
  ntfs.kind = FileSystemKind::Ntfs;
  ntfs.id = QStringLiteral("ntfs");
  ntfs.label = fsText("NTFS");
  ntfs.clusterSizes = ntfsClusters();
  ntfs.maxLabelLength = 32;
  ntfs.readableByWindows = true;
  ntfs.readableByLinux = false;
  ntfs.bootsWindows = false;
  ntfs.note = fsText("Windows will not boot from an NTFS partition; boot is possible via the UEFI image");

  FileSystemOption ext4;
  ext4.kind = FileSystemKind::Ext4;
  ext4.id = QStringLiteral("ext4");
  ext4.label = fsText("ext4");
  ext4.clusterSizes = ext4Clusters();
  ext4.maxLabelLength = 32;
  ext4.readableByWindows = false;
  ext4.readableByLinux = true;
  ext4.bootsWindows = false;
  ext4.note = fsText("Native Linux filesystem, Windows cannot read its contents");

  FileSystemOption exfat;
  exfat.kind = FileSystemKind::Exfat;
  exfat.id = QStringLiteral("exfat");
  exfat.label = fsText("exFAT");
  exfat.clusterSizes = exfatClusters();
  exfat.maxLabelLength = 32;
  exfat.readableByWindows = true;
  exfat.readableByLinux = true;
  exfat.bootsWindows = false;
  exfat.note = fsText("Large files with no 4 GB limit, readable by Windows and Linux");

  return {fat32, ntfs, ext4, exfat};
}

} // namespace

const QList<FileSystemOption> &fileSystemOptions()
{
  static const QList<FileSystemOption> options = makeFileSystemOptions();
  return options;
}

const FileSystemOption &fileSystemOption(FileSystemKind kind)
{
  const auto &options = fileSystemOptions();
  for (const FileSystemOption &option : options) {
    if (option.kind == kind) {
      return option;
    }
  }
  return options.first();
}

ClusterSizeOption defaultClusterSize(FileSystemKind kind)
{
  const FileSystemOption &option = fileSystemOption(kind);
  return option.clusterSizes.isEmpty() ? ClusterSizeOption{fsText("Default"), 4096}
                                       : option.clusterSizes.first();
}

QString writeModeName(WriteMode mode)
{
  switch (mode) {
  case WriteMode::Iso:
    return QStringLiteral("ISO mode");
  case WriteMode::DdRaw:
    return QStringLiteral("DD mode");
  case WriteMode::Format:
    return QStringLiteral("Non bootable");
  case WriteMode::Erase:
    return QStringLiteral("Secure erase");
  }
  return QString();
}

QString partitionSchemeName(PartitionScheme scheme)
{
  return scheme == PartitionScheme::Gpt ? QStringLiteral("GPT") : QStringLiteral("MBR");
}

QString targetSystemName(TargetSystem target)
{
  return target == TargetSystem::Uefi ? QStringLiteral("UEFI") : QStringLiteral("BIOS or UEFI");
}

QString fileSystemName(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return QStringLiteral("FAT32");
  case FileSystemKind::Ntfs:
    return QStringLiteral("NTFS");
  case FileSystemKind::Ext4:
    return QStringLiteral("ext4");
  case FileSystemKind::Exfat:
    return QStringLiteral("exFAT");
  }
  return QString();
}

QString formatSize(quint64 bytes)
{
  static const char *units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
  double value = static_cast<double>(bytes);
  int unit = 0;
  while (value >= 1000.0 && unit < 5) {
    value /= 1000.0;
    ++unit;
  }
  const int decimals = (unit == 0) ? 0 : (value < 10.0 ? 2 : 1);
  return QStringLiteral("%1 %2").arg(QString::number(value, 'f', decimals), QString::fromLatin1(units[unit]));
}

QString formatSpeed(quint64 bytesPerSecond)
{
  return formatSize(bytesPerSecond) + QStringLiteral("/s");
}

QString formatDuration(qint64 milliseconds)
{
  if (milliseconds < 0) {
    return QStringLiteral("--:--:--");
  }
  const qint64 totalSeconds = milliseconds / 1000;
  const qint64 hours = totalSeconds / 3600;
  const qint64 minutes = (totalSeconds % 3600) / 60;
  const qint64 seconds = totalSeconds % 60;
  return QStringLiteral("%1:%2:%3")
      .arg(hours, 2, 10, QLatin1Char('0'))
      .arg(minutes, 2, 10, QLatin1Char('0'))
      .arg(seconds, 2, 10, QLatin1Char('0'));
}

} // namespace lufus