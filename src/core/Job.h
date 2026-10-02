//--- Описание задания на запись: всё, что передаётся в привилегированный процесс ---
#pragma once

#include "core/Types.h"

#include <QString>

namespace lufsus {

struct WriteJob {
  WriteMode mode = WriteMode::Iso;
  QString imagePath;                    ///< Путь к ISO/IMG-файлу
  QString devicePath;                   ///< /dev/sdb
  QString deviceModel;                  ///< Модель носителя — только для журнала
  quint64 imageSize = 0;                ///< Размер образа в байтах

  PartitionScheme scheme = PartitionScheme::Mbr;
  TargetSystem target = TargetSystem::Bios;
  FileSystemKind fileSystem = FileSystemKind::Fat32;
  quint32 clusterSize = 4096;           ///< В байтах
  QString volumeLabel;

  bool verifyAfterWrite = true;         ///< Обратное чтение после записи
  bool formatOnWrite = true;            ///< Переформатировать носитель перед записью

  QString toJson() const;
  /// Разбор задания в привилегированном процессе; пустая строка — ошибка
  static WriteJob fromJson(const QString &json, QString *error = nullptr);
};

} // namespace lufsus