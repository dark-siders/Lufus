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

    /// Установить GRUB BIOS: grub-install --target=i386-pc --boot-directory=<bootDir> <device>.
    /// devicePath — ВЕСЬ носитель (/dev/sdb), не раздел: grub-install пишет загрузочный
    /// код в MBR и core.img в зазор перед первым разделом.
    static Result installBios(const QString &devicePath, const QString &bootDirectory,
                              const LogFn &log, const CancelFn &cancelled);

    /// То же, но с явным каталогом модулей i386-pc из образа (--directory).
    /// Позволяет собрать core.img модулями самой версии GRUB образа, не полагаясь
    /// на системный grub-mkimage и совпадение версий.
    static Result installBios(const QString &devicePath, const QString &bootDirectory,
                              const QString &modulesDirectory, const LogFn &log,
                              const CancelFn &cancelled);
};

} // namespace lufsus