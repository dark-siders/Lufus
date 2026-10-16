//--- Установка загрузчика на готовый раздел образа (BIOS: Syslinux) ---
#pragma once

#include "core/Types.h"

#include <QString>
#include <QStringList>
#include <functional>

namespace lufsus {

class BootloaderInstaller {
public:
  struct Input {
    QString distroId;                 ///< fedora, ubuntu, arch… — только для журнала
    QString bootloader;               ///< isolinux/syslinux/grub из IsoImageInfo
    TargetSystem target = TargetSystem::Bios;
    FileSystemKind fileSystem = FileSystemKind::Fat32;
    QString mountPoint;               ///< Смонтированный раздел с содержимым образа
    QString partitionPath;            ///< /dev/sdb1
    QString diskPath;                 ///< /dev/sdb — весь носитель (цель grub-install)
    QString directory;                ///< Каталог загрузчика внутри ФС, заполняет stage()
  };

  struct Result {
    bool ok = false;
    bool applied = false;             ///< Загрузчик реально установлен
    bool cancelled = false;
    QString error;
    QString directory;                ///< Каталог загрузчика, заполняет stage()
    QStringList log;
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;

  /// Возможна ли установка BIOS-загрузчика для этого образа.
  /// reason — почему нет (для журнала), может быть пустым.
  static bool supports(const Input &input, QString *reason = nullptr);

  /// Каталог загрузчика в образе: «/isolinux», «/syslinux», «/» или пусто
  static QString bootloaderDirectory(const QString &mountPoint);

  /// Каталог GRUB в образе: «/boot/grub2», «/boot/grub» или пусто.
  /// GRUB BIOS не требует копирования модулей: содержимое образа (включая
  /// i386-pc) уже распаковано на раздел, а загрузочный код ставит grub-install.
  static QString grubDirectory(const QString &mountPoint);

  /// Скопировать модули Syslinux в смонтированный раздел (до размонтирования)
  static Result stage(const Input &input, const LogFn &log = {}, const CancelFn &cancelled = {});

  /// Установить загрузочный сектор на раздел (после размонтирования)
  static Result installBootSector(const Input &input, const LogFn &log = {},
                                  const CancelFn &cancelled = {});
};

} // namespace lufsus
