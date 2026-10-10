#include "core/windows/WindowsApplier.h"

#include "core/windows/RegistryHive.h"
#include "core/windows/WimTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <algorithm>

namespace lufsus {

namespace {

/// Запись во временный каталог. Неудача — это ошибка этапа, а не повод
/// пропустить правку молча: молчаливый пропуск выглядел бы как успех.
bool writeTempFile(const QString &path, const QByteArray &content, QString *error)
{
  const QDir dir = QFileInfo(path).dir();
  if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufsus::WindowsApplier",
                      "Failed to create directory %1").arg(dir.absolutePath());
    }
    return false;
  }
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufsus::WindowsApplier",
                      "Failed to write %1: %2").arg(path, file.errorString());
    }
    return false;
  }
  if (!content.isEmpty() && file.write(content) != content.size()) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufsus::WindowsApplier",
                      "Failed to write %1: %2").arg(path, file.errorString());
    }
    return false;
  }
  file.close();
  return true;
}

}  // namespace

QString WindowsApplier::missingReason()
{
  QStringList missingParts;
  if (!WimTool::isAvailable()) {
    missingParts << WimTool::missingReason();
  }
  if (!RegistryHive::isAvailable()) {
    missingParts << RegistryHive::missingReason();
  }
  return missingParts.join(QStringLiteral("; "));
}

