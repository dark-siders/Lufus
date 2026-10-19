//--- Безопасное стирание носителя: перезапись всех байтов нулями или
//    случайными данными. Разрушительно; подтверждает пользователь в GUI ---
#pragma once

#include <QString>
#include <QStringList>

#include <functional>

namespace lufus {

class SecureErase {
public:
  struct Options {
    QString devicePath;
    /// st_rdev из ревалидации: 0 — проверку идентичности пропустить
    /// (тесты пишут в обычные файлы)
    quint64 expectedRdev = 0;
    /// true — случайные данные из /dev/urandom, иначе нули
    bool randomData = false;
    /// Размер блока в буферном режиме (регулярные файлы/тесты). Для блочного
    /// узла используется O_DIRECT с блоком 1 МиБ — см. SecureErase.cpp
    quint64 blockSize = 4ull * 1024ull * 1024ull;
  };

  struct Result {
    bool ok = false;
    bool cancelled = false;
    QString error;
    QStringList log;
    quint64 bytesWritten = 0;
    quint64 bytesTotal = 0;
  };

  using ProgressFn = std::function<void(quint64 done, quint64 total)>;
  using CancelFn = std::function<bool()>;

  /// Перезаписать носитель целиком. Прогресс — по байтам, отмена проверяется
  /// между блоками (уже записанное не откатывается).
  static Result run(const Options &options, const ProgressFn &progress, const CancelFn &cancelled);
};

} // namespace lufus
