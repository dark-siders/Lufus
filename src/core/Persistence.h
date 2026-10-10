//--- Persistence для Linux Live (casper): файл casper-rw с ext4 в корне раздела ---
#pragma once

#include "core/Types.h"

#include <QString>

#include <functional>

namespace lufsus {

class Persistence
{
public:
  struct Result
  {
    bool ok = false;
    bool cancelled = false;
    QString error;
    QString filePath;
  };

  using LogFn = std::function<void(const QString &)>;
  using CancelFn = std::function<bool()>;

  /// Файл persistence понимают casper-образы (Ubuntu/Debian/Mint). В нашей
  /// детекции casper-дистрибутив определяется как «ubuntu».
  static bool isCasper(const QString &distroId);

  /// FAT32 не хранит файлы в 4 ГиБ и больше — оставляем запас на метаданные.
  static constexpr quint64 kFat32LimitBytes = 4ull * 1024ull * 1024ull * 1024ull;
  static constexpr quint64 kFat32MarginBytes = 64ull * 1024ull * 1024ull;
  static constexpr quint64 kMinBytes = 1ull * 1024ull * 1024ull;
  static quint64 maxBytes(FileSystemKind kind);

  /// Создаёт файл `casper-rw` в корне смонтированного раздела и размечает его ext4
  static Result createStore(const QString &mountPoint, quint64 sizeBytes,
                            const LogFn &log = nullptr, const CancelFn &cancelled = nullptr);
};

} // namespace lufsus
