#include "core/IsoExtractor.h"

#include "core/windows/WindowsImage.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QStringList>
#include <QTemporaryDir>

#if defined(LUFUS_HAVE_LIBARCHIVE)
#include <archive.h>
#include <archive_entry.h>
#endif

namespace lufus {

namespace {
/// Единица вывода libarchive: файл, каталог или симлинк
constexpr qint64 kBlockSize = 64 * 1024;

enum class WaitOutcome {
  Finished,
  TimedOut,
  Cancelled
};

/// Суммарный размер файлов в каталоге (для байтового прогресса: 7z/bsdtar и
/// wimlib не отдают процентов, поэтому опрашиваем, сколько уже записано)
quint64 directoryBytes(const QString &dirPath)
{
  quint64 bytes = 0;
  QDirIterator it(dirPath, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    it.next();
    bytes += quint64(it.fileInfo().size());
  }
  return bytes;
}

/// Ожидание дочернего процесса с опросом отмены и (опционально) прогресса.
///
/// Раньше здесь стоял блокирующий waitForFinished(30–60 мин): отмена молча
/// игнорировалась и распаковка дожидалась до конца. Теперь процесс убивается
/// по флагу отмены в течение ~200 мс.
///
/// progress вызывается не чаще раза в секунду по размеру файлов watchDir
/// (dirs с тысячами файлов на FAT32 — недёшево, поэтому троттлинг).
WaitOutcome waitCancellable(QProcess &process, int timeoutMs,
                            const IsoExtractor::CancelFn &cancelled,
                            const IsoExtractor::ProgressFn &progress = {},
                            const QString &watchDir = QString(),
                            quint64 totalBytes = 0)
{
  QElapsedTimer timer;
  timer.start();
  QElapsedTimer progressTimer;
  progressTimer.start();
  while (!process.waitForFinished(200)) {
    if (cancelled && cancelled()) {
      process.kill();
      process.waitForFinished(2000);
      return WaitOutcome::Cancelled;
    }
    if (timer.elapsed() > timeoutMs) {
      process.kill();
      process.waitForFinished(2000);
      return WaitOutcome::TimedOut;
    }
    if (progress && !watchDir.isEmpty() && progressTimer.elapsed() >= 1000) {
      progressTimer.restart();
      progress(directoryBytes(watchDir), totalBytes);
    }
  }
  return WaitOutcome::Finished;
}

/// Отмена: единый текст для журнала и результата
IsoExtractor::Result cancelledResult(const QString &usedProgram)
{
  IsoExtractor::Result result;
  result.cancelled = true;
  result.usedProgram = usedProgram;
  result.error = QCoreApplication::translate("lufus", "Extraction cancelled");
  return result;
}

IsoExtractor::Result runBsdtar(const QString &imagePath,
                               const QString &destinationDir,
                               const QString &prefix,
                               const QStringList &excludePaths,
                               const IsoExtractor::CancelFn &cancelled,
                               const IsoExtractor::ProgressFn &progress = {})
{
  IsoExtractor::Result result;
  result.usedProgram = QStringLiteral("bsdtar");

  const QString program = QStandardPaths::findExecutable(QStringLiteral("bsdtar"));
  if (program.isEmpty()) {
    result.error = QCoreApplication::translate("lufus", "bsdtar not found: install libarchive-tools");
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

  //--- Исключения нужны при сплите крупного install.wim: FAT32 не примет файл
  //    больше 4 ГиБ, поэтому он распаковывается отдельно во временный каталог.
  //    Шаблон bsdtar сверяется с путём целиком; перебираем регистр написания. ---
  for (const QString &exclude : excludePaths) {
    const QStringList variants{exclude, exclude.toLower(), exclude.toUpper()};
    for (const QString &variant : variants) {
      arguments << QStringLiteral("--exclude") << variant;
    }
  }

  QProcess process;
  process.setWorkingDirectory(destinationDir);
  process.start(program, arguments);

  if (!process.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufus", "Failed to launch bsdtar: %1").arg(process.errorString());
    return result;
  }
  switch (waitCancellable(process, 30 * 60 * 1000, cancelled, progress, destinationDir, 0)) {
  case WaitOutcome::Cancelled:
    return cancelledResult(QStringLiteral("bsdtar"));
  case WaitOutcome::TimedOut:
    result.error = QCoreApplication::translate("lufus", "bsdtar did not finish within 30 minutes");
    return result;
  case WaitOutcome::Finished:
    break;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QCoreApplication::translate("lufus", "bsdtar exited with code %1: %2")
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

/// Распаковка через 7z: основной путь для UDF-образов и последняя попытка
/// после libarchive/bsdtar. 7z читает UDF, который nixpkgs-libarchive не умеет.
IsoExtractor::Result run7z(const QString &imagePath,
                           const QString &destinationDir,
                           const QString &prefix,
                           const IsoExtractor::LogFn &log,
                           const QStringList &excludePaths,
                           const IsoExtractor::CancelFn &cancelled,
                           const IsoExtractor::ProgressFn &progress = {})
{
  IsoExtractor::Result result;
  result.usedProgram = QStringLiteral("7z");

  const QString program = QStandardPaths::findExecutable(QStringLiteral("7z"));
  if (program.isEmpty()) {
    result.error = QCoreApplication::translate("lufus", "7z is not installed");
    return result;
  }

  QProcess process;
  // Не используем setWorkingDirectory — 7z может некорректно работать
  // с точками монтирования как с рабочей директорией.
  QStringList args{QStringLiteral("x"), QStringLiteral("-y"),
                   QStringLiteral("-o") + destinationDir, imagePath};
  if (!prefix.isEmpty()) {
    const QStringList variants{prefix, prefix.toLower(), prefix.toUpper()};
    for (const QString &variant : variants) {
      args << variant << variant + QStringLiteral("/*");
    }
  }

  //--- Исключения нужны при сплите крупного install.wim: FAT32 не примет файл
  //    больше 4 ГиБ, поэтому он распаковывается отдельно во временный каталог.
  //    Синтаксис 7z: -x!<путь> ---
  for (const QString &exclude : excludePaths) {
    args << QStringLiteral("-x!") + exclude;
  }

  process.start(program, args);
  if (!process.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufus", "Failed to launch 7z: %1").arg(process.errorString());
    return result;
  }
  switch (waitCancellable(process, 30 * 60 * 1000, cancelled, progress, destinationDir, 0)) {
  case WaitOutcome::Cancelled:
    return cancelledResult(QStringLiteral("7z"));
  case WaitOutcome::TimedOut:
    result.error = QCoreApplication::translate("lufus", "7z did not finish within 30 minutes");
    return result;
  case WaitOutcome::Finished:
    break;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
    if (result.error.isEmpty()) {
      result.error = process.errorString();
    }
    if (result.error.isEmpty()) {
      result.error = QCoreApplication::translate("lufus", "7z exited with code %1").arg(process.exitCode());
    }
    return result;
  }

  QDirIterator it(destinationDir, QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    it.next();
    result.files += 1;
    result.bytes += it.fileInfo().size();
  }
  result.ok = true;
  if (log) {
    log(QCoreApplication::translate("lufus", "Contents extracted with 7z"));
  }
  return result;
}

#if defined(LUFUS_HAVE_LIBARCHIVE)

IsoExtractor::Result runLibarchive(const QString &imagePath,
                                   const QString &destinationDir,
                                   const IsoExtractor::LogFn &log,
                                   const QString &prefix,
                                   const QStringList &excludePaths,
                                   const IsoExtractor::CancelFn &cancelled,
                                   const IsoExtractor::ProgressFn &progress)
{
  IsoExtractor::Result result;
  result.usedProgram = QStringLiteral("libarchive");

  struct archive *source = archive_read_new();
  if (source == nullptr) {
    result.error = QCoreApplication::translate("lufus", "Failed to create the libarchive object");
    return result;
  }

  archive_read_support_format_iso9660(source);
#if defined(ARCHIVE_FORMAT_UDF)
  archive_read_support_format_udf(source);
#endif
  archive_read_support_filter_none(source);

  if (archive_read_open_filename(source, QFile::encodeName(imagePath).constData(), kBlockSize)
      != ARCHIVE_OK) {
    result.error = QCoreApplication::translate("lufus", "libarchive could not open the image: %1")
                       .arg(QString::fromLocal8Bit(archive_error_string(source)));
    archive_read_free(source);
    return result;
  }

  struct archive *destination = archive_write_disk_new();
  if (destination == nullptr) {
    result.error = QCoreApplication::translate("lufus", "Failed to create the libarchive destination");
    archive_read_free(source);
    return result;
  }
  archive_write_disk_set_options(destination, ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM
                                                  | ARCHIVE_EXTRACT_SECURE_NODOTDOT
                                                  | ARCHIVE_EXTRACT_SECURE_SYMLINKS);

  struct archive_entry *entry = nullptr;
  int status = ARCHIVE_OK;
  int skippedSymlinks = 0;   // симлинки, невоспроизводимые на разделе (vfat и т.п.)
  while ((status = archive_read_next_header(source, &entry)) == ARCHIVE_OK) {
    //--- Отмена проверяется на каждой записи: libarchive работает в нашем
    //    процессе, прервать его можно только выходом из цикла ---
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufus", "Extraction cancelled");
      break;
    }
    const QString name = QString::fromUtf8(archive_entry_pathname_utf8(entry));
    if (!prefix.isEmpty() && !name.startsWith(prefix, Qt::CaseInsensitive)) {
      continue;
    }
    //--- Крупный install.wim исключаем: он распаковывается отдельно, чтобы
    //    не упереться в предел файла FAT32 в 4 ГиБ ---
    bool excluded = false;
    for (const QString &exclude : excludePaths) {
      if (name.compare(exclude, Qt::CaseInsensitive) == 0) {
        excluded = true;
        break;
      }
    }
    if (excluded) {
      continue;
    }

    if (!IsoExtractor::isSafeEntryPath(name)) {
      if (log) {
        log(QCoreApplication::translate("lufus", "Skipped unsafe path in image: %1").arg(name));
      }
      archive_read_data_skip(source);
      continue;
    }

    //--- Жёсткие ссылки внутри образа (Debian Live: live/initrd.img-<ver> →
    //    live/initrd.img) нельзя воссоздать на разделе назначения: FAT32,
    //    exFAT и NTFS не поддерживают link(), а libarchive в таком случае
    //    возвращает ARCHIVE_FAILED и рушит всю распаковку (в итоге образ
    //    распаковывался через 7z, который просто дублирует содержимое).
    //    Поэтому вместо жёсткой ссылки копируем уже извлечённый файл-цель:
    //    данных у такой записи нет, повторно образ не читаем. ---
    const QString hardlinkTarget = QString::fromUtf8(archive_entry_hardlink_utf8(entry));
    if (!hardlinkTarget.isEmpty()) {
      const QString sourceFile = destinationDir + QLatin1Char('/') + hardlinkTarget;
      const QString targetFile = destinationDir + QLatin1Char('/') + name;
      if (!IsoExtractor::isSafeEntryPath(hardlinkTarget) || !QFileInfo::exists(sourceFile)) {
        if (log) {
          log(QCoreApplication::translate("lufus", "Skipped hard link %1 (target %2 is missing)")
                  .arg(name, hardlinkTarget));
        }
        archive_read_data_skip(source);
        continue;
      }
      QFile in(sourceFile);
      QDir().mkpath(QFileInfo(targetFile).absolutePath());
      QFile out(targetFile);
      if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        result.error = QCoreApplication::translate("lufus", "Failed to copy hard link %1").arg(name);
        break;
      }
      bool copyFailed = false;
      quint64 lastReported = result.bytes;
      while (!in.atEnd()) {
        if (cancelled && cancelled()) {
          result.cancelled = true;
          result.error = QCoreApplication::translate("lufus", "Extraction cancelled");
          break;
        }
        const QByteArray chunk = in.read(1024 * 1024);
        if (chunk.isEmpty() || out.write(chunk) != chunk.size()) {
          result.error = QCoreApplication::translate("lufus", "Failed to copy hard link %1").arg(name);
          copyFailed = true;
          break;
        }
        result.bytes += chunk.size();
        if (progress && result.bytes - lastReported >= 1024 * 1024) {
          progress(result.bytes, 0);
          lastReported = result.bytes;
        }
      }
      in.close();
      out.close();
      if (!result.error.isEmpty() || copyFailed) {
        break;
      }
      result.files += 1;
      continue;
    }

    //--- Вехи по числу извлечённых файлов. Ноль не логируем: result.files
    //    растёт только после завершения записи обычного файла, поэтому на
    //    длинном дереве каталогов и симлинков «0 % 512 == 0» спамило бы
    //    строкой «Files extracted: 0» на каждый заголовок ---
    if (log && result.files > 0 && result.files % 512 == 0) {
      log(QCoreApplication::translate("lufus", "Files extracted: %1").arg(result.files));
    }

    if (archive_write_header(destination, entry) != ARCHIVE_OK) {
      //--- Симлинки вида `debian -> .` (Debian Live) отбраковываются
      //    SECURE_SYMLINKS: цель (корень или сама ссылка) — существующий
      //    каталог. Такая ссылка для загрузки не нужна, и падение из-за неё
      //    рушило всю распаковку (libarchive → bsdtar → 7z). Пропускаем
      //    только симлинки; любые другие ошибки остаются фатальными. ---
      if (archive_entry_filetype(entry) == AE_IFLNK) {
        //--- Пишем только первую строку: на Debian Live таких ссылок десятки
        //    (firmware/*.deb), построчный лог засорял бы журнал ---
        if (log && skippedSymlinks == 0) {
          log(QCoreApplication::translate("lufus", "Skipped symbolic link %1: %2")
                  .arg(name, QString::fromLocal8Bit(archive_error_string(destination))));
        }
        skippedSymlinks += 1;
        archive_read_data_skip(source);
        continue;
      }
      result.error = QCoreApplication::translate("lufus", "Failed to create %1: %2")
                         .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
      break;
    }

    const qint64 size = archive_entry_size(entry);
    if (size > 0) {
      const void *block = nullptr;
      size_t length = 0;
      la_int64_t offset = 0;   // смещение блока в файле
      quint64 lastReported = result.bytes;
      while ((status = archive_read_data_block(source, &block, &length, &offset)) == ARCHIVE_OK) {
        if (cancelled && cancelled()) {
          result.cancelled = true;
          result.error = QCoreApplication::translate("lufus", "Extraction cancelled");
          break;
        }
        if (archive_write_data_block(destination, block, length, offset) != ARCHIVE_OK) {
          result.error = QCoreApplication::translate("lufus", "Write error for %1: %2")
                             .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
          break;
        }
        result.bytes += length;
        //--- Прогресс отдаём не чаще, чем раз в 1 МиБ: GUI не захлёбываем ---
        if (progress && result.bytes - lastReported >= 1024 * 1024) {
          progress(result.bytes, 0);
          lastReported = result.bytes;
        }
      }
      if (!result.error.isEmpty()) {
        break;
      }
    }

    status = archive_write_finish_entry(destination);
    if (status != ARCHIVE_OK) {
      result.error = QCoreApplication::translate("lufus", "Failed to finalise write for %1: %2")
                         .arg(name, QString::fromLocal8Bit(archive_error_string(destination)));
      break;
    }
    //--- Считаем только обычные файлы: каталоги, точки и симлинки не считаются ---
    if (archive_entry_filetype(entry) == AE_IFREG) {
      result.files += 1;
    }
  }

  if (result.error.isEmpty() && skippedSymlinks > 0 && log) {
    log(QCoreApplication::translate(
            "lufus", "Skipped %1 symbolic link(s): the destination file system does not support them")
            .arg(skippedSymlinks));
  }

  if (result.error.isEmpty() && status != ARCHIVE_EOF && status != ARCHIVE_OK) {
    result.error = QCoreApplication::translate("lufus", "Reading the image was interrupted: %1")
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
/// Есть ли в образе дескриптор UDF («NSR02»/«NSR03» в VRS после ISO9660).
///
/// nixpkgs-libarchive собран без UDF и видит UDF-образы Windows почти пустыми:
/// в ISO9660-корне остаётся лишь маркер README.TXT (25H2/26H2) либо пусто
/// (24H2). Без этой проверки такой результат принимался бы за честную
/// распаковку, и на носитель попадал бы один README.TXT вместо содержимого.
bool IsoExtractor::imageHasUdf(const QString &imagePath)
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

namespace {
/// Поддерживает ли файловая система файлы больше 4 ГиБ.
///
/// Промежуточный install.wim бывает 6–8 ГиБ, поэтому FAT32/vfat в роли
/// staging-каталога не годится (туда такой файл не записать в принципе).
bool supportsLargeFiles(const QStorageInfo &info)
{
  const QString type = info.fileSystemType().toLower();
  return !(type.contains(QStringLiteral("fat")) || type == QLatin1String("msdos"));
}

/// Выбрать каталог для промежуточной распаковки крупного install.wim.
///
/// QTemporaryDir по умолчанию пишет в QDir::tempPath() (/tmp), а он на многих
/// дистрибутивах — tmpfs размером ~половина RAM: файл на несколько ГиБ туда не
/// влезает (errno=28 ENOSPC). Перебираем каталоги, где реально хватает места:
/// каталог исходного ISO (там уже лежит сам образ), /var/tmp (диск, не tmpfs),
/// штатный temp и домашний каталог. Возвращает первый подходящий либо самый
/// просторный (для информативной ошибки); пустую строку, если кандидатов нет.
QString selectStagingParent(const QString &imagePath, quint64 requiredBytes)
{
  QStringList candidates;
  const QString imageDir = QFileInfo(imagePath).absolutePath();
  if (!imageDir.isEmpty()) {
    candidates << imageDir;
  }
  candidates << QStringLiteral("/var/tmp");
  const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
  if (!tempDir.isEmpty()) {
    candidates << tempDir;
  }
  if (!QDir::homePath().isEmpty()) {
    candidates << QDir::homePath();
  }

  constexpr quint64 kMargin = 512ull * 1024 * 1024;   //- запас на метаданные/фрагментацию
  const quint64 needed = requiredBytes + kMargin;

  QString best;
  quint64 bestFree = 0;
  QStringList seen;
  for (const QString &candidate : candidates) {
    const QString dir = QDir(candidate).absolutePath();
    if (seen.contains(dir)) {
      continue;
    }
    seen << dir;
    if (!QFileInfo(dir).isDir() || !QFileInfo(dir).isWritable()) {
      continue;
    }
    const QStorageInfo info(dir);
    if (!info.isValid() || !supportsLargeFiles(info)) {
      continue;
    }
    const quint64 free = quint64(info.bytesAvailable());
    if (free >= needed) {
      return dir;   //- места достаточно
    }
    if (free > bestFree) {
      bestFree = free;
      best = dir;
    }
  }
  return best;
}
} // namespace

/// Извлечь крупный install.wim|esd из образа во временный каталог и разбить его
/// на .swm-части в sources/ раздела назначения.
///
/// FAT32 не принимает файл больше 4 ГиБ, поэтому 7z при прямой распаковке
/// install.wim на FAT32 падает с E_FAIL. Файл сначала извлекается во временный
/// каталог на обычной ФС (НЕ обязательно /tmp — см. selectStagingParent, /tmp
/// часто tmpfs и не вмещает многогигабайтный образ), там сплитится
/// wimlib-imagex на части по ~3.91 ГиБ, и уже готовые .swm кладутся на носитель.
///
/// `requiredBytes` — ожидаемый размер install.wim/esd (0, если неизвестен).
///
/// Возвращает пустую строку при успехе, иначе текст ошибки.
QString performWimSplit(const QString &imagePath,
                        const QString &memberPath,
                        const QString &destinationDir,
                        quint64 requiredBytes,
                        const IsoExtractor::LogFn &log,
                        const IsoExtractor::CancelFn &cancelled,
                        bool *wasCancelled,
                        const IsoExtractor::ProgressFn &progress = {})
{
  if (wasCancelled != nullptr) {
    *wasCancelled = false;
  }
  const QString sevenZip = QStandardPaths::findExecutable(QStringLiteral("7z"));
  if (sevenZip.isEmpty()) {
    return QCoreApplication::translate("lufus", "7z is not installed");
  }
  const QString wimlib = QStandardPaths::findExecutable(QStringLiteral("wimlib-imagex"));
  if (wimlib.isEmpty()) {
    return QCoreApplication::translate(
        "lufus", "wimlib-imagex not found: install wimlib (required for WIM splitting on FAT32)");
  }

  //--- Промежуточный каталог выбираем по свободному месту: /tmp на многих
  //    системах — tmpfs размером ~половина RAM, и многогигабайтный install.wim
  //    туда не влезает (errno=28 ENOSPC). ---
  const QString stagingParent = selectStagingParent(imagePath, requiredBytes);
  if (stagingParent.isEmpty()) {
    return QCoreApplication::translate(
        "lufus", "Failed to create a temporary directory for WIM splitting");
  }
  if (requiredBytes > 0) {
    const QStorageInfo info(stagingParent);
    constexpr quint64 kMargin = 512ull * 1024 * 1024;
    if (info.isValid() && quint64(info.bytesAvailable()) < requiredBytes + kMargin) {
      return QCoreApplication::translate(
          "lufus",
          "Not enough free space to split %1: about %2 MiB is required, but only "
          "%3 MiB is available in %4")
          .arg(memberPath)
          .arg((requiredBytes + kMargin) / (1024 * 1024))
          .arg(info.bytesAvailable() / (1024 * 1024))
          .arg(stagingParent);
    }
  }
  QTemporaryDir stage(stagingParent + QStringLiteral("/lufus-wim-split-XXXXXX"));
  if (!stage.isValid()) {
    return QCoreApplication::translate(
        "lufus", "Failed to create a temporary directory for WIM splitting");
  }

  //--- 1. Извлекаем только установочный образ во временный каталог ---
  if (log) {
    log(QCoreApplication::translate("lufus", "Extracting %1 for splitting...").arg(memberPath));
  }
  {
    QProcess extract;
    extract.start(sevenZip, {QStringLiteral("x"), QStringLiteral("-y"),
                             QStringLiteral("-o") + stage.path(), imagePath, memberPath});
    if (!extract.waitForStarted(10000)) {
      return QCoreApplication::translate("lufus", "Failed to launch 7z: %1").arg(extract.errorString());
    }
    //--- Байтовый прогресс: опрашиваем staging — там растёт install.wim.
    //    total = ожидаемый размер файла (requiredBytes), иначе 0. ---
    const WaitOutcome outcome = waitCancellable(extract, 30 * 60 * 1000, cancelled,
                                                progress, stage.path(), requiredBytes);
    if (outcome == WaitOutcome::Cancelled) {
      if (wasCancelled != nullptr) {
        *wasCancelled = true;
      }
      return QCoreApplication::translate("lufus", "Extraction cancelled");
    }
    if (outcome == WaitOutcome::TimedOut) {
      return QCoreApplication::translate("lufus", "7z did not finish within 30 minutes");
    }
    if (extract.exitStatus() != QProcess::NormalExit || extract.exitCode() != 0) {
      const QString err = QString::fromLocal8Bit(extract.readAllStandardError()).trimmed();
      return QCoreApplication::translate("lufus", "Failed to extract %1: %2")
          .arg(memberPath, err.isEmpty() ? extract.errorString() : err);
    }
  }

  const QString staged = stage.path() + QLatin1Char('/') + memberPath;
  if (!QFileInfo::exists(staged)) {
    return QCoreApplication::translate("lufus", "The extracted %1 was not found").arg(memberPath);
  }

  //--- 2. Сплит на части по 4000 МБ ≈ 3.91 ГиБ (безопасно под предел FAT32) ---
  if (log) {
    const qint64 sz = QFileInfo(staged).size();
    log(QCoreApplication::translate("lufus", "Splitting %1 (%2 MiB) into parts...")
            .arg(memberPath)
            .arg(sz / (1024 * 1024)));
  }
  if (!QDir().mkpath(destinationDir + QStringLiteral("/sources"))) {
    return QCoreApplication::translate("lufus", "Failed to create the sources directory on the device");
  }
  const QString outputBase = destinationDir + QStringLiteral("/sources/install.swm");

  //--- Возможные остатки от прошлой попытки (частичный сплит) ---
  {
    const QDir out(destinationDir + QStringLiteral("/sources"));
    const QStringList oldParts =
        out.entryList(QStringList() << QStringLiteral("install*.swm"), QDir::Files);
    for (const QString &f : oldParts) {
      QFile::remove(out.absoluteFilePath(f));
    }
  }

  {
    QProcess split;
    split.start(wimlib, {QStringLiteral("split"), staged, outputBase, QStringLiteral("4000")});
    if (!split.waitForStarted(10000)) {
      return QCoreApplication::translate("lufus", "Failed to launch wimlib-imagex: %1").arg(split.errorString());
    }
    //--- Байтовый прогресс сплита: опрашиваем sources/ — там растут install*.swm.
    //    total = размер исходного wim, сумма частей примерно равна ему. ---
    const quint64 stagedBytes = quint64(QFileInfo(staged).size());
    const WaitOutcome outcome = waitCancellable(split, 60 * 60 * 1000, cancelled,
                                                progress, destinationDir + QStringLiteral("/sources"),
                                                stagedBytes);
    if (outcome == WaitOutcome::Cancelled) {
      if (wasCancelled != nullptr) {
        *wasCancelled = true;
      }
      return QCoreApplication::translate("lufus", "WIM splitting cancelled");
    }
    if (outcome == WaitOutcome::TimedOut) {
      return QCoreApplication::translate("lufus", "wimlib-imagex split did not finish within 60 minutes");
    }
    if (split.exitStatus() != QProcess::NormalExit || split.exitCode() != 0) {
      const QString err = QString::fromLocal8Bit(split.readAllStandardError()).trimmed();
      return QCoreApplication::translate("lufus", "wimlib-imagex split failed: %1")
          .arg(err.isEmpty() ? split.errorString() : err);
    }
  }

  if (log) {
    const QDir out(destinationDir + QStringLiteral("/sources"));
    const QStringList parts = out.entryList(QStringList() << QStringLiteral("install*.swm"), QDir::Files);
    for (const QString &p : parts) {
      const qint64 sz = QFileInfo(out.absoluteFilePath(p)).size();
      log(QCoreApplication::translate("lufus", "  %1 (%2 MiB)").arg(p).arg(sz / (1024 * 1024)));
    }
  }
  return QString();
}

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
                                           const QString &prefix,
                                           FileSystemKind fileSystem,
                                           const CancelFn &cancelled,
                                           const ProgressFn &progress)
{
  Result result;

  const QFileInfo imageInfo(imagePath);
  if (!imageInfo.exists() || !imageInfo.isFile()) {
    result.error = QCoreApplication::translate("lufus::IsoExtractor", "Image not found: %1").arg(imagePath);
    return result;
  }

  QDir destination(destinationDir);
  if (!destination.exists() && !QDir().mkpath(destinationDir)) {
    result.error = QCoreApplication::translate("lufus", "Failed to create destination directory: %1").arg(destinationDir);
    return result;
  }

  //--- FAT32 не принимает файл больше 4 ГиБ. Если у Windows-образа
  //    install.wim|esd крупнее, распаковать его на носитель напрямую нельзя
  //    (7z падает с E_FAIL). Такой файл исключаем из основной распаковки,
  //    отдельно извлекаем во временный каталог, сплитим на .swm и кладём
  //    части в sources/ носителя — как Rufus в режиме разбиения WIM. ---
  QString installMember;
  quint64 installMemberBytes = 0;
  if (fileSystem == FileSystemKind::Fat32 && prefix.isEmpty()) {
    QString winError;
    const WindowsImageInfo winInfo = WindowsImage::inspectIso(imagePath, &winError);
    if (winInfo.installImageExceeds4GiB && !winInfo.installImagePath.isEmpty()) {
      installMember = winInfo.installImagePath;
      installMemberBytes = winInfo.installImageSize;
    }
  }
  const QStringList excludePaths =
      installMember.isEmpty() ? QStringList{} : QStringList{installMember};
  if (!installMember.isEmpty() && log) {
    log(QCoreApplication::translate(
            "lufus", "%1 is larger than 4 GiB; it will be split into .swm parts for FAT32")
            .arg(installMember));
  }

  //--- Смена каталога: libarchive пишет относительно текущего каталога ---
  const QString oldCwd = QDir::currentPath();
  if (!QDir::setCurrent(destinationDir)) {
    result.error = QCoreApplication::translate("lufus", "Failed to change directory to %1").arg(destinationDir);
    return result;
  }

  //--- Финализация распаковки: разбиение крупного установочного образа.
  //    Части .swm не попадают в прежний подсчёт файлов, поэтому пересчитываем. ---
  const auto finish = [&](Result &res) -> Result & {
    if (!res.ok || installMember.isEmpty()) {
      return res;
    }
    bool splitCancelled = false;
    const QString splitError =
        performWimSplit(imagePath, installMember, destinationDir, installMemberBytes, log,
                        cancelled, &splitCancelled, progress);
    if (!splitError.isEmpty()) {
      res.ok = false;
      res.error = splitError;
      res.cancelled = splitCancelled;
      if (log) {
        log(res.error);
      }
      return res;
    }
    QDirIterator it(destinationDir, QDir::Files, QDirIterator::Subdirectories);
    res.files = 0;
    res.bytes = 0;
    while (it.hasNext()) {
      it.next();
      res.files += 1;
      res.bytes += it.fileInfo().size();
    }
    return res;
  };

  //--- UDF-образы Windows (24H2/25H2/26H2 и подобные): реальное содержимое
  //    лежит в UDF, а ISO9660-часть либо пуста (24H2), либо содержит только
  //    маркер README.TXT (25H2/26H2). nixpkgs-libarchive UDF не читает, поэтому
  //    для UDF идём только в 7z. Откат на libarchive/bsdtar запрещён: они
  //    «успешно» распакуют пустой ISO9660-корень (135 байт маркера), и запись
  //    будет отчитаться как выполненная, хотя содержимого на носителе нет. ---
  if (IsoExtractor::imageHasUdf(imagePath)) {
    Result udf = run7z(imagePath, destinationDir, prefix, log, excludePaths, cancelled, progress);
    QDir::setCurrent(oldCwd);
    if (udf.cancelled) {
      return udf;
    }
    if (!udf.ok) {
      result.ok = false;
      result.error = QCoreApplication::translate("lufus",
          "Cannot extract the UDF image (7z failed): %1").arg(udf.error);
      if (log) {
        log(result.error);
      }
      return result;
    }
    return finish(udf);
  }

#if defined(LUFUS_HAVE_LIBARCHIVE)
  result = runLibarchive(imagePath, destinationDir, log, prefix, excludePaths, cancelled, progress);

  //--- Отмена не уходит в fallback: после kill(bsdtar/7z) распаковка была бы
  //    повторным запуском работы, которую пользователь уже остановил ---
  if (result.cancelled) {
    QDir::setCurrent(oldCwd);
    return result;
  }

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
      log(QCoreApplication::translate("lufus",
                                       "libarchive extracted 0 files (prefix %1), trying bsdtar")
              .arg(prefix.isEmpty() ? QStringLiteral("-") : prefix));
    }
    result.ok = false;
  }

  //--- Восстановление каталога ---
  QDir::setCurrent(oldCwd);
  if (result.ok) {
    return finish(result);
  }
  if (log) {
    log(QCoreApplication::translate("lufus", "libarchive failed (%1), trying bsdtar").arg(result.error));
  }
#endif

  //--- Восстановление каталога перед fallback ---
  QDir::setCurrent(oldCwd);

  Result fallback = runBsdtar(imagePath, destinationDir, prefix, excludePaths, cancelled, progress);
  if (fallback.cancelled) {
    return fallback;
  }
  if (!fallback.ok || fallback.files == 0) {
    if (fallback.ok) {
      if (log) {
        log(QCoreApplication::translate("lufus", "bsdtar extracted 0 files for prefix %1, trying p7zip").arg(prefix));
      }
      fallback.ok = false;
    }
    // попробуем 7z
    Result r7 = run7z(imagePath, destinationDir, prefix, log, excludePaths, cancelled, progress);
    if (r7.cancelled) {
      return r7;
    }
    if (r7.ok) {
      return finish(r7);
    }
    if (result.error.isEmpty()) {
      fallback.error = QCoreApplication::translate("lufus", "Extraction failed: %1").arg(r7.error);
    } else {
      fallback.error = QCoreApplication::translate("lufus", "Extraction failed. libarchive: %1. bsdtar: %2. 7z: %3").arg(result.error, fallback.error, r7.error);
    }
    return fallback;
  }

  if (log) {
    if (prefix.isEmpty()) {
      log(QCoreApplication::translate("lufus", "Contents extracted with bsdtar"));
    } else {
      log(QCoreApplication::translate("lufus", "Contents extracted with bsdtar (prefix %1)").arg(prefix));
    }
  }
  return finish(fallback);
}

QString IsoExtractor::describe(const Result &result)
{
  if (!result.ok) {
    return result.error;
  }
  return QCoreApplication::translate("lufus", "Files extracted: %1, size: %2 bytes, method: %3")
      .arg(result.files)
      .arg(result.bytes)
      .arg(result.usedProgram);
}

IsoExtractor::Result IsoExtractor::extractSingleFile(const QString &imagePath,
                                                     const QString &memberPath,
                                                     const QString &destinationDir,
                                                     const LogFn &log,
                                                     const CancelFn &cancelled,
                                                     const ProgressFn &progress)
{
  Result result;

  const QFileInfo imageInfo(imagePath);
  if (!imageInfo.exists() || !imageInfo.isFile()) {
    result.error = QCoreApplication::translate("lufus", "Image not found: %1").arg(imagePath);
    return result;
  }

  //--- Путь внутри образа: прямые слэши, без ведущего «/». «..» и абсолютные
  //    пути отсекаем: файл пишется на диск, а не только читается ---
  QString member = memberPath;
  member.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (member.startsWith(QLatin1Char('/'))) {
    member.remove(0, 1);
  }
  if (!isSafeEntryPath(member)) {
    result.error = QCoreApplication::translate("lufus", "Invalid path inside the image: %1")
                       .arg(memberPath);
    return result;
  }

  if (!QDir().mkpath(destinationDir)) {
    result.error = QCoreApplication::translate("lufus", "Failed to create destination directory: %1")
                       .arg(destinationDir);
    return result;
  }

  const QString targetPath = destinationDir + QLatin1Char('/') + member;
  const bool udf = imageHasUdf(imagePath);

#if defined(LUFUS_HAVE_LIBARCHIVE)
  //--- UDF Windows-образы nixpkgs-libarchive не читает: сразу 7z ---
  if (!udf) {
    struct archive *source = archive_read_new();
    if (source != nullptr) {
      archive_read_support_format_iso9660(source);
#if defined(ARCHIVE_FORMAT_UDF)
      archive_read_support_format_udf(source);
#endif
      archive_read_support_filter_none(source);

      bool opened =
          archive_read_open_filename(source, QFile::encodeName(imagePath).constData(), kBlockSize)
          == ARCHIVE_OK;
      if (opened) {
        struct archive_entry *entry = nullptr;
        bool found = false;
        while (archive_read_next_header(source, &entry) == ARCHIVE_OK) {
          if (cancelled && cancelled()) {
            result = cancelledResult(QStringLiteral("libarchive"));
            break;
          }
          QString name = QString::fromUtf8(archive_entry_pathname_utf8(entry));
          name.replace(QLatin1Char('\\'), QLatin1Char('/'));
          while (name.startsWith(QLatin1Char('/'))) {
            name.remove(0, 1);
          }
          if (name.compare(member, Qt::CaseInsensitive) != 0) {
            archive_read_data_skip(source);
            continue;
          }
          //--- Каталог с тем же именем — не файл: идём дальше ---
          if (archive_entry_filetype(entry) == AE_IFDIR) {
            archive_read_data_skip(source);
            continue;
          }

          found = true;
          QDir().mkpath(QFileInfo(targetPath).absolutePath());
          QFile::remove(targetPath);
          QFile output(targetPath);
          if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            result.error = QCoreApplication::translate("lufus", "Failed to create %1")
                               .arg(targetPath);
            break;
          }

          const la_int64_t declaredSize = archive_entry_size(entry);
          const quint64 totalBytes = declaredSize > 0 ? quint64(declaredSize) : 0;
          QByteArray buffer(1024 * 1024, '\0');
          bool writeFailed = false;
          for (;;) {
            if (cancelled && cancelled()) {
              result.cancelled = true;
              result.error = QCoreApplication::translate("lufus", "Extraction cancelled");
              break;
            }
            const la_ssize_t got = archive_read_data(source, buffer.data(), size_t(buffer.size()));
            if (got == 0) {
              break;
            }
            if (got < 0) {
              result.error = QCoreApplication::translate("lufus", "libarchive: %1")
                                 .arg(QString::fromLocal8Bit(archive_error_string(source)));
              writeFailed = true;
              break;
            }
            if (output.write(buffer.constData(), got) != got) {
              result.error = QCoreApplication::translate("lufus", "Failed to write %1")
                                 .arg(targetPath);
              writeFailed = true;
              break;
            }
            result.bytes += quint64(got);
            if (progress) {
              progress(result.bytes, totalBytes);
            }
          }
          output.close();
          if (result.cancelled || writeFailed) {
            QFile::remove(targetPath);
            break;
          }
          if (progress) {
            progress(totalBytes > 0 ? totalBytes : result.bytes,
                     totalBytes > 0 ? totalBytes : result.bytes);
          }
          result.ok = true;
          result.files = 1;
          result.usedProgram = QStringLiteral("libarchive");
          break;
        }

        archive_read_free(source);
        if (result.cancelled) {
          QFile::remove(targetPath);
          return result;
        }
        if (result.ok) {
          return result;
        }
        if (!found && result.error.isEmpty()) {
          if (log) {
            log(QCoreApplication::translate("lufus", "libarchive did not find %1, trying 7z")
                    .arg(member));
          }
        } else if (!result.error.isEmpty() && log) {
          log(QCoreApplication::translate("lufus", "libarchive failed (%1), trying 7z")
                  .arg(result.error));
        }
      } else {
        if (log) {
          log(QCoreApplication::translate("lufus", "libarchive could not open the image, trying 7z"));
        }
        archive_read_free(source);
      }
    }
  }
#endif

