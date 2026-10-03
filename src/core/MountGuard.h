//--- Размонтирование носителя и монтирование целевого раздела ---
#pragma once

#include "core/Types.h"

#include <QString>
#include <functional>

namespace lufsus {

class MountGuard {
public:
  struct Result {
    bool ok = false;
    QString error;
  };

  using LogFn = std::function<void(const QString &line)>;

  /// Точки монтирования, занятые разделом носителя или самим носителем
  static QStringList busyMountPoints(const QString &devicePath,
                                     const QString &procMountInfoPath = QString());

  /// Размонтировать носитель и все его разделы; lazy — только если обычное не вышло
  static Result unmountAll(const QString &devicePath, const LogFn &log = {}, bool lazy = true);

  /// Размонтировать одну точку монтирования
  static Result unmount(const QString &mountPoint, bool lazy = false, const LogFn &log = {});

  /// Монтирование раздела в каталог с правами пользователя
  static Result mount(const QString &devicePath,
                      const QString &mountPoint,
                      FileSystemKind kind,
                      const LogFn &log = {});

  /// Проверка, что носитель свободен: ничего не смонтировано
  static Result verifyUnmounted(const QString &devicePath);

  /// Каталог для временного монтирования: mkdtemp в $TMPDIR
  static QString createTempDir(const QString &prefix, QString *error);
};

} // namespace lufsus