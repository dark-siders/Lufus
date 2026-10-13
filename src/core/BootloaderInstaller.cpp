#include "core/BootloaderInstaller.h"

#include "core/GrubTool.h"
#include "core/MountGuard.h"
#include "core/SyslinuxTool.h"

#include <QCoreApplication>
#include <QDir>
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
                                              "Syslinux install requires FAT32"));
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

    if (bootloader == QLatin1String("grub")) {
        //--- GRUB BIOS: модули лежат в boot/grub2/i386-pc (Fedora) или boot/grub/i386-pc ---
        const QStringList grubModuleSources{
            QStringLiteral("boot/grub2/i386-pc"),
            QStringLiteral("boot/grub/i386-pc"),
        };
        const QString targetDir = input.mountPoint + QLatin1Char('/') + directory + QLatin1String("/i386-pc");

        bool modulesCopied = false;
        for (const QString &srcRel : grubModuleSources) {
            const QString srcAbs = input.mountPoint + QLatin1Char('/') + srcRel;
            QDir srcDir(srcAbs);
            if (srcDir.exists()) {
                if (log) {
                    log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                    "Found GRUB modules at %1").arg(srcRel));
                }
                const GrubTool::Result copyRes = GrubTool::copyModules(srcAbs, targetDir, log, cancelled);
                result.log << copyRes.log;
                if (copyRes.cancelled) {
                    result.cancelled = true;
                    return result;
                }
                if (!copyRes.ok) {
                    result.error = copyRes.error;
                    return result;
                }
                modulesCopied = true;
                break;
            }
        }
        if (!modulesCopied) {
            if (log) {
                log(QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                "Warning: GRUB i386-pc modules not found in image"));
            }
        }
    } else {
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
        //--- GRUB BIOS: need partition mounted for grub-install.
        //    The partition root contains /boot/grub2 (Fedora) or /boot/grub.
        //    Use --boot-directory=<mount> so grub finds /boot/grub2 under it. ---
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

        const QString bootDir = tempMount; // partition root, where /boot/grub2 lives
        if (!QDir(bootDir + QLatin1String("/boot/grub2")).exists()
            && !QDir(bootDir + QLatin1String("/boot/grub")).exists()) {
            result.error = QCoreApplication::translate("lufsus::BootloaderInstaller",
                                                       "GRUB directory not found in partition root");
            MountGuard::unmount(tempMount, true);
            QDir(tempMount).rmdir(tempMount);
            return result;
        }

        const GrubTool::Result install = GrubTool::installBios(input.partitionPath, bootDir, log, cancelled);
        result.log << install.log;

        MountGuard::unmount(tempMount, true);
        QDir(tempMount).rmdir(tempMount);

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
                                            "GRUB BIOS boot sector installed on %1").arg(input.partitionPath));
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