  //--- Запасной путь (и единственный для UDF): 7z извлекает файл во временный
  //    каталог, затем файл переименовывается на каноническое место. Временный
  //    каталог создаём внутри destinationDir — переименование остаётся в
  //    пределах одной ФС ---
  const QString sevenZip = QStandardPaths::findExecutable(QStringLiteral("7z"));
  if (sevenZip.isEmpty()) {
    const QString missing = QCoreApplication::translate("lufus", "7z is not installed");
    result.error = result.error.isEmpty() ? missing
                                          : result.error + QStringLiteral("; ") + missing;
    return result;
  }

  QTemporaryDir stage(destinationDir + QStringLiteral("/.lufus-single-XXXXXX"));
  if (!stage.isValid()) {
    result.error = QCoreApplication::translate("lufus",
                                               "Failed to create a temporary directory for %1")
                       .arg(member);
    return result;
  }

  QProcess extract;
  extract.start(sevenZip, {QStringLiteral("x"), QStringLiteral("-y"),
                           QStringLiteral("-o") + stage.path(), imagePath, member});
  if (!extract.waitForStarted(10000)) {
    result.error = QCoreApplication::translate("lufus", "Failed to launch 7z: %1")
                       .arg(extract.errorString());
    return result;
  }
  switch (waitCancellable(extract, 30 * 60 * 1000, cancelled, progress, stage.path(), 0)) {
  case WaitOutcome::Cancelled:
    return cancelledResult(QStringLiteral("7z"));
  case WaitOutcome::TimedOut:
    result.error = QCoreApplication::translate("lufus", "7z did not finish within 30 minutes");
    return result;
  case WaitOutcome::Finished:
    break;
  }
  if (extract.exitStatus() != QProcess::NormalExit || extract.exitCode() != 0) {
    const QString reason = QString::fromLocal8Bit(extract.readAllStandardError()).trimmed();
    result.error = QCoreApplication::translate("lufus", "Failed to extract %1: %2")
                       .arg(member, reason.isEmpty() ? extract.errorString() : reason);
    return result;
  }

