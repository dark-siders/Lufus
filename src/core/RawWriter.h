//--- Побайтовая запись образа на носитель (режим DD) и обратная проверка ---
#pragma once

#include <QString>
#include <functional>

namespace lufsus {

//--- Побайтовая запись: образ копируется на носитель без разметки и ФС ---
class RawWriter {
public:
  struct Options {
    QString imagePath;                   ///< Путь к образу (ISO/IMG) или к устройству-источнику
    QString devicePath;                  ///< Куда писать: /dev/sdb или путь к файлу в тестах
    bool verify = false;                 ///< Обратное чтение после записи
    quint64 blockSize = 4ull * 1024 * 1024;///< Размер порции чтения и записи
    quint64 maxBytes = 0;                ///< Ограничение объёма; 0 — брать размер образа
    bool sync = true;                    ///< fsync в конце записи
    /// Ожидаемый st_rdev носителя (из ревалидации воркера); 0 — не проверять
    /// (в тестах цель — обычный файл). Сверяется при каждом открытии.
    quint64 expectedRdev = 0;
  };

  struct Limits {
    quint64 imageSize = 0;               ///< Размер источника
    quint64 deviceSize = 0;              ///< Размер носителя, если его удалось определить
    quint64 bytesToWrite = 0;            ///< Сколько реально запишем
    bool deviceSizeKnown = false;
    QString error;                       ///< Непустая — запись запрещена
  };

  struct Result {
    quint64 bytesWritten = 0;
    quint64 bytesTotal = 0;
    quint64 bytesVerified = 0;
    bool verified = false;               ///< Проверка выполнена и пройдена
    bool cancelled = false;
    QString error;
    QString stageMessage;
  };

  using ProgressFn = std::function<void(quint64 done, quint64 total)>;
  using CancelFn = std::function<bool()>;

  /// Проверка носителя и образа до записи: помещается ли образ, известен ли размер
  static Limits checkLimits(const Options &options);

  /// Полная запись; progress вызывается из рабочего потока
  static Result run(const Options &options,
                    const ProgressFn &progress = {},
                    const CancelFn &cancelled = {});

  /// Только обратное чтение носителя и сверка с образом, без записи
  static Result verify(const Options &options,
                       const ProgressFn &progress = {},
                       const CancelFn &cancelled = {});

  /// Размер блочного устройства в байтах; 0 — определить не удалось
  static quint64 deviceSize(const QString &devicePath);

private:
  static Result writeBlocks(int deviceFd, const QString &imagePath, quint64 total,
                            const Options &options, const ProgressFn &progress,
                            const CancelFn &cancelled);
  static Result verifyBlocks(int deviceFd, const QString &imagePath, quint64 total,
                             quint64 blockSize, const ProgressFn &progress,
                             const CancelFn &cancelled);
};

} // namespace lufsus
