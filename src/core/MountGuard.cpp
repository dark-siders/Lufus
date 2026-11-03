#include "core/MountGuard.h"

#include "core/FilesystemFormatter.h"
#include "core/MountInfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTimer>

#include <sys/stat.h>

namespace lufus {

namespace {
int runCommand(const QString &program, const QStringList &arguments, QString *error)
{
  const QString resolved = QStandardPaths::findExecutable(program);
  if (resolved.isEmpty()) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Utility %1 not found").arg(program);
    }
    return -1;
  }

  QProcess process;
  process.start(resolved, arguments);
  if (!process.waitForStarted(10000)) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "Failed to launch %1: %2").arg(program, process.errorString());
    }
    return -1;
  }
  if (!process.waitForFinished(120000)) {
    process.kill();
    process.waitForFinished(2000);
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "%1 did not finish").arg(program);
    }
    return -1;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus", "%1: %2").arg(program,
                                 QString::fromLocal8Bit(process.readAllStandardError()).trimmed());
    }
    return process.exitCode();
  }
  return 0;
}

/// Раздел «/dev/sdb» — это «/dev/sdb1»… и наоборот: ищем оба направления
bool sameDevice(const QString &mounted, const QString &device)
{
  if (mounted == device) {
    return true;
  }
  return mounted.startsWith(device) && mounted.size() > device.size()
         && mounted.at(device.size()).isDigit();
}

} // namespace

QStringList MountGuard::busyMountPoints(const QString &devicePath, const QString &procMountInfoPath)
{
  QList<MountEntry> entries;
  if (procMountInfoPath.isEmpty()) {
    entries = MountInfo::read();
  } else {
    QFile file(procMountInfoPath);
    if (!file.open(QIODevice::ReadOnly)) {
      return QStringList();
    }
    entries = MountInfo::parse(file.readAll());
  }

  QStringList points;
  for (const MountEntry &entry : entries) {
    if (sameDevice(entry.blockDevice, devicePath)) {
      points.append(entry.mountPoint);
    }
  }
  points.removeDuplicates();
  return points;
}

MountGuard::Result MountGuard::unmount(const QString &mountPoint, bool lazy, const LogFn &log)
{
  Result result;
  if (mountPoint.isEmpty()) {
    result.error = QCoreApplication::translate("lufus::MountGuard", "Empty mount point");
    return result;
  }

  QStringList arguments{QStringLiteral("-n")};
  if (lazy) {
    arguments << QStringLiteral("-l");   // отложенное размонтирование
  }
  arguments << mountPoint;

  QString error;
  const int code = runCommand(QStringLiteral("umount"), arguments, &error);
  if (code != 0) {
    result.error = error;
    return result;
  }

  if (log) {
    log(QCoreApplication::translate("lufus", "Unmounted: %1").arg(mountPoint));
  }
  result.ok = true;
  return result;
}

MountGuard::Result MountGuard::unmountAll(const QString &devicePath, const LogFn &log, bool lazy)
{
  Result result;

  QStringList points = busyMountPoints(devicePath);
  if (log && !points.isEmpty()) {
    log(QCoreApplication::translate("lufus", "Device is busy: %1").arg(points.join(QStringLiteral(", "))));
  }

  for (const QString &point : std::as_const(points)) {
    if (protectedMountPoints().contains(point)) {
      result.error = QCoreApplication::translate("lufus", "Mount point %1 is a system mount, refusing to unmount").arg(point);
      return result;
    }
  }

  for (const QString &point : std::as_const(points)) {
    Result first = unmount(point, false, log);
    if (!first.ok && lazy) {
      first = unmount(point, true, log);
    }
    if (!first.ok) {
      result.error = first.error;
      return result;
    }
  }

  result.ok = true;
  return result;
}

MountGuard::Result MountGuard::mount(const QString &devicePath,
                                    const QString &mountPoint,
                                    FileSystemKind kind,
                                    const LogFn &log,
                                    Access access,
                                    bool force)
{
  Result result;

  const QFileInfo dirInfo(mountPoint);
  if (!dirInfo.exists() || !dirInfo.isDir()) {
    if (!QDir().mkpath(mountPoint)) {
      result.error = QCoreApplication::translate("lufus", "Failed to create directory %1").arg(mountPoint);
      return result;
    }
  }

  QStringList arguments{QStringLiteral("-o")};
  QStringList options{access == Access::ReadOnly ? QStringLiteral("ro") : QStringLiteral("rw")};
  if (kind == FileSystemKind::Ntfs || kind == FileSystemKind::Exfat) {
    options << QStringLiteral("uid=0") << QStringLiteral("gid=0");
  }
  //--- umask — опция FAT/NTFS/exFAT; ядро ext4 её не понимает и отвергает mount.
  //    Для ext4 оставляем только rw (доступ всё равно root-only на время записи). ---
  if (kind != FileSystemKind::Ext4) {
    options << QStringLiteral("umask=0077");   // ФС должна остаться доступна только root
  }
  //--- ntfs3 помечает том dirty после сырой записи мимо драйвера и потом
  //    отказывается монтировать его без force. ---
  if (kind == FileSystemKind::Ntfs && force) {
    options << QStringLiteral("force");
  }
  arguments << options.join(QLatin1Char(',')) << devicePath << mountPoint;

  QString error;
  if (runCommand(QStringLiteral("mount"), arguments, &error) != 0) {
    result.error = error.isEmpty() ? QCoreApplication::translate("lufus", "Failed to mount %1").arg(devicePath) : error;
    return result;
  }

  if (log) {
    log(QCoreApplication::translate("lufus", "Mounted: %1 -> %2 (%3)")
            .arg(devicePath, mountPoint, FilesystemFormatter::filesystemType(kind)));
  }
  result.ok = true;
  return result;
}

MountGuard::Result MountGuard::verifyUnmounted(const QString &devicePath)
{
  Result result;
  const QStringList points = busyMountPoints(devicePath);
  if (!points.isEmpty()) {
    result.error = QCoreApplication::translate("lufus", "Device is still mounted: %1").arg(points.join(QStringLiteral(", ")));
    return result;
  }
  result.ok = true;
  return result;
}

QString MountGuard::createTempDir(const QString &prefix, QString *error)
{
  QString base = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
  if (base.isEmpty()) {
    base = QStringLiteral("/tmp");
  }

  for (int attempt = 0; attempt < 32; ++attempt) {
    const QString candidate =
        QStringLiteral("%1/%2%3-%4")
            .arg(base, prefix, QString::number(attempt), QString::number(QRandomGenerator::global()->generate(), 16));
    if (QFileInfo::exists(candidate)) {
      continue;
    }
    if (::mkdir(QFile::encodeName(candidate).constData(), 0700) == 0) {
      if (error != nullptr) {
        error->clear();
      }
      return candidate;
    }
  }

  if (error != nullptr) {
    *error = QCoreApplication::translate("lufus", "Failed to create a temporary mount directory under %1").arg(base);
  }
  return QString();
}

} // namespace lufus