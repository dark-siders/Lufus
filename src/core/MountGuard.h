//--- Размонтирование носителя и монтирование целевого раздела ---
#pragma once

#include "core/Types.h"

#include <QString>
#include <functional>

namespace lufus {

class MountGuard {
public:
  struct Result {
    bool ok = false;
    QString error;
  };

  using LogFn = std::function<void(const QString &line)>;

  /// Режим доступа к монтируемой ФС. ReadOnly нужен, чтобы «забронировать»
  /// раздел под себя: udisks/devmon не монтируют уже смонтированное устройство,
  /// а ro-монтирование ничего не пишет в ФС.
  enum class Access {
    ReadWrite,
    ReadOnly,
  };

  /// Точки монтирования, занятые разделом носителя или самим носителем
  static QStringList busyMountPoints(const QString &devicePath,
                                     const QString &procMountInfoPath = QString());

  /// Размонтировать носитель и все его разделы; lazy — только если обычное не вышло
  static Result unmountAll(const QString &devicePath, const LogFn &log = {}, bool lazy = true);

  /// Размонтировать одну точку монтирования
  static Result unmount(const QString &mountPoint, bool lazy = false, const LogFn &log = {});

  /// Монтирование раздела в каталог с правами пользователя.
  /// force — только для NTFS: ntfs3 отказывается монтировать том с флагом
  /// dirty (например, после сырой записи в раздел), и без `force` mount падает
  /// с «volume is dirty and "force" flag is not set».
  static Result mount(const QString &devicePath,
                      const QString &mountPoint,
                      FileSystemKind kind,
                      const LogFn &log = {},
                      Access access = Access::ReadWrite,
                      bool force = false);

  /// Проверка, что носитель свободен: ничего не смонтировано
  static Result verifyUnmounted(const QString &devicePath);

  /// Каталог для временного монтирования: mkdtemp в $TMPDIR
  static QString createTempDir(const QString &prefix, QString *error);
};

} // namespace lufus