  QString stagedFile;
  QDirIterator it(stage.path(), QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    it.next();
    stagedFile = it.filePath();
    break;
  }
  if (stagedFile.isEmpty()) {
    result.error = QCoreApplication::translate("lufus", "7z did not extract %1").arg(member);
    return result;
  }

  QDir().mkpath(QFileInfo(targetPath).absolutePath());
  QFile::remove(targetPath);
  if (!QFile::rename(stagedFile, targetPath)) {
    if (!QFile::copy(stagedFile, targetPath)) {
      result.error = QCoreApplication::translate("lufus", "Failed to move %1 to %2")
                         .arg(stagedFile, targetPath);
      return result;
    }
    QFile::remove(stagedFile);
  }

  result.ok = true;
  result.files = 1;
  result.bytes = quint64(QFileInfo(targetPath).size());
  result.usedProgram = QStringLiteral("7z");
  if (log) {
    log(QCoreApplication::translate("lufus", "Extracted %1 (%2 bytes) with 7z")
            .arg(member)
            .arg(result.bytes));
  }
  return result;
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
    *error = QCoreApplication::translate("lufus::IsoExtractor",
                    "Failed to create directory %1").arg(dir.absolutePath());
    return false;
  }

  QByteArray data = transform.content;
  if (data.isEmpty() && !transform.sourcePath.isEmpty()) {
    QFile source(transform.sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
      *error = QCoreApplication::translate("lufus::IsoExtractor",
                      "Failed to read %1: %2").arg(transform.sourcePath, source.errorString());
      return false;
    }
    data = source.readAll();
  }