WindowsApplier::Result WindowsApplier::applyWimActions(const QList<TransformAction> &actions,
                                                        const QString &mountPoint,
                                                        const LogFn &log,
                                                        const CancelFn &isCancelled)
{
  Result result;

  const auto note = [&result, &log](const QString &line) {
    result.log << line;
    if (log) {
      log(line);
    }
  };
  const auto fail = [&result](const QString &message) {
    result.ok = false;
    result.error = message;
    return result;
  };
  const auto isStop = [&result, &isCancelled]() {
    if (isCancelled && isCancelled()) {
      result.cancelled = true;
      result.ok = false;
    }
    return result.cancelled;
  };

  //--- Отбираем только то, что лежит внутри WIM: файловые преобразования
  //    выполняет распаковка, повторная правка того же файла тут не нужна ---
  QList<TransformAction> wimActions;
  for (const TransformAction &action : actions) {
    const bool touchesWim = action.type == TransformAction::Type::PatchRegistry
                            || (action.type == TransformAction::Type::InjectUnattend
                                && action.injectIntoBootWim);
    if (touchesWim) {
      wimActions << action;
    }
  }
  if (wimActions.isEmpty()) {
    result.ok = true;
    return result;
  }

  if (isStop()) {
    return result;
  }
  if (!WimTool::isAvailable()) {
    return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                   "Cannot modify the Windows image: %1").arg(WimTool::missingReason()));
  }
  const bool needsRegistry = std::any_of(
      wimActions.cbegin(), wimActions.cend(),
      [](const TransformAction &action) { return action.type == TransformAction::Type::PatchRegistry; });
  if (needsRegistry && !RegistryHive::isAvailable()) {
    return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                   "Cannot modify the Windows image: %1").arg(RegistryHive::missingReason()));
  }
  if (mountPoint.isEmpty()) {
    return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                   "Windows modifications require a mounted partition"));
  }

  //--- Порядок WIM сохраняем: в boot.wim сначала правится реестр, затем
  //    кладётся unattend, и всё это одной командой update ---
  QStringList wimPaths;
  for (const TransformAction &action : wimActions) {
    if (action.wimPath.isEmpty()) {
      return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                     "Transformation does not specify a WIM file"));
    }
    if (!wimPaths.contains(action.wimPath, Qt::CaseInsensitive)) {
      wimPaths << action.wimPath;
    }
  }

  //--- Временный каталог живёт до конца этапа: извлечённый hive и unattend
  //    возвращаются в образ, а на носителе не остаются ---
  QTemporaryDir tempDir;
  if (!tempDir.isValid()) {
    return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                   "Failed to create a temporary directory: %1").arg(tempDir.errorString()));
  }

  for (const QString &wimPath : wimPaths) {
    if (isStop()) {
      return result;
    }

    const QString wimFile = QDir(mountPoint).filePath(wimPath);
    if (!QFileInfo::exists(wimFile)) {
      return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                     "WIM file not found on the media: %1").arg(wimPath));
    }

    //--- Какой образ грузится, решает заголовок WIM (Boot Index), а не наша
    //    догадка: в стандартном boot.wim два образа (1 — Windows PE,
    //    2 — Windows Setup), и Boot Index обычно равен 2. Правка образа 1
    //    молча ни к чему не приводит — Setup его не видит, и unattend, и LabConfig
    //    теряются без единой ошибки ---
    QString bootIndexError;
    const int bootIndex = WimTool::bootIndex(wimFile, &bootIndexError);
    if (bootIndex < 0) {
      return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                     "Cannot read the boot image index of %1: %2").arg(wimPath, bootIndexError));
    }
    //--- Загрузочный образ не задан (0) — цель по умолчанию первый образ ---
    const int imageIndex = bootIndex > 0 ? bootIndex : 1;
    note(QCoreApplication::translate("lufsus::WindowsApplier", "Boot image index of %1: %2")
             .arg(wimPath).arg(imageIndex));

    QList<WimUpdate> updates;
    for (const TransformAction &action : wimActions) {
      if (action.wimPath.compare(wimPath, Qt::CaseInsensitive) != 0) {
        continue;
      }
      if (isStop()) {
        return result;
      }

      WimUpdate update;
      update.kind = WimUpdate::Kind::Add;

      if (action.type == TransformAction::Type::PatchRegistry) {
        QString error;
        if (!RegistryHive::isSafeKeySpec(action.hivePrefix, action.hiveKeyPath)) {
          return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                         "Unsafe registry key in job: %1").arg(action.hiveKeyPath));
        }

        const QString hivePathInWim = WimTool::normalizePath(action.hivePath);
        const QString hiveDir = QDir(tempDir.path()).filePath(QStringLiteral("hive"));
        if (!WimTool::extractPath(wimFile, imageIndex, hivePathInWim, hiveDir, &error)) {
          return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                         "Failed to extract %1 from %2: %3")
                          .arg(action.hivePath, wimPath, error));
        }

        const QString fsHivePath = hivePathInWim.startsWith(QLatin1Char('/'))
                                       ? hivePathInWim.mid(1)
                                       : hivePathInWim;
        const QString hiveFile = QDir(hiveDir).filePath(fsHivePath);
        note(QCoreApplication::translate("lufsus::WindowsApplier", "Extracted %1 from %2")
                 .arg(hivePathInWim, wimPath));

        if (!RegistryHive::applyDwords(hiveFile, action.hivePrefix, action.hiveKeyPath,
                                      action.values, isCancelled, &error)) {
          if (isStop()) {
            return result;
          }
          return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                         "Failed to patch %1 in %2: %3")
                          .arg(action.hiveKeyPath, wimPath, error));
        }
        note(QCoreApplication::translate("lufsus::WindowsApplier", "Registry key %1 patched in %2")
                 .arg(action.hiveKeyPath, wimPath));

        update.pathInWim = hivePathInWim;
        update.sourcePath = hiveFile;
      } else {
        //--- Autounattend.xml кладём в корень boot.wim: Windows Setup ищет его
        //    именно там, а не в каталоге Panther носителя ---
        update.pathInWim = QStringLiteral("/Autounattend.xml");
        const QString sourceFile =
            QDir(tempDir.path()).filePath(QStringLiteral("Autounattend.xml"));
        QString error;
        if (!writeTempFile(sourceFile, action.content, &error)) {
          return fail(error);
        }
        update.sourcePath = sourceFile;
      }

      updates << update;
    }

    if (updates.isEmpty()) {
      continue;
    }

    QString error;
    if (!WimTool::update(wimFile, imageIndex, updates, isCancelled, &error)) {
      if (isStop()) {
        return result;
      }
      return fail(QCoreApplication::translate("lufsus::WindowsApplier",
                     "Failed to update %1: %2").arg(wimPath, error));
    }

    result.patchedWims += 1;
    note(QCoreApplication::translate("lufsus::WindowsApplier", "Updated %1 (%2 change(s))")
             .arg(wimPath).arg(updates.size()));
  }

  if (isStop()) {
    return result;
  }

  result.ok = true;
  return result;
}

}  // namespace lufsus