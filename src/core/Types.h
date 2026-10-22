//--- Общие типы предметной области: режимы записи, схемы, ФС, размеры кластера ---
#pragma once

#include <QList>
#include <QString>

namespace lufus {

//--- Режим записи: распаковка образа с разметкой, побайтовое копирование,
//    форматирование без образа (Non bootable) или безопасное стирание ---
enum class WriteMode {
  Iso,    ///< ISO: создать разделы, ФС и скопировать содержимое образа
  DdRaw,  ///< DD: скопировать образ на носитель байт в байт
  Format, ///< Non bootable: разметка и ФС без образа и загрузчика
  Erase,  ///< Secure erase: перезапись всего носителя нулями/random
  WindowsToGo ///< Windows To Go: WIM на NTFS + ESP + собственный BCD
};

enum class PartitionScheme { Mbr, Gpt };
enum class TargetSystem { Bios, Uefi };

enum class FileSystemKind { Fat32, Ntfs, Ext4, Exfat };

struct ClusterSizeOption {
  QString label;
  quint32 bytes;
};

struct FileSystemOption {
  FileSystemKind kind;
  QString id;              ///< Имя утилиты форматирования: vfat, ntfs, exfat, ext4
  QString label;           ///< Подпись в выпадающем списке
  QList<ClusterSizeOption> clusterSizes;
  int maxLabelLength;      ///< 11 символов для FAT32, 32 для остальных
  bool readableByWindows;
  bool readableByLinux;
  bool bootsWindows;       ///< Загрузка Windows возможна только в этом случае
  QString note;            ///< Короткое пояснение для подсказки
};

const QList<FileSystemOption> &fileSystemOptions();
const FileSystemOption &fileSystemOption(FileSystemKind kind);
ClusterSizeOption defaultClusterSize(FileSystemKind kind);

QString writeModeName(WriteMode mode);
QString partitionSchemeName(PartitionScheme scheme);
QString targetSystemName(TargetSystem target);
QString fileSystemName(FileSystemKind kind);

/// «3.9 GB» — как в Rufus, с одним знаком после точки
QString formatSize(quint64 bytes);
/// «24.3 MB/s»
QString formatSpeed(quint64 bytesPerSecond);
/// «00:01:23»
QString formatDuration(qint64 milliseconds);

} // namespace lufus