  QFile file(fullPath);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    *error = QCoreApplication::translate("lufus::IsoExtractor",
                    "Failed to write %1: %2").arg(fullPath, file.errorString());
    return false;
  }
  if (!data.isEmpty() && file.write(data) != data.size()) {
    *error = QCoreApplication::translate("lufus::IsoExtractor",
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
      return QCoreApplication::translate("lufus::IsoExtractor",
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
          log(QCoreApplication::translate("lufus::IsoExtractor",
                   "Kept existing file, injection skipped: %1").arg(target));
        }
        continue;
      }
      break;

    case IsoExtractor::TransformType::Delete:
      if (!existing.exists()) {
        if (log) {
          log(QCoreApplication::translate("lufus::IsoExtractor",
                   "Nothing to delete: %1").arg(target));
        }
        continue;
      }
      if (!QFile::remove(fullPath)) {
        return QCoreApplication::translate("lufus::IsoExtractor",
                       "Failed to delete %1").arg(target);
      }
      if (log) {
        log(QCoreApplication::translate("lufus::IsoExtractor", "Deleted %1").arg(target));
      }
      continue;

    case IsoExtractor::TransformType::Rename: {
      if (newPath.isEmpty() || !IsoExtractor::isSafeEntryPath(newPath)) {
        return QCoreApplication::translate("lufus::IsoExtractor",
                       "Unsafe rename target: %1").arg(transform.newPath);
      }
      if (!existing.exists()) {
        if (log) {
          log(QCoreApplication::translate("lufus::IsoExtractor",
                   "Nothing to rename: %1").arg(target));
        }
        continue;
      }
      const QString renamed = join(newPath);
      const QDir dir = QFileInfo(renamed).dir();
      if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
        return QCoreApplication::translate("lufus::IsoExtractor",
                       "Failed to create directory %1").arg(dir.absolutePath());
      }
      if (!QFile::rename(fullPath, renamed)) {
        return QCoreApplication::translate("lufus::IsoExtractor",
                       "Failed to rename %1 to %2").arg(target, newPath);
      }
      if (log) {
        log(QCoreApplication::translate("lufus::IsoExtractor", "Renamed %1 to %2").arg(target, newPath));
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
      log(QCoreApplication::translate("lufus::IsoExtractor",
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
                                                          const QString &prefix,
                                                          FileSystemKind fileSystem,
                                                          const CancelFn &cancelled,
                                                          const ProgressFn &progress)
{
  //--- Разбиение крупного install.wim для FAT32 выполняет сам extract():
  //    файл нельзя распаковать на носитель напрямую (предел 4 ГиБ). ---
  Result result = extract(imagePath, destinationDir, log, prefix, fileSystem, cancelled, progress);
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

} // namespace lufus
