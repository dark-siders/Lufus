#include "core/IsoExtractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

#if defined(LUFUS_HAVE_LIBARCHIVE)
#include <archive.h>
#include <archive_entry.h>
#endif

namespace lufsus {

namespace {
/// Единица вывода libarchive: файл, каталог или симлинк
constexpr qint64 kBlockSize = 64 * 1024;

IsoExtractor::Result runBsdtar(const QString &imagePath,
                              const QString &destinationDir,
                              const QString &prefix)
{
  IsoExtractor::Result result;
  result.usedProgram = QStringLiteral("bsdtar");

  const QString program = QStandardPaths::findExecutable(QStringLiteral("bsdtar"));
  if (program.isEmpty()) {
    result.error = QCoreApplication::translate("lufsus", "bsdtar not found: install libarchive-tools");
    return result;
  }

  //--- Аргументы префикса. Шаблоны bsdtar регистрозависимы, а пути в ISO
  //    приходят как от ISO9660 (верхний регистр), так и от Joliet (как в
  //    образе), поэтому перебираем все три варианта написания. Без этого
  //    фильтр молча отбрасывал бы EFI-каталог и ESP оставался бы пустым. ---
  QStringList arguments{QStringLiteral("-x"), QStringLiteral("-f"), imagePath};
  if (!prefix.isEmpty()) {
    QStringList variants{prefix, prefix.toLower(), prefix.toUpper()};
    for (const QString &variant : variants) {
      arguments << QStringLiteral("--include") << variant;
      arguments << QStringLiteral("--include") << variant + QStringLiteral("/*");
    }
  }

  QProcess process;
  process.setWorkingDirectory(destinationDir);
  process.start(program, arguments);

  if (!process.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufsus", "Failed to launch bsdtar: %1").arg(process.errorString());
    return result;
  }
  if (!process.waitForFinished(30 * 60 * 1000)) {
    process.kill();
    process.waitForFinished(2000);
    result.error = QCoreApplication::translate("lufsus", "bsdtar did not finish within 30 minutes");
    return result;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QCoreApplication::translate("lufsus", "bsdtar exited with code %1: %2")
                       .arg(process.exitCode())
                       .arg(QString::fromLocal8Bit(process.readAllStandardError()).trimmed());
    return result;
  }

  result.ok = true;

  //--- Считаем, что реально попало в каталог: без подсчёта штатный результат
  //    с нулём файлов неотличим от провала, и вызывающий код без нужды
  //    отправит работу в 7z (или объявит ошибку при его отсутствии) ---
  QDirIterator it(destinationDir, QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    it.next();
    result.files += 1;
    result.bytes += it.fileInfo().size();
  }
  return result;
}

#if defined(LUFUS_HAVE_LIBARCHIVE)

IsoExtractor::Result runLibarchive(const QString &imagePath,
                                   const QString &destinationDir,
                                   const IsoExtractor::LogFn &log,
                                   const QString &prefix)
{
  IsoExtractor::Result result;
  result.usedProgram = QStringLiteral("libarchive");

  struct archive *source = archive_read_new();
  if (source == nullptr) {
    result.error = QCoreApplication::translate("lufsus", "Failed to create the libarchive object");
    return result;
  }

  archive_read_support_format_iso9660(source);
#if defined(ARCHIVE_FORMAT_UDF)
  archive_read_support_format_udf(source);
#endif
  archive_read_support_filter_none(source);

  if (archive_read_open_filename(source, QFile::encodeName(imagePath).constData(), kBlockSize)
      != ARCHIVE_OK) {
    result.error = QCoreApplication::translate("lufsus", "libarchive could not open the image: %1")
                       .arg(QString::fromLocal8Bit(archive_error_string(source)));
    archive_read_free(source);
    return result;
  }

  struct archive *destination = archive_write_disk_new();
  if (destination == nullptr) {
    result.error = QCoreApplication::translate("lufsus", "Failed to create the libarchive destination");
    archive_read_free(source);
    return result;
  }
  archive_write_disk_set_options(destination, ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM
                                                  | ARCHIVE_EXTRACT_SECURE_NODOTDOT
                                                  | ARCHIVE_EXTRACT_SECURE_SYMLINKS);

  struct archive_entry *entry = nullptr;
  int status = ARCHIVE_OK;
  while ((status = archive_read_next_header(source, &entry)) == ARCHIVE_OK) {
    const QString name = QString::fromUtf8(archive_entry_pathname_utf8(entry));
    if (!prefix.isEmpty() && !name.startsWith(prefix, Qt::CaseInsensitive)) {
      archive_read_data_skip(source);
      continue;
    }

    if (!IsoExtractor::isSafeEntryPath(name)) {
      if (log) {
        log(QCoreApplication::translate("lufsus", "Skipped unsafe path in image: %1").arg(name));
      }
      archive_read_data_skip(source);
      continue;
    }

    if (log && result.files % 512 == 0) {
      log(QCoreApplication::translate("lufsus", "Files extracted: %1").arg(result.files));
    }

    if (archive_write_header(destination, entry) != ARCHIVE_OK) {
      result.error = QCoreApplication::translate("lufsus", "Failed to create %1: %2")
                         .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
      break;
    }

    const qint64 size = archive_entry_size(entry);
    if (size > 0) {
      const void *block = nullptr;
      size_t length = 0;
      la_int64_t offset = 0;   // смещение блока в файле
      while ((status = archive_read_data_block(source, &block, &length, &offset)) == ARCHIVE_OK) {
        if (archive_write_data_block(destination, block, length, offset) != ARCHIVE_OK) {
          result.error = QCoreApplication::translate("lufsus", "Write error for %1: %2")
                             .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
          break;
        }
        result.bytes += length;
      }
      if (!result.error.isEmpty()) {
        break;
      }
    }

    status = archive_write_finish_entry(destination);
    if (status != ARCHIVE_OK) {
      result.error = QCoreApplication::translate("lufsus", "Failed to finalise write for %1: %2")
                         .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
      break;
    }
    //--- Считаем только обычные файлы: каталоги, точки и симлинки не считаются ---
    if (archive_entry_filetype(entry) == AE_IFREG) {
      result.files += 1;
    }
  }

  if (result.error.isEmpty() && status != ARCHIVE_EOF && status != ARCHIVE_OK) {
    result.error = QCoreApplication::translate("lufsus", "Reading the image was interrupted: %1")
                       .arg(QString::fromLocal8Bit(archive_error_string(source)));
  }

  archive_write_free(destination);
  archive_read_close(source);
  archive_read_free(source);

  result.ok = result.error.isEmpty();
  return result;
}

#endif // LUFUS_HAVE_LIBARCHIVE

} // namespace

#if defined(LUFUS_HAVE_LIBARCHIVE)
namespace {

/// Есть ли в образе дескриптор UDF («NSR02»/«NSR03» в VRS после ISO9660).
///
/// nixpkgs-libarchive собран без UDF и видит UDF-образы Windows пустыми:
/// без этой проверки пустой результат принимался бы за честную пустоту
/// (например, в синтетических тестовых образах без файлов), и запись
/// молча продолжилась бы с пустым разделом.
bool imageHasUdf(const QString &imagePath)
{
  QFile file(imagePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return false;
  }
  //--- VRS начинается с сектора 16 (0x8000), дескрипторы идут через 2048 байт ---
  if (!file.seek(0x8000)) {
    return false;
  }
  const QByteArray head = file.read(64 * 2048);
  return head.contains("NSR02") || head.contains("NSR03");
}

} // namespace
#endif

bool IsoExtractor::libarchiveAvailable()
{
#if defined(LUFUS_HAVE_LIBARCHIVE)
  return true;
#else
  return false;
#endif
}

bool IsoExtractor::isSafeEntryPath(const QString &path)
{
  if (path.isEmpty() || path.startsWith(QLatin1Char('/'))) {
    return false;
  }
  if (path.size() >= 2 && path.at(1) == QLatin1Char(':')) {
    return false;   // путь вида C:/ — в образе не нужен
  }
  const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    if (part == QLatin1String("..")) {
      return false;
    }
  }
  return true;
}

