#include "core/SyslinuxTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace lufsus {

namespace {

/// Запуск syslinux с возможностью отмены: ждём короткими интервалами, чтобы
/// не блокировать интерфейс на всё время работы утилиты
SyslinuxTool::Result runProcess(const QString &executable, const QStringList &arguments, int timeoutMs,
                                const SyslinuxTool::LogFn &log,
                                const SyslinuxTool::CancelFn &cancelled)
{
  SyslinuxTool::Result result;

  QProcess process;
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start(executable, arguments);
  if (!process.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool",
                                               "Failed to start %1: %2")
                       .arg(executable, process.errorString());
    return result;
  }

  if (log != nullptr) {
    log(QStringLiteral("%1 %2").arg(executable, arguments.join(QLatin1Char(' '))));
  }

  qint64 elapsed = 0;
  QString collected;
  while (process.state() != QProcess::NotRunning) {
    if (cancelled != nullptr && cancelled()) {
      process.kill();
      process.waitForFinished(5000);
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Syslinux install cancelled");
      return result;
    }
    if (process.waitForFinished(200)) {
      break;
    }
    collected += QString::fromLocal8Bit(process.readAll());
    elapsed += 200;
    if (elapsed >= timeoutMs) {
      process.kill();
      process.waitForFinished(5000);
      result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "%1 timed out").arg(executable);
      return result;
    }
  }

  collected += QString::fromLocal8Bit(process.readAll());
  for (const QString &line : collected.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
    const QString trimmed = line.trimmed();
    if (!trimmed.isEmpty() && log != nullptr) {
      log(trimmed);
    }
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "%1 exited with code %2")
                       .arg(executable)
                       .arg(process.exitCode());
    return result;
  }

  result.ok = true;
  return result;
}

} // namespace

QString SyslinuxTool::shareDirectory(const QString &executablePath)
{
  if (executablePath.isEmpty()) {
    return QString();
  }
  QStringList candidates;
  const QDir binDir = QFileInfo(executablePath).absoluteDir();
  //--- В nix-пакете: $out/bin/syslinux и $out/share/syslinux ---
  candidates << QDir::cleanPath(binDir.filePath(QStringLiteral("../share/syslinux")));
  candidates << QDir::cleanPath(binDir.filePath(QStringLiteral("../lib/syslinux")));
  candidates << QStringLiteral("/usr/share/syslinux");
  candidates << QStringLiteral("/usr/lib/syslinux");
  candidates << QStringLiteral("/nix/var/nix/profiles/default/share/syslinux");

  for (const QString &candidate : candidates) {
    if (QFileInfo::exists(candidate + QStringLiteral("/ldlinux.c32"))) {
      return candidate;
    }
  }
  return QString();
}

QByteArray SyslinuxTool::mbrBootstrap(bool gpt)
{
  const Info info = locate();
  if (!info.valid() || info.shareDir.isEmpty()) {
    return QByteArray();
  }

  //--- gptmbr.bin: цепной загрузчик для GPT, mbr.bin — для MBR ---
  const QString name = gpt ? QStringLiteral("gptmbr.bin") : QStringLiteral("mbr.bin");

  QFile file(QDir(info.shareDir).filePath(name));
  if (!file.open(QIODevice::ReadOnly)) {
    return QByteArray();
  }
  const QByteArray data = file.read(440);
  if (data.size() != 440) {
    return QByteArray();
  }
  return data;
}

QString SyslinuxTool::version(const QString &executablePath)
{
  if (executablePath.isEmpty()) {
    return QString();
  }
  QProcess process;
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start(executablePath, {QStringLiteral("--version")});
  if (!process.waitForFinished(10000)) {
    return QString();
  }
  const QString output = QString::fromLocal8Bit(process.readAll());
  static const QRegularExpression pattern(QStringLiteral("(\\d+\\.\\d+)"));
  const QRegularExpressionMatch match = pattern.match(output);
  return match.hasMatch() ? match.captured(1) : QString();
}

SyslinuxTool::Info SyslinuxTool::locate()
{
  Info info;
  const QStringList names{QStringLiteral("syslinux"), QStringLiteral("extlinux")};
  for (const QString &name : names) {
    const QString path = QStandardPaths::findExecutable(name);
    if (!path.isEmpty()) {
      info.executable = path;
      break;
    }
  }
  if (info.executable.isEmpty()) {
    return info;
  }
  info.shareDir = shareDirectory(info.executable);
  info.version = version(info.executable);
  return info;
}

bool SyslinuxTool::available()
{
  const Info info = locate();
  return info.valid() && !info.shareDir.isEmpty();
}

bool SyslinuxTool::isSafeDirectory(const QString &directory)
{
  const QString normalized = normalizeDirectory(directory);
  for (const QChar &symbol : normalized) {
    if (symbol.unicode() < 0x20) {
      return false;
    }
  }
  const QStringList parts = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    if (part == QLatin1String("..") || part == QLatin1String(".")) {
      return false;
    }
    if (part.contains(QLatin1Char('\\')) || part.contains(QLatin1Char(':'))) {
      return false;
    }
  }
  return true;
}

