#include "core/BootloaderInstaller.h"

#include "core/GrubTool.h"
#include "core/MountGuard.h"
#include "core/SyslinuxTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace lufsus {

bool BootloaderInstaller::supports(const Input &input, QString *reason)
{
  auto reject = [reason](const QString &text) {
    if (reason != nullptr) {
      *reason = text;
    }
    return false;
  };

  if (input.target != TargetSystem::Bios) {
    return reject(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                              "BIOS bootloader is only installed for the BIOS target"));
  }
  if (input.fileSystem != FileSystemKind::Fat32) {
    return reject(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                              "BIOS bootloader install requires FAT32"));
  }

  const QString bootloader = input.bootloader.toLower();
  if (bootloader != QLatin1String("isolinux") && bootloader != QLatin1String("syslinux") && bootloader != QLatin1String("grub")) {
    if (bootloader.isEmpty()) {
      return reject(QCoreApplication::translate(
          "lufsus::BootloaderInstaller",
          "No supported BIOS bootloader found in the image (Syslinux/isolinux/grub)"));
    }
    return reject(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                              "Unsupported BIOS bootloader: %1")
                          .arg(input.bootloader));
  }
  return true;
}

QString BootloaderInstaller::bootloaderDirectory(const QString &mountPoint)
{
  if (mountPoint.isEmpty()) {
    return QString();
  }

  //--- Приоритет: isolinux, затем syslinux; ищем каталог с конфигом или ядром ---
  const QStringList candidates{
      QStringLiteral("isolinux"),      QStringLiteral("boot/isolinux"),
      QStringLiteral("syslinux"),      QStringLiteral("boot/syslinux"),
      QStringLiteral("arch/boot/syslinux"),
  };
  const QStringList markers{
      QStringLiteral("isolinux.cfg"), QStringLiteral("syslinux.cfg"),
      QStringLiteral("isolinux.bin"), QStringLiteral("ldlinux.c32"),
      QStringLiteral("ldlinux.sys"),
  };

  for (const QString &candidate : candidates) {
    const QDir dir(QDir(mountPoint).filePath(candidate));
    if (!dir.exists()) {
      continue;
    }
    for (const QString &marker : markers) {
      if (dir.exists(marker)) {
        return QLatin1Char('/') + candidate;
      }
    }
  }

  const QDir root(mountPoint);
  for (const QString &marker : markers) {
    if (root.exists(marker)) {
      return QStringLiteral("/");
    }
  }
  return QString();
}

QString BootloaderInstaller::grubDirectory(const QString &mountPoint)
{
  if (mountPoint.isEmpty()) {
    return QString();
  }

  //--- Fedora/openSUSE кладут GRUB BIOS в boot/grub2, Debian/Ubuntu — в boot/grub.
  //    Каталог считаем пригодным, если в нём есть модули i386-pc или конфиг. ---
  const QStringList candidates{
      QStringLiteral("boot/grub2"),
      QStringLiteral("boot/grub"),
  };

  for (const QString &candidate : candidates) {
    const QDir dir(QDir(mountPoint).filePath(candidate));
    if (!dir.exists()) {
      continue;
    }
    if (dir.exists(QStringLiteral("i386-pc")) || dir.exists(QStringLiteral("grub.cfg"))) {
      return QLatin1Char('/') + candidate;
    }
  }
  return QString();
}

BootloaderInstaller::Result BootloaderInstaller::stage(const Input &input, const LogFn &log,
                                                       const CancelFn &cancelled)
{
    Result result;

    if (cancelled != nullptr && cancelled()) {
        result.cancelled = true;
        return result;
    }

    QString reason;
    if (!supports(input, &reason)) {
        if (log != nullptr) {
            log(reason);
        }
        result.ok = true; // не ошибка: просто нет BIOS-загрузчика для установки
        return result;
    }

    const QString bootloader = input.bootloader.toLower();

    if (bootloader == QLatin1String("grub")) {
        //--- GRUB BIOS: модули i386-pc уже распакованы вместе с содержимым
        //    образа (boot/grub2/i386-pc), копировать нечего. Сам загрузочный код
        //    поставит grub-install после размонтирования раздела. Достаточно
        //    запомнить каталог GRUB и отметить, что установка нужна. ---
        const QString grubDir = grubDirectory(input.mountPoint);
        if (grubDir.isEmpty()) {
            if (log != nullptr) {
                log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                "GRUB boot directory not found: skipping bootloader"));
            }
            result.ok = true;
            return result;
        }

        if (log != nullptr) {
            log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                            "Preparing %1 in %2 for %3")
                    .arg(bootloader, grubDir,
                         input.distroId.isEmpty() ? QStringLiteral("Linux") : input.distroId));
        }

        result.ok = true;
        result.applied = true;
        result.directory = grubDir;
        return result;
    }

    const QString directory = bootloaderDirectory(input.mountPoint);
    if (directory.isEmpty()) {
        if (log != nullptr) {
            log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                            "Bootloader directory not found: skipping bootloader modules"));
        }
        result.ok = true;
        return result;
    }

    if (log != nullptr) {
        log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                        "Preparing %1 in %2 for %3")
                .arg(bootloader, directory, input.distroId.isEmpty() ? QStringLiteral("Linux") : input.distroId));
    }

    //--- Syslinux/isolinux ---
    if (!SyslinuxTool::available()) {
        if (log != nullptr) {
            log(QCoreApplication::translate(
                "lufsus::BootloaderInstaller",
                "Warning: syslinux is not installed: legacy BIOS boot will not be available"));
        }
        result.ok = true;
        return result;
    }

    const SyslinuxTool::Result modules = SyslinuxTool::installModules(input.mountPoint, directory, log);
    result.log << modules.log;
    if (modules.cancelled) {
        result.cancelled = true;
        return result;
    }
    if (!modules.ok) {
        result.error = modules.error;
        return result;
    }

    //--- SYSLINUX ищет syslinux.cfg, а образы кладут isolinux.cfg: без этой
    //    копии загрузчик печатает «No configuration file found». Патч метки/
    //    persistence (BootConfigPatcher) уже применён к isolinux.cfg, поэтому
    //    копия унаследует актуальные значения. ---
    const SyslinuxTool::Result config = SyslinuxTool::ensureConfig(input.mountPoint, directory, log);
    result.log << config.log;
    if (!config.ok) {
        result.error = config.error;
        return result;
    }

    result.ok = true;
    result.applied = true;
    result.directory = directory;
    return result;
}

