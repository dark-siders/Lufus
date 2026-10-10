#pragma once

#include <QString>
#include <QStringList>
#include <functional>

namespace lufsus {

class GrubTool
{
public:
    struct Result {
        bool ok = false;
        bool cancelled = false;
        QString error;
        QString log;
    };

    using LogFn = std::function<void(const QString &)>;
    using CancelFn = std::function<bool()>;

    /// Проверить наличие grub-install и grub-mkimage в PATH
    static bool available();

    /// Скопировать модули GRUB i386-pc из образа (sourceDir = <mount>/boot/grub2/i386-pc)
    /// в целевой каталог на примонтированном разделе.
    static Result copyModules(const QString &sourceDir, const QString &targetDir,
                              const LogFn &log, const CancelFn &cancelled);

    /// Установить GRUB BIOS на раздел: grub-install --target=i386-pc --boot-directory=<bootDir> <device>
    static Result installBios(const QString &devicePath, const QString &bootDirectory,
                              const LogFn &log, const CancelFn &cancelled);
};

} // namespace lufsus