QString SyslinuxTool::normalizeDirectory(const QString &directory)
{
  QString value = directory.trimmed();
  if (value.isEmpty() || value == QLatin1String("/")) {
    return QStringLiteral("/");
  }
  if (!value.startsWith(QLatin1Char('/'))) {
    value.prepend(QLatin1Char('/'));
  }
  while (value.size() > 1 && value.endsWith(QLatin1Char('/'))) {
    value.chop(1);
  }
  return value;
}

SyslinuxTool::Result SyslinuxTool::install(const QString &partitionPath, const QString &directory,
                                           const LogFn &log, const CancelFn &cancelled)
{
  Result result;

  if (cancelled != nullptr && cancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Syslinux install cancelled");
    return result;
  }

  if (!isSafeDirectory(directory)) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Unsafe syslinux directory: %1")
                       .arg(directory);
    return result;
  }

  const Info info = locate();
  if (!info.valid()) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool",
                                               "syslinux not found: BIOS boot cannot be installed");
    return result;
  }

  const QString dir = normalizeDirectory(directory);
  if (log != nullptr) {
    if (!info.version.isEmpty()) {
      log(QCoreApplication::translate("lufsus::SyslinuxTool", "Using syslinux %1")
              .arg(info.version));
    } else {
      log(QCoreApplication::translate("lufsus::SyslinuxTool", "Using syslinux: %1")
              .arg(info.executable));
    }
  }

  const QStringList arguments{QStringLiteral("--install"), QStringLiteral("--force"),
                              QStringLiteral("--directory"), dir, partitionPath};
  return runProcess(info.executable, arguments, 120000, log, cancelled);
}

SyslinuxTool::Result SyslinuxTool::installModules(const QString &mountPoint, const QString &directory,
                                                  const LogFn &log)
{
  Result result;

  if (!isSafeDirectory(directory)) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Unsafe syslinux directory: %1")
                       .arg(directory);
    return result;
  }

  const Info info = locate();
  if (!info.valid() || info.shareDir.isEmpty()) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool",
                                               "syslinux module directory not found");
    return result;
  }

  const QString normalized = normalizeDirectory(directory);
  QString relative = normalized;
  while (relative.startsWith(QLatin1Char('/'))) {
    relative.remove(0, 1);
  }
  const QString targetDir = relative.isEmpty() ? mountPoint
                                               : QDir(mountPoint).filePath(relative);
  if (!QDir().mkpath(targetDir)) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Failed to create directory: %1")
                       .arg(targetDir);
    return result;
  }

  const QDir source(info.shareDir);
  const QStringList filters{QStringLiteral("*.c32")};
  const QStringList modules = source.entryList(filters, QDir::Files);
  int copied = 0;
  for (const QString &module : modules) {
    const QString target = QDir(targetDir).filePath(module);
    if (QFileInfo::exists(target) && !QFile::remove(target)) {
      result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Failed to replace module: %1")
                         .arg(module);
      return result;
    }
    if (!QFile::copy(source.filePath(module), target)) {
      result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Failed to copy module: %1")
                         .arg(module);
      return result;
    }
    ++copied;
  }

  if (log != nullptr) {
    log(QCoreApplication::translate("lufsus::SyslinuxTool", "Syslinux modules copied: %1")
            .arg(copied));
  }

  result.ok = true;
  return result;
}

SyslinuxTool::Result SyslinuxTool::ensureConfig(const QString &mountPoint, const QString &directory,
                                                const LogFn &log)
{
  Result result;

  if (mountPoint.isEmpty() || !isSafeDirectory(directory)) {
    result.error = QCoreApplication::translate("lufsus::SyslinuxTool", "Unsafe syslinux directory: %1")
                       .arg(directory);
    return result;
  }

  const QString normalized = normalizeDirectory(directory);
  QString relative = normalized;
  while (relative.startsWith(QLatin1Char('/'))) {
    relative.remove(0, 1);
  }
  const QString targetDir = relative.isEmpty() ? mountPoint
                                               : QDir(mountPoint).filePath(relative);

  const QString syslinuxCfg = QDir(targetDir).filePath(QStringLiteral("syslinux.cfg"));
  if (QFileInfo::exists(syslinuxCfg)) {
    //--- Конфиг уже под именем SYSLINUX (Arch/дистрибутивы с syslinux.cfg) ---
    result.ok = true;
    return result;
  }

  const QString isolinuxCfg = QDir(targetDir).filePath(QStringLiteral("isolinux.cfg"));
  if (!QFileInfo::exists(isolinuxCfg)) {
    //--- Конфига нет: не ошибка, но BIOS-меню может не появиться ---
    if (log != nullptr) {
      log(QCoreApplication::translate("lufsus::SyslinuxTool",
                                      "No syslinux/isolinux config found in %1")
              .arg(normalized));
    }
    result.ok = true;
    return result;
  }

  if (!QFile::copy(isolinuxCfg, syslinuxCfg)) {
    result.error = QCoreApplication::translate(
        "lufsus::SyslinuxTool", "Failed to create syslinux.cfg from isolinux.cfg");
    return result;
  }

  if (log != nullptr) {
    log(QCoreApplication::translate("lufsus::SyslinuxTool",
                                    "Created syslinux.cfg from isolinux.cfg"));
  }

  result.ok = true;
  return result;
}

} // namespace lufsus
