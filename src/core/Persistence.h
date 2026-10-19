//--- Persistence для Linux Live (casper): файл с ext4 в корне раздела.
//    Начиная с Ubuntu 20.04 / Mint 20 casper ищет файл с именем `writable`
//    (старое имя `casper-rw` используется только для раздела с меткой casper-rw) ---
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
  };

  using LogFn = std::function<void(const QString &)>;
  using CancelFn = std::function<bool()>;

  /// Файл persistence понимают casper-образы (Ubuntu/Mint; Debian Live на
  /// live-boot использует свою схему и не поддерживается). В нашей
  /// детекции casper-дистрибутив определяется как «ubuntu».
  static bool isCasper(const QString &distroId);

  /// FAT32 не хранит файлы в 4 ГиБ и больше — оставляем запас на метаданные.
  static constexpr quint64 kFat32LimitBytes = 4ull * 1024ull * 1024ull * 1024ull;
  static constexpr quint64 kFat32MarginBytes = 64ull * 1024ull * 1024ull;
  static constexpr quint64 kMinBytes = 1ull * 1024ull * 1024ull;

  /// Имя файла persistence, которое ищет casper (Ubuntu 20.04+/Mint 20+).
  static const QString &storeFileName();

  static quint64 maxBytes(FileSystemKind kind);

  /// Создаёт файл `writable` в корне смонтированного раздела и размечает его ext4
  static Result createStore(const QString &mountPoint, quint64 sizeBytes,
                            const LogFn &log = nullptr, const CancelFn &cancelled = nullptr);
};

} // namespace lufsus