IsoExtractor::Result IsoExtractor::extract(const QString &imagePath,
                                           const QString &destinationDir,
                                           const LogFn &log,
                                           const QString &prefix)
{
  Result result;

  const QFileInfo imageInfo(imagePath);
  if (!imageInfo.exists() || !imageInfo.isFile()) {
    result.error = QCoreApplication::translate("lufsus::IsoExtractor", "Image not found: %1").arg(imagePath);
    return result;
  }

  QDir destination(destinationDir);
  if (!destination.exists() && !QDir().mkpath(destinationDir)) {
    result.error = QCoreApplication::translate("lufsus", "Failed to create destination directory: %1").arg(destinationDir);
    return result;
  }

  //--- Смена каталога: libarchive пишет относительно текущего каталога ---
  const QString oldCwd = QDir::currentPath();
  if (!QDir::setCurrent(destinationDir)) {
    result.error = QCoreApplication::translate("lufsus", "Failed to change directory to %1").arg(destinationDir);
    return result;
  }

#if defined(LUFUS_HAVE_LIBARCHIVE)
  result = runLibarchive(imagePath, destinationDir, log, prefix);

  //--- Если libarchive ничего не извлёк, пустой результат не принимаем как
  //    успешный, но только когда это не честная пустота образа:
  //    * с префиксом — ISO9660/Joliet отдают разный регистр имён и фильтр
  //      по startsWith может не совпасть, пробуем bsdtar с перебором;
  //    * без префикса — так бывает на UDF-образах Windows, где libarchive
  //      собран без UDF и видит только пустой ISO9660-корень (imageHasUdf).
  //    Синтетический образ без файлов при этом принимается как успешный. ---
  if (result.ok && result.files == 0 && result.bytes == 0
      && (!prefix.isEmpty() || imageHasUdf(imagePath))) {
    if (log) {
      log(QCoreApplication::translate("lufsus",
                                       "libarchive extracted 0 files (prefix %1), trying bsdtar")
              .arg(prefix.isEmpty() ? QStringLiteral("-") : prefix));
    }
    result.ok = false;
  }

  //--- Восстановление каталога ---
  QDir::setCurrent(oldCwd);
  if (result.ok) {
    return result;
  }
  if (log) {
    log(QCoreApplication::translate("lufsus", "libarchive failed (%1), trying bsdtar").arg(result.error));
  }
#endif

  //--- Восстановление каталога перед fallback ---
  QDir::setCurrent(oldCwd);

  Result fallback = runBsdtar(imagePath, destinationDir, prefix);
  if (!fallback.ok || fallback.files == 0) {
    if (fallback.ok) {
      if (log) {
        log(QCoreApplication::translate("lufsus", "bsdtar extracted 0 files for prefix %1, trying p7zip").arg(prefix));
      }
      fallback.ok = false;
    }
    // попробуем 7z
    const QString p7z = QStandardPaths::findExecutable(QStringLiteral("7z"));
    if (!p7z.isEmpty()) {
      Result r7;
      r7.usedProgram = QStringLiteral("7z");
      QProcess proc;
      proc.setWorkingDirectory(destinationDir);
      QStringList args{QStringLiteral("x"), QStringLiteral("-y"), QStringLiteral("-o") + destinationDir, imagePath};
      if (!prefix.isEmpty()) {
        const QStringList variants{prefix, prefix.toLower(), prefix.toUpper()};
        for (const QString &v : variants) {
          args << v << v + QStringLiteral("/*");
        }
      }
      proc.start(p7z, args);
      if (proc.waitForStarted(10000) && proc.waitForFinished(30*60*1000) &&
          proc.exitStatus()==QProcess::NormalExit && proc.exitCode()==0) {
        // подсчитаем файлы грубо
        QDirIterator it(destinationDir, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
          it.next();
          r7.files++;
          r7.bytes += it.fileInfo().size();
        }
        if (!prefix.isEmpty()) {
          // можно оставить как есть (применим трансформации по префиксу)
        }
        r7.ok = true;
        if (log) log(QCoreApplication::translate("lufsus", "Contents extracted with 7z"));
        return r7;
      } else if (!proc.errorString().isEmpty() || proc.exitCode()!=0) {
        r7.error = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
        if (r7.error.isEmpty()) r7.error = proc.errorString();
      }
      if (!r7.ok) {
        if (result.error.isEmpty()) fallback.error = r7.error;
        else fallback.error = QCoreApplication::translate("lufsus","Extraction failed. libarchive: %1. bsdtar: %2. 7z: %3").arg(result.error,fallback.error,r7.error);
        return fallback;
      }
    }
    if (result.error.isEmpty()) {
      fallback.error = QCoreApplication::translate("lufsus", "Extraction failed: %1").arg(fallback.error);
    } else {
      fallback.error = QCoreApplication::translate("lufsus", "Extraction failed. libarchive: %1. bsdtar: %2")
                           .arg(result.error, fallback.error);
    }
    return fallback;
  }

  if (log) {
    if (prefix.isEmpty()) {
      log(QCoreApplication::translate("lufsus", "Contents extracted with bsdtar"));
    } else {
      log(QCoreApplication::translate("lufsus", "Contents extracted with bsdtar (prefix %1)").arg(prefix));
    }
  }
  return fallback;
}