BootloaderInstaller::Result BootloaderInstaller::installBootSector(const Input &input, const LogFn &log,
                                                                   const CancelFn &cancelled)
{
    Result result;

    if (cancelled != nullptr && cancelled()) {
        result.cancelled = true;
        return result;
    }

    const QString bootloader = input.bootloader.toLower();
    const QString directory = input.directory.isEmpty() ? QStringLiteral("/") : input.directory;

    if (bootloader == QLatin1String("grub")) {
        //--- GRUB BIOS: grub-install должен видеть ФС раздела (чтобы записать
        //    search.fs_uuid в core.img), поэтому раздел временно монтируем.
        //    Загрузочный код ставим на ВЕСЬ носитель: core.img уходит в зазор
        //    перед первым разделом. ---
        QString mountError;
        const QString tempMount = MountGuard::createTempDir(QStringLiteral("lufsus-grub-"), &mountError);
        if (tempMount.isEmpty()) {
            result.error = mountError;
            return result;
        }

        const MountGuard::Result mounted = MountGuard::mount(input.partitionPath, tempMount,
                                                            input.fileSystem, log);
        if (!mounted.ok) {
            result.error = mounted.error;
            QDir(tempMount).rmdir(tempMount);
            return result;
        }

        const QString grubDir = grubDirectory(tempMount);
        if (grubDir.isEmpty()) {
            result.error = QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                       "GRUB directory not found in partition root");
            MountGuard::unmount(tempMount, true);
            QDir(tempMount).rmdir(tempMount);
            return result;
        }

        //--- diskPath — весь носитель: grub-install пишет MBR и core.img в зазор
        //    перед первым разделом. Без него (fallback на раздел) загрузка сломана. ---
        const QString device = input.diskPath.isEmpty() ? input.partitionPath : input.diskPath;
        const QString modulesDir = tempMount + grubDir + QLatin1String("/i386-pc");
        const GrubTool::Result install =
            GrubTool::installBios(device, tempMount, modulesDir, log, cancelled);
        result.log << install.log;

        if (install.ok && !install.cancelled) {
            //--- grub-install выставляет prefix=($root)/grub, поэтому конфиг
            //    образа (boot/grub2/grub.cfg) копируем в /grub/grub.cfg: без него
            //    GRUB останавливается на приглашении без меню. ---
            const QString cfgSrc = tempMount + grubDir + QLatin1String("/grub.cfg");
            if (QFile::exists(cfgSrc)) {
                const QString grubPrefixDir = tempMount + QLatin1String("/grub");
                QDir().mkpath(grubPrefixDir);
                const QString cfgDst = grubPrefixDir + QLatin1String("/grub.cfg");
                if (QFile::exists(cfgDst)) {
                    QFile::remove(cfgDst);
                }
                if (!QFile::copy(cfgSrc, cfgDst) && log != nullptr) {
                    log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                    "Warning: failed to copy GRUB configuration"));
                }
            }
        }

        //--- grub-install и копия конфига писали в смонтированную ФС: даём
        //    данным дойти до носителя честным размонтированием, ленивое —
        //    только аварийным откатом (иначе на FAT32 конфиг может не улечься). ---
        MountGuard::Result unmounted = MountGuard::unmount(tempMount, false);
        if (!unmounted.ok) {
            unmounted = MountGuard::unmount(tempMount, true);
        }
        QDir(tempMount).rmdir(tempMount);

        if (install.cancelled) {
            result.cancelled = true;
            return result;
        }
        if (!install.ok) {
            result.error = install.error;
            return result;
        }
        if (!unmounted.ok) {
            result.error = unmounted.error;
            return result;
        }

        if (log != nullptr) {
            log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                            "GRUB BIOS boot sector installed on %1").arg(device));
        }

        result.ok = true;
        result.applied = true;
        return result;
    }

    //--- Syslinux/isolinux ---
    const QString syslinuxDirectory =
        input.directory.isEmpty() ? QStringLiteral("/") : input.directory;

    const SyslinuxTool::Result install =
        SyslinuxTool::install(input.partitionPath, syslinuxDirectory, log, cancelled);
    if (install.cancelled) {
        result.cancelled = true;
        return result;
    }
    if (!install.ok) {
        result.error = install.error;
        return result;
    }

    if (log != nullptr) {
        log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                        "Syslinux boot sector installed on %1").arg(input.partitionPath));
    }

    result.ok = true;
    result.applied = true;
    return result;
}

} // namespace lufsus
