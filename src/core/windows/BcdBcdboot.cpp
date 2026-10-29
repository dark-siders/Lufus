#include "core/windows/BcdBcdboot.h"

#include "core/windows/WimTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>

namespace lufus {

QString BcdBcdboot::winePath()
{
  return QStandardPaths::findExecutable(QStringLiteral("wine"));
}

bool BcdBcdboot::isWineAvailable()
{
  return !winePath().isEmpty();
}

bool BcdBcdboot::extractBcdboot(const QString &wimPath, int imageIndex,
                               const QString &destDir, QString *destExe,
                               QString *error)
{
  if (wimPath.isEmpty()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "WIM path is empty");
    return false;
  }
  if (imageIndex < 1) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "Invalid WIM image index");
    return false;
  }
  if (destDir.isEmpty()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "Destination directory is empty");
    return false;
  }

  if (!QDir().mkpath(destDir)) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "Failed to create directory");
    return false;
  }

  const QString srcInWim = QStringLiteral("/Windows/System32/bcdboot.exe");
  const QString dstPath = destDir + QStringLiteral("/bcdboot.exe");
  QFile::remove(dstPath);

  QString extractError;
  if (!WimTool::extractPath(wimPath, imageIndex, srcInWim, destDir, &extractError)) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "Failed to extract bcdboot.exe from WIM: %1")
                           .arg(extractError);
    return false;
  }

  //--- extractPath кладёт с сохранением структуры каталогов ---
  const QString extracted = destDir + QStringLiteral("/Windows/System32/bcdboot.exe");
  if (QFileInfo::exists(extracted)) {
    QFile::remove(dstPath);
    if (!QFile::rename(extracted, dstPath)) {
      // try copy
      QFile::remove(dstPath);
      if (!QFile::copy(extracted, dstPath)) {
        if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                        "Failed to prepare bcdboot.exe");
        return false;
      }
      QFile::remove(extracted);
    }
  } else if (!QFileInfo::exists(dstPath)) {
    //--- поиск ---
    const QStringList matches = QDir(destDir).entryList(QStringList() << QStringLiteral("bcdboot.exe"),
                                                        QDir::Files, QDir::Name);
    if (matches.isEmpty()) {
      if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                      "bcdboot.exe was not extracted");
      return false;
    }
    QFile::rename(destDir + QStringLiteral("/") + matches.first(), dstPath);
  }

  if (destExe) *destExe = dstPath;
  return true;
}

bool BcdBcdboot::build(const Options &options, LogFn log, CancelFn cancelled,
                      QString *error)
{
  if (options.wimPath.isEmpty()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "WIM path is empty");
    return false;
  }
  if (options.windowsMount.isEmpty() || options.espMount.isEmpty()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "Windows and ESP mount points are required");
    return false;
  }
  if (!QFileInfo::exists(options.windowsMount)) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "Windows mount point does not exist");
    return false;
  }
  if (!QFileInfo::exists(options.espMount)) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "ESP mount point does not exist");
    return false;
  }

  const QString wine = winePath();
  if (wine.isEmpty()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "wine is not installed (required to run bcdboot.exe)");
    return false;
  }

  //--- Создаём временную директорию для bcdboot ---
  QTemporaryDir tempDir;
  if (!tempDir.isValid()) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "Failed to create temporary directory");
    return false;
  }

  //--- Копируем WIM/ESD во временную директорию, чтобы избежать проблем с
  //    read-only ISO/монтированием и блокировками ---
  QString wimToUse = options.wimPath;
  if (!options.wimPath.isEmpty() && QFileInfo::exists(options.wimPath)) {
    QFileInfo wimInfo(options.wimPath);
    QString ext = wimInfo.suffix().toLower();
    if (ext.isEmpty()) {
      ext = QStringLiteral("wim");
    }
    const QString wimCopy = tempDir.path() + QStringLiteral("/install.") + ext;
    QFile::remove(wimCopy);
    if (QFile::copy(options.wimPath, wimCopy)) {
      QFile(wimCopy).setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                    QFileDevice::ReadGroup | QFileDevice::ReadOther);
      wimToUse = wimCopy;
    }
  }

  QString bcdbootExe;
  QString extractErr;
  if (!extractBcdboot(wimToUse, options.imageIndex, tempDir.path(), &bcdbootExe, &extractErr)) {
    if (error) *error = extractErr;
    return false;
  }

  if (log) log(QCoreApplication::translate("lufus::BcdBcdboot", "Extracted bcdboot.exe from WIM"));

  //--- Настраиваем wine-префикс и маппинг дисков ---
  const QString winePrefix = tempDir.path() + QStringLiteral("/wineprefix");
  QDir().mkpath(winePrefix);
  qputenv("WINEPREFIX", winePrefix.toLocal8Bit());
  qputenv("WINEDEBUG", "-all");
  qputenv("WINEDLLOVERRIDES", "mscoree,mshtml=");

  const QString dosdevices = winePrefix + QStringLiteral("/dosdevices");
  QDir().mkpath(dosdevices);
  // C: -> Windows partition
  QFile::remove(dosdevices + QStringLiteral("/c:"));
  QFile::link(options.windowsMount, dosdevices + QStringLiteral("/c:"));
  // S: -> ESP
  QFile::remove(dosdevices + QStringLiteral("/s:"));
  QFile::link(options.espMount, dosdevices + QStringLiteral("/s:"));

  if (log) log(QCoreApplication::translate("lufus::BcdBcdboot",
                                           "Mapped Windows to C: and ESP to S: for bcdboot"));

  //--- Запускаем bcdboot ---
  // bcdboot C:\Windows /s S: /f UEFI /l ru-RU
  QStringList args;
  args << QStringLiteral("C:\\Windows")
       << QStringLiteral("/s") << QStringLiteral("S:")
       << QStringLiteral("/f") << QStringLiteral("UEFI");
  if (!options.locale.isEmpty()) {
    args << QStringLiteral("/l") << options.locale;
  }

  if (log) log(QCoreApplication::translate("lufus::BcdBcdboot", "Running bcdboot..."));

  QProcess proc;
  proc.setWorkingDirectory(tempDir.path());
  proc.setEnvironment(QProcess::systemEnvironment() << QStringLiteral("WINEPREFIX=") + winePrefix
                                                      << QStringLiteral("WINEDEBUG=-all")
                                                      << QStringLiteral("WINEDLLOVERRIDES=mscoree,mshtml="));
  QStringList fullArgs;
  fullArgs << bcdbootExe;
  fullArgs << args;
  proc.start(wine, fullArgs);
  if (!proc.waitForStarted(10000)) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot", "Failed to start wine/bcdboot");
    return false;
  }

  while (!proc.waitForFinished(2000)) {
    if (cancelled && cancelled()) {
      proc.kill();
      proc.waitForFinished(3000);
      if (error) *error = QCoreApplication::translate("lufus", "Write cancelled");
      return false;
    }
  }

  const QByteArray out = proc.readAllStandardOutput();
  const QByteArray err = proc.readAllStandardError();
  const QString output = QString::fromLocal8Bit(out) + QString::fromLocal8Bit(err);

  if (log && !output.trimmed().isEmpty()) {
    log(output.trimmed());
  }

  if (proc.exitCode() != 0) {
    if (error) *error = QCoreApplication::translate("lufus::BcdBcdboot",
                                                    "bcdboot failed with exit code %1: %2")
                           .arg(proc.exitCode())
                           .arg(output.trimmed());
    return false;
  }

  if (log) log(QCoreApplication::translate("lufus::BcdBcdboot", "bcdboot completed successfully"));
  return true;
}

} // namespace lufus
