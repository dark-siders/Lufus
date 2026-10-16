#include "core/GrubTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace lufsus {

namespace {

bool findTool(const QString &name, QString *path = nullptr)
{
    const QString found = QStandardPaths::findExecutable(name);
    if (found.isEmpty()) {
        return false;
    }
    if (path) {
        *path = found;
    }
    return true;
}

bool runProcess(const QString &program, const QStringList &args,
                const GrubTool::LogFn &log, const GrubTool::CancelFn &cancelled,
                QString *output, QString *error)
{
    if (!findTool(program)) {
        if (error) {
            *error = QCoreApplication::translate("lufsus::GrubTool", "%1 not found in PATH").arg(program);
        }
        return false;
    }

    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForStarted(10000)) {
        if (error) {
            *error = QCoreApplication::translate("lufsus::GrubTool", "Failed to start %1: %2").arg(program, proc.errorString());
        }
        return false;
    }

    while (proc.state() == QProcess::Running) {
        if (cancelled != nullptr && cancelled()) {
            proc.kill();
            proc.waitForFinished(2000);
            if (error) {
                *error = QCoreApplication::translate("lufsus::GrubTool", "Cancelled");
            }
            return false;
        }
        if (!proc.waitForFinished(500)) {
            if (log && proc.canReadLine()) {
                log(QString::fromLocal8Bit(proc.readLine()).trimmed());
            }
        }
    }

    if (output) {
        *output = QString::fromLocal8Bit(proc.readAllStandardOutput());
    }
    if (error) {
        *error = QString::fromLocal8Bit(proc.readAllStandardError());
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (error && error->isEmpty()) {
            *error = QCoreApplication::translate("lufsus::GrubTool", "%1 exited with code %2").arg(program, QString::number(proc.exitCode()));
        }
        return false;
    }

    if (log && !output->isEmpty()) {
        log(*output);
    }
    return true;
}

} // namespace

bool GrubTool::available()
{
    return findTool(QStringLiteral("grub-install")) && findTool(QStringLiteral("grub-mkimage"));
}

GrubTool::Result GrubTool::copyModules(const QString &sourceDir, const QString &targetDir,
                                       const LogFn &log, const CancelFn &cancelled)
{
    Result result;
    QDir source(sourceDir);
    if (!source.exists()) {
        result.error = QCoreApplication::translate("lufsus::GrubTool", "Source GRUB modules directory not found: %1").arg(sourceDir);
        return result;
    }

    QDir target(targetDir);
    if (!target.exists()) {
        if (!target.mkpath(QLatin1String("."))) {
            result.error = QCoreApplication::translate("lufsus::GrubTool", "Failed to create target GRUB modules directory: %1").arg(targetDir);
            return result;
        }
    }

    const QStringList modules = source.entryList(QDir::Files | QDir::NoSymLinks);
    if (modules.isEmpty()) {
        result.error = QCoreApplication::translate("lufsus::GrubTool", "No GRUB modules found in %1").arg(sourceDir);
        return result;
    }

    int copied = 0;
    for (const QString &module : modules) {
        if (cancelled != nullptr && cancelled()) {
            result.cancelled = true;
            return result;
        }
        const QString srcPath = source.filePath(module);
        const QString dstPath = target.filePath(module);
        if (!QFile::copy(srcPath, dstPath)) {
            if (log) {
                log(QCoreApplication::translate("lufsus::GrubTool", "Failed to copy %1").arg(module));
            }
        } else {
            ++copied;
        }
    }

    if (log) {
        log(QCoreApplication::translate("lufsus::GrubTool", "Copied %1 GRUB modules to %2").arg(copied).arg(targetDir));
    }
    result.ok = true;
    return result;
}

GrubTool::Result GrubTool::installBios(const QString &devicePath, const QString &bootDirectory,
                                       const LogFn &log, const CancelFn &cancelled)
{
    return installBios(devicePath, bootDirectory, QString(), log, cancelled);
}

GrubTool::Result GrubTool::installBios(const QString &devicePath, const QString &bootDirectory,
                                       const QString &modulesDirectory, const LogFn &log,
                                       const CancelFn &cancelled)
{
    Result result;

    if (!available()) {
        result.error = QCoreApplication::translate("lufsus::GrubTool", "grub-install or grub-mkimage not found in PATH");
        return result;
    }

    if (log) {
        log(QCoreApplication::translate("lufsus::GrubTool", "Installing GRUB BIOS on %1 (boot-directory=%2)").arg(devicePath, bootDirectory));
    }

    QStringList args{
        QStringLiteral("--target=i386-pc"),
        QStringLiteral("--boot-directory=") + bootDirectory,
        QStringLiteral("--no-floppy"),
    };
    if (!modulesDirectory.isEmpty()) {
        //--- Модули i386-pc из самого образа: core.img собирается grub-mkimage
        //    ровно той версии GRUB, что и в образе. ---
        args << (QStringLiteral("--directory=") + modulesDirectory);
    }
    args << devicePath;

    QString output, error;
    const bool ok = runProcess(QStringLiteral("grub-install"), args,
                               log, cancelled, &output, &error);
    if (!ok) {
        result.error = error.isEmpty() ? QCoreApplication::translate("lufsus::GrubTool", "grub-install failed") : error;
        if (log && !error.isEmpty()) {
            log(error);
        }
        return result;
    }

    if (log) {
        log(QCoreApplication::translate("lufsus::GrubTool", "GRUB BIOS installed successfully"));
    }
    result.ok = true;
    return result;
}

} // namespace lufsus