QString IsoExtractor::describe(const Result &result)
{
  if (!result.ok) {
    return result.error;
  }
  return QCoreApplication::translate("lufsus", "Files extracted: %1, size: %2 bytes, method: %3")
      .arg(result.files)
      .arg(result.bytes)
      .arg(result.usedProgram);
}

namespace {

/// Нормализация пути внутри образа: прямые слэши, без ведущего и хвостового «/»
QString normalizeTransformPath(const QString &path)
{
  QString normalized = path;
  normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (normalized.startsWith(QLatin1Char('/'))) {
    normalized.remove(0, 1);
  }
  while (normalized.endsWith(QLatin1Char('/')) && normalized.size() > 1) {
    normalized.chop(1);
  }
  return normalized;
}

/// Попадает ли путь внутрь каталога-префикса. Префикс «EFI» пропускает «EFI/…»,
/// но не «EFImod/…» — иначе в ESP попало бы чужое содержимое.
bool pathInsidePrefix(const QString &path, const QString &prefix)
{
  if (prefix.isEmpty()) {
    return true;
  }
  if (!path.startsWith(prefix, Qt::CaseInsensitive)) {
    return false;
  }
  return path.size() == prefix.size() || path.at(prefix.size()) == QLatin1Char('/');
}

/// Запись содержимого трансформации в распакованное дерево.
/// Пустой content — осмысленное значение: appraiserres.dll заменяется пустым файлом,
/// поэтому файл создаётся в любом случае.
bool writeTransformFile(const QString &fullPath, const IsoExtractor::Transform &transform, QString *error)
{
  const QDir dir = QFileInfo(fullPath).dir();
  if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
    *error = QCoreApplication::translate("lufsus::IsoExtractor",
                    "Failed to create directory %1").arg(dir.absolutePath());
    return false;
  }

