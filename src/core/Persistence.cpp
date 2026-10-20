#include "core/Persistence.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

namespace lufus {

quint64 Persistence::maxBytes(FileSystemKind kind)
{
  if (kind == FileSystemKind::Fat32) {
    return kFat32LimitBytes - kFat32MarginBytes;
  }
  //--- NTFS/ext4/exFAT файлового предела 4 ГиБ не имеют: реальный размер
  //    ограничивает вызывающий код по свободному месту на носителе ---
  return kFat32LimitBytes * 16ull;
}

bool Persistence::isCasper(const QString &distroId)
{
  return kindFor(distroId) == PersistenceKind::Casper;
}

PersistenceKind Persistence::kindFor(const QString &distroId)
{
  if (distroId == QLatin1String("ubuntu") || distroId == QLatin1String("mint")) {
    return PersistenceKind::Casper;
  }
  if (distroId == QLatin1String("debian")) {
    return PersistenceKind::LiveBoot;
  }
  return PersistenceKind::None;
}

QString Persistence::kernelToken(PersistenceKind kind)
{
  //--- casper читает `persistent`, live-boot — `persistence` ---
  return kind == PersistenceKind::LiveBoot ? QStringLiteral("persistence")
                                           : QStringLiteral("persistent");
}

const QString &Persistence::partitionLabel()
{
  static const QString label = QStringLiteral("persistence");
  return label;
}

const QString &Persistence::liveBootConfigName()
{
  static const QString name = QStringLiteral("persistence.conf");
  return name;
}

const QString &Persistence::storeFileName()
{
  static const QString name = QStringLiteral("writable");
  return name;
}

Persistence::Result Persistence::createStore(const QString &mountPoint, quint64 sizeBytes,
                                             const LogFn &log, const CancelFn &cancelled)
{
  Result result;

  const auto isCancelled = [&cancelled]() { return cancelled != nullptr && cancelled(); };
  if (isCancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufus::Persistence", "Persistence creation cancelled");
    return result;
  }

  if (sizeBytes < kMinBytes) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Persistence size is too small");
    return result;
  }

  const QString filePath = QDir(mountPoint).filePath(storeFileName());
  QFile file(filePath);
  if (!file.open(QIODevice::WriteOnly)) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to create persistence file: %1")
                       .arg(file.errorString());
    return result;
  }
  if (!file.resize(qint64(sizeBytes))) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to allocate persistence file: %1")
                       .arg(file.errorString());
    file.close();
    return result;
  }
  file.close();

  if (log) {
    log(QCoreApplication::translate("lufus::Persistence", "Created persistence file: %1").arg(filePath));
  }

  //--- ext4 поверх файла: casper монтирует его как файловую систему образа ---
  QString tool = QStandardPaths::findExecutable(QStringLiteral("mkfs.ext4"));
  if (tool.isEmpty()) {
    tool = QStandardPaths::findExecutable(QStringLiteral("mkfs.ext2"));
  }
  if (tool.isEmpty()) {
    result.error = QCoreApplication::translate("lufus::Persistence", "mkfs.ext4 not found: persistence cannot be formatted");
    return result;
  }

  if (isCancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufus::Persistence", "Persistence creation cancelled");
    return result;
  }

  QProcess process;
  process.start(tool, {QStringLiteral("-F"), QStringLiteral("-q"),
                       QStringLiteral("-L"), storeFileName(), filePath});
  if (!process.waitForStarted(30000)) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to start %1").arg(tool);
    return result;
  }

  while (!process.waitForFinished(200)) {
    if (isCancelled()) {
      process.kill();
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufus::Persistence", "Persistence creation cancelled");
      return result;
    }
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to format persistence file: %1")
                       .arg(QString::fromLocal8Bit(process.readAllStandardError()).trimmed());
    return result;
  }

  if (log) {
    log(QCoreApplication::translate("lufus::Persistence", "Persistence file ready: %1").arg(filePath));
  }

  result.ok = true;
  return result;
}

Persistence::Result Persistence::prepareLiveBoot(const QString &mountPoint,
                                                 const LogFn &log, const CancelFn &cancelled)
{
  Result result;

  const auto isCancelled = [&cancelled]() { return cancelled != nullptr && cancelled(); };
  if (isCancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufus::Persistence", "Persistence creation cancelled");
    return result;
  }

  //--- live-boot монтирует раздел с меткой `persistence` и читает из его корня
  //    `persistence.conf`; строка `/ union` складывает весь корень через overlay ---
  const QString filePath = QDir(mountPoint).filePath(liveBootConfigName());
  QFile file(filePath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to create persistence config: %1")
                       .arg(file.errorString());
    return result;
  }
  if (file.write("/ union\n") < 0 || !file.flush()) {
    result.error = QCoreApplication::translate("lufus::Persistence", "Failed to write persistence config: %1")
                       .arg(file.errorString());
    file.close();
    return result;
  }
  file.close();

  if (log) {
    log(QCoreApplication::translate("lufus::Persistence", "Created persistence config: %1").arg(filePath));
  }

  result.ok = true;
  return result;
}

} // namespace lufus
