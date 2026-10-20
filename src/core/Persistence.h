//--- Persistence для Linux Live. Два семейства механизмов:
//    * casper (Ubuntu/Mint): файл `writable` (ext4) в корне раздела, параметр
//      ядра `persistent`; ищется с Ubuntu 20.04 / Mint 20.
//    * live-boot (Debian Live и производные): ОТДЕЛЬНЫЙ раздел с меткой
//      `persistence`, файл `persistence.conf` в его корне, параметр ядра
//      `persistence`.
//    casper-путь остаётся основным и не меняется; live-boot добавлен отдельной
//    веткой (см. журнал AGENTS.md). ---
#pragma once

#include "core/Types.h"

#include <QString>

#include <functional>

namespace lufus {

/// Семейство механизма persistence (по детекту дистрибутива образа)
enum class PersistenceKind {
  None,     ///< образ не поддерживает persistence
  Casper,   ///< Ubuntu/Mint: файл `writable` в контентном разделе
  LiveBoot, ///< Debian Live: отдельный раздел `persistence` + persistence.conf
};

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

  /// Механизм persistence, поддерживаемый образом данного семейства.
  static PersistenceKind kindFor(const QString &distroId);

  /// Старое имя оставляем как удобный предикат casper-ветки.
  static bool isCasper(const QString &distroId);

  /// Опция командной строки ядра для механизма (casper — `persistent`,
  /// live-boot — `persistence`).
  static QString kernelToken(PersistenceKind kind);

  /// Метка раздела, который ищет live-boot.
  static const QString &partitionLabel();

  /// Имя файла, описывающего точки монтирования live-boot.
  static const QString &liveBootConfigName();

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

  /// Готовит live-boot-раздел, уже смонтированный в mountPoint: пишет
  /// `persistence.conf` (строка `/ union`). Сам раздел размечает IsoWriter.
  static Result prepareLiveBoot(const QString &mountPoint,
                                const LogFn &log = nullptr, const CancelFn &cancelled = nullptr);
};

} // namespace lufus
