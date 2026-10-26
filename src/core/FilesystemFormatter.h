//--- Создание файловой системы на разделе: mkfs.vfat / ntfs / ext4 / exfat ---
#pragma once

#include "core/Types.h"

#include <QString>
#include <QStringList>
#include <functional>

namespace lufus {

/// Описание команды форматирования: программа и её аргументы
struct FormatCommand {
  QString program;
  QStringList arguments;
  QString error;      ///< Непустая — команда не готова к запуску
  bool ok() const { return error.isEmpty() && !program.isEmpty(); }
};

class FilesystemFormatter {
public:
  struct Request {
    QString devicePath;                        ///< Раздел: /dev/sdb1
    FileSystemKind kind = FileSystemKind::Fat32;
    QString label = QStringLiteral("LUF");
    quint32 clusterSize = 4096;                ///< В байтах
    quint32 sectorSize = 512;
    bool force = true;
  };

  struct Result {
    bool ok = false;
    bool cancelled = false;   ///< mkfs прерван по запросу отмены
    QString error;
    QString commandLine;
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;

  /// Проверка параметров: размер кластера, длина метки, путь раздела
  static QString validate(const Request &request);

  /// Сборка команды без запуска: удобно проверять в тестах
  static FormatCommand buildCommand(const Request &request);

  /// Запуск mkfs; при срабатывании cancelled процесс убивается и run
  /// возвращается с Result::cancelled — без ожидания полного форматирования
  static Result run(const Request &request, const LogFn &log = {},
                    const CancelFn &cancelled = {});

  /// Минимум кластеров для валидного FAT32 (спецификация Microsoft).
  /// Меньше — mkfs.vfat формально создаёт ФС, но некоторые прошивки/ОС
  /// (в частности UEFI при загрузке с ESP) такую ФС не читают.
  static constexpr quint32 kFat32MinClusters = 65525;

  /// Допустимые размеры кластера для ФС
  static quint32 minClusterSize(FileSystemKind kind);
  static quint32 maxClusterSize(FileSystemKind kind);

  /// Рекомендуемый кластер под объём раздела
  static quint32 suggestedClusterSize(FileSystemKind kind, quint64 partitionBytes);

  static QString programFor(FileSystemKind kind);
  static QString filesystemType(FileSystemKind kind);
  /// Максимальная длина метки тома для ФС
  static int maxLabelLength(FileSystemKind kind);
  static QString sanitizedLabel(FileSystemKind kind, const QString &label);
};

} // namespace lufus