  QByteArray data = transform.content;
  if (data.isEmpty() && !transform.sourcePath.isEmpty()) {
    QFile source(transform.sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
      *error = QCoreApplication::translate("lufsus::IsoExtractor",
                      "Failed to read %1: %2").arg(transform.sourcePath, source.errorString());
      return false;
    }
    data = source.readAll();
  }

  QFile file(fullPath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    *error = QCoreApplication::translate("lufsus::IsoExtractor",
                    "Failed to write %1: %2").arg(fullPath, file.errorString());
    return false;
  }
  if (!data.isEmpty() && file.write(data) != data.size()) {
    *error = QCoreApplication::translate("lufsus::IsoExtractor",
                    "Failed to write %1: %2").arg(fullPath, file.errorString());
    return false;
  }
  file.close();
  return true;
}

/// Применение трансформаций к распакованному дереву раздела.
///
/// Сделано после распаковки, а не по ходу чтения архива: так трансформации
/// одинаково работают на обоих путях (libarchive и bsdtar) и не зависят от того,
/// встретился ли путь в образе. Инъекция файла, которого в образе нет, — обычный
/// случай, а не повод для тихого пропуска.
QString applyTransforms(const QString &destinationDir,
                        const std::vector<IsoExtractor::Transform> &transforms,
                        const IsoExtractor::LogFn &log,
                        const QString &prefix)
{
  const QString normalizedPrefix = normalizeTransformPath(prefix);
  const auto join = [&destinationDir](const QString &relative) {
    return destinationDir + QLatin1Char('/') + relative;
  };

  for (const IsoExtractor::Transform &transform : transforms) {
    const QString target = normalizeTransformPath(transform.targetPath);
    const QString newPath = normalizeTransformPath(transform.newPath);

    if (target.isEmpty() || !IsoExtractor::isSafeEntryPath(target)) {
      return QCoreApplication::translate("lufsus::IsoExtractor",
                     "Unsafe transformation path: %1").arg(transform.targetPath);
    }
    if (!pathInsidePrefix(target, normalizedPrefix)) {
      continue;   //--- преобразование относится к другому разделу (например, к основному) ---
    }
    if (transform.type == IsoExtractor::TransformType::Rename
        && !newPath.isEmpty() && !pathInsidePrefix(newPath, normalizedPrefix)) {
      continue;
    }

    const QString fullPath = join(target);
    const QFileInfo existing(fullPath);

    switch (transform.type) {
    case IsoExtractor::TransformType::Inject:
      if (existing.exists()) {
        if (log) {
          log(QCoreApplication::translate("lufsus::IsoExtractor",
                   "Kept existing file, injection skipped: %1").arg(target));
        }
        continue;
      }
      break;

    case IsoExtractor::TransformType::Delete:
      if (!existing.exists()) {
        if (log) {
          log(QCoreApplication::translate("lufsus::IsoExtractor",
                   "Nothing to delete: %1").arg(target));
        }
        continue;
      }
      if (!QFile::remove(fullPath)) {
        return QCoreApplication::translate("lufsus::IsoExtractor",
                       "Failed to delete %1").arg(target);
      }
      if (log) {
        log(QCoreApplication::translate("lufsus::IsoExtractor", "Deleted %1").arg(target));
      }
      continue;

    case IsoExtractor::TransformType::Rename: {
      if (newPath.isEmpty() || !IsoExtractor::isSafeEntryPath(newPath)) {
        return QCoreApplication::translate("lufsus::IsoExtractor",
                       "Unsafe rename target: %1").arg(transform.newPath);
      }
      if (!existing.exists()) {
        if (log) {
          log(QCoreApplication::translate("lufsus::IsoExtractor",
                   "Nothing to rename: %1").arg(target));
        }
        continue;
      }
      const QString renamed = join(newPath);
      const QDir dir = QFileInfo(renamed).dir();
      if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
        return QCoreApplication::translate("lufsus::IsoExtractor",
                       "Failed to create directory %1").arg(dir.absolutePath());
      }
      if (!QFile::rename(fullPath, renamed)) {
        return QCoreApplication::translate("lufsus::IsoExtractor",
                       "Failed to rename %1 to %2").arg(target, newPath);
      }
      if (log) {
        log(QCoreApplication::translate("lufsus::IsoExtractor", "Renamed %1 to %2").arg(target, newPath));
      }
      continue;
    }

    case IsoExtractor::TransformType::Replace:
      break;
    }

    QString error;
    if (!writeTransformFile(fullPath, transform, &error)) {
      return error;
    }
    if (log) {
      log(QCoreApplication::translate("lufsus::IsoExtractor",
               "Wrote %1 (%2 bytes)").arg(target).arg(transform.content.size()));
    }
  }

  return QString();
}

} // namespace

IsoExtractor::Result IsoExtractor::extractWithTransforms(const QString &imagePath,
                                                         const QString &destinationDir,
                                                         const std::vector<Transform> &transforms,
                                                         const LogFn &log,
                                                         const QString &prefix)
{
  Result result = extract(imagePath, destinationDir, log, prefix);
  if (!result.ok) {
    return result;
  }

  const QString error = applyTransforms(destinationDir, transforms, log, prefix);
  if (!error.isEmpty()) {
    result.ok = false;
    result.error = error;
    return result;
  }
  return result;
}

} // namespace lufsus
