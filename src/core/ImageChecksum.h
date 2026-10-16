//--- Контрольные суммы образа: MD5, SHA-1 и SHA-256 за один проход по файлу ---
#pragma once

#include <QByteArray>
#include <QString>

#include <functional>

namespace lufsus {

//--- Алгоритмы, которые показывает Rufus ---
enum class ChecksumAlgorithm {
  Md5,
  Sha1,
  Sha256
};

class ImageChecksum {
public:
  struct Result {
    bool ok = false;
    bool cancelled = false;
    QString error;
    quint64 bytes = 0;                 ///< Сколько байт прочитано
    QByteArray md5;                    ///< Hex-строки или пусто при ошибке
    QByteArray sha1;
    QByteArray sha256;
  };

  using ProgressFn = std::function<void(quint64 done, quint64 total)>;
  using CancelFn = std::function<bool()>;

  /// Посчитать все три хэша за один проход. Файл читается блоками: память не растёт.
  static Result compute(const QString &path, const ProgressFn &progress = {},
                        const CancelFn &cancelled = {});

  /// Hex-строка нужного алгоритма из результата (пусто, если не считан)
  static QByteArray digest(const Result &result, ChecksumAlgorithm algorithm);

  /// Имя алгоритма: "MD5", "SHA-1", "SHA-256"
  static QString algorithmName(ChecksumAlgorithm algorithm);

  /// Подобрать алгоритм по длине hex-строки (32/40/64); иначе вернуть false
  static bool algorithmForHexLength(int length, ChecksumAlgorithm *algorithm);
};

} // namespace lufsus
