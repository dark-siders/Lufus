#include "core/windows/WimTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QXmlStreamReader>

namespace lufsus {

namespace {

constexpr const char *kExecutable = "wimlib-imagex";

/// Пауза между проверками отмены и таймаута
constexpr int kPollIntervalMs = 200;

/// Таймауты: правка многогигабайтного install.wim идёт минутами
constexpr int kStartTimeoutMs = 10000;
constexpr int kListTimeoutMs = 120000;
constexpr int kExtractTimeoutMs = 1800000;
constexpr int kUpdateTimeoutMs = 3600000;

/// Результат запуска внешней утилиты
struct RunResult
{
  bool ok = false;
  bool cancelled = false;
  int exitCode = -1;
  QByteArray stdOut;
  QByteArray stdErr;
  QString error;
};

/// Запуск утилиты со списком аргументов и без shell.
/// stdin передаётся как data (может быть пустым) — update читает команды оттуда.
RunResult run(const QStringList &arguments, const QByteArray &stdInData, int timeoutMs,
              const WimTool::CancelFn &isCancelled)
{
  RunResult result;

  const QString resolved = QStandardPaths::findExecutable(QString::fromLatin1(kExecutable));
  if (resolved.isEmpty()) {
    result.error = WimTool::missingReason();
    return result;
  }

  QProcess process;
  process.setProgram(resolved);
  process.setArguments(arguments);
  process.start(QIODevice::ReadWrite);

  if (!process.waitForStarted(kStartTimeoutMs)) {
    result.error = QCoreApplication::translate("lufsus::WimTool", "Failed to launch %1: %2")
                       .arg(QString::fromLatin1(kExecutable), process.errorString());
    return result;
  }

  if (!stdInData.isEmpty()) {
    process.write(stdInData);
  }
  process.closeWriteChannel();

  //--- Ждём порциями: так работают и отмена, и таймаут ---
  int remaining = timeoutMs;
  while (!process.waitForFinished(kPollIntervalMs)) {
    if (isCancelled && isCancelled()) {
      process.kill();
      process.waitForFinished(2000);
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufsus::WimTool", "Cancelled");
      return result;
    }
    remaining -= kPollIntervalMs;
    if (remaining <= 0) {
      process.kill();
      process.waitForFinished(2000);
      result.error = QCoreApplication::translate("lufsus::WimTool", "%1 did not finish in time")
                         .arg(QString::fromLatin1(kExecutable));
      return result;
    }
  }

  //--- Отмену проверяем и после завершения: короткая операция на маленьком WIM
  //    укладывается в первую же паузу, и молча проигнорировать уже запрошенную
  //    отмену нельзя ---
  if (isCancelled && isCancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufsus::WimTool", "Cancelled");
    return result;
  }

  result.stdOut = process.readAllStandardOutput();
  result.stdErr = process.readAllStandardError();
  result.exitCode = process.exitCode();

  if (process.exitStatus() != QProcess::NormalExit) {
    result.error = QCoreApplication::translate("lufsus::WimTool", "%1 crashed")
                       .arg(QString::fromLatin1(kExecutable));
    return result;
  }
  if (result.exitCode != 0) {
    //--- wimlib пишет причину в stderr, но строка может быть многострочной ---
    QString reason = QString::fromLocal8Bit(result.stdErr).trimmed();
    if (reason.isEmpty()) {
      reason = QString::fromLocal8Bit(result.stdOut).trimmed();
    }
    result.error = QCoreApplication::translate("lufsus::WimTool", "%1: %2")
                       .arg(QString::fromLatin1(kExecutable), reason);
    return result;
  }

  result.ok = true;
  return result;
}

/// Последняя непустая строка вывода — там wimlib пишет ошибку,
/// если она не попала в stderr
QString fallbackReason(const RunResult &result)
{
  const QString stderrText = QString::fromLocal8Bit(result.stdErr).trimmed();
  if (!stderrText.isEmpty()) {
    return stderrText;
  }
  const QStringList lines =
      QString::fromLocal8Bit(result.stdOut).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  return lines.isEmpty() ? QString() : lines.last().trimmed();
}

bool assign(QString *error, const QString &message)
{
  if (error != nullptr) {
    *error = message;
  }
  return false;
}

void setError(QString *error, const QString &message)
{
  if (error != nullptr) {
    *error = message;
  }
}

}  // namespace

bool WimTool::isAvailable()
{
  return !executablePath().isEmpty();
}

QString WimTool::executablePath()
{
  return QStandardPaths::findExecutable(QString::fromLatin1(kExecutable));
}

QString WimTool::missingReason()
{
  return QCoreApplication::translate(
      "lufsus::WimTool",
      "wimlib-imagex not found: Windows modifications are unavailable");
}

QList<WimImageInfo> WimTool::parseImageList(const QByteArray &xml, QString *error)
{
  QList<WimImageInfo> images;

  QXmlStreamReader reader(xml);
  bool sawWim = false;

  while (!reader.atEnd()) {
    reader.readNext();
    if (!reader.isStartElement()) {
      continue;
    }
    const QString name = reader.name().toString();
    if (name == QLatin1String("WIM")) {
      sawWim = true;
      continue;
    }
    if (name != QLatin1String("IMAGE")) {
      continue;
    }

    WimImageInfo info;
    const QXmlStreamAttributes attributes = reader.attributes();
    if (attributes.hasAttribute(QStringLiteral("INDEX"))) {
      info.index = attributes.value(QStringLiteral("INDEX")).toInt();
    }

    while (reader.readNextStartElement()) {
      const QString field = reader.name().toString();
      if (field == QLatin1String("NAME")) {
        info.name = reader.readElementText();
      } else if (field == QLatin1String("DESCRIPTION")) {
        info.description = reader.readElementText();
      } else if (field == QLatin1String("DISPLAYNAME")) {
        info.displayName = reader.readElementText();
      } else if (field == QLatin1String("DISPLAYDESCRIPTION")) {
        info.displayDescription = reader.readElementText();
      } else if (field == QLatin1String("DIRCOUNT")) {
        info.dirCount = reader.readElementText().toULongLong();
      } else if (field == QLatin1String("FILECOUNT")) {
        info.fileCount = reader.readElementText().toULongLong();
      } else if (field == QLatin1String("TOTALBYTES")) {
        info.totalBytes = reader.readElementText().toULongLong();
      } else if (field == QLatin1String("FLAGS")) {
        info.boot = reader.readElementText().trimmed().contains(QLatin1String("BOOT"));
      } else if (field == QLatin1String("WINDOWS")) {
        //--- Номер сборки лежит глубже: WINDOWS/VERSION/BUILD ---
        while (reader.readNextStartElement()) {
          if (reader.name() != QLatin1String("VERSION")) {
            reader.skipCurrentElement();
            continue;
          }
          while (reader.readNextStartElement()) {
            if (reader.name() == QLatin1String("BUILD")) {
              info.build = reader.readElementText().toInt();
            } else {
              reader.skipCurrentElement();
            }
          }
          break;
        }
      } else {
        reader.skipCurrentElement();
      }
    }

    if (info.index > 0) {
      images.append(info);
    }
  }

  if (reader.hasError()) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Malformed WIM description: %1")
                      .arg(reader.errorString()));
    return {};
  }
  if (!sawWim) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Not a WIM description"));
    return {};
  }
  if (images.isEmpty()) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "The WIM contains no images"));
    return {};
  }

  setError(error, QString());
  return images;
}

bool WimTool::parseBootIndex(const QByteArray &headerText, int *index, QString *error)
{
  //--- Поле печатается и как `Boot Index   = 2` (--header), и как
  //    `Boot Index: 2` (обычный info) — парсим оба формата по одной регулярке ---
  static const QRegularExpression pattern(
      QStringLiteral("^\\s*Boot Index\\s*[=:]\\s*(\\d+)"), QRegularExpression::MultilineOption);
  const QRegularExpressionMatch match = pattern.match(QString::fromLatin1(headerText));
  if (!match.hasMatch()) {
    if (index != nullptr) {
      *index = 0;
    }
    return assign(error, QCoreApplication::translate("lufsus::WimTool",
                       "Boot Index field not found in the WIM header"));
  }
  if (index != nullptr) {
    *index = match.captured(1).toInt();
  }
  setError(error, QString());
  return true;
}

QList<WimImageInfo> WimTool::listImages(const QString &wimPath, QString *error)
{
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return {};
  }

  //--- info и dir отдают на stdout чистый вывод: прогресс пишется в stderr ---
  const RunResult result = run(QStringList{QStringLiteral("info"), wimPath, QStringLiteral("--xml")},
                               QByteArray(), kListTimeoutMs, {});
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return {};
  }

  QList<WimImageInfo> images = parseImageList(result.stdOut, error);
  if (images.isEmpty() && error != nullptr && error->isEmpty()) {
    *error = QCoreApplication::translate("lufsus::WimTool", "Failed to read the WIM description");
  }
  return images;
}

int WimTool::bootIndex(const QString &wimPath, QString *error)
{
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return -1;
  }

  //--- Boot Index живёт только в заголовке WIM — в XML-описании его нет,
  //    поэтому отдельный лёгкий запрос info --header вместо info --xml ---
  const RunResult result = run(QStringList{QStringLiteral("info"), wimPath, QStringLiteral("--header")},
                               QByteArray(), kListTimeoutMs, {});
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return -1;
  }

  int index = 0;
  if (!parseBootIndex(result.stdOut, &index, error)) {
    return -1;
  }
  return index;
}

QStringList WimTool::listFiles(const QString &wimPath, int image, QString *error)
{
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return {};
  }

  const RunResult result = run(QStringList{QStringLiteral("dir"), wimPath, QString::number(image)},
                               QByteArray(), kListTimeoutMs, {});
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return {};
  }

  QStringList files;
  const QStringList lines =
      QString::fromLocal8Bit(result.stdOut).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    //--- Корень образа в списке файлов не нужен ---
    if (line.isEmpty() || line == QLatin1String("/")) {
      continue;
    }
    files.append(line);
  }

  setError(error, QString());
  return files;
}

QString WimTool::normalizePath(const QString &pathInWim)
{
  QString result = pathInWim;
  result.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (result.contains(QLatin1String("//"))) {
    result.replace(QLatin1String("//"), QLatin1String("/"));
  }
  while (result.startsWith(QLatin1String("./"))) {
    result.remove(0, 2);
  }
  if (!result.startsWith(QLatin1Char('/'))) {
    result.prepend(QLatin1Char('/'));
  }
  return result;
}

bool WimTool::isSafeWimPath(const QString &pathInWim, QString *error)
{
  if (pathInWim.isEmpty()) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Empty path inside the image"));
    return false;
  }

  for (const QChar symbol : pathInWim) {
    //--- Перевод строки внутри пути сломает построчный формат командного файла ---
    if (symbol == QLatin1Char('\n') || symbol == QLatin1Char('\r') ||
        symbol.category() == QChar::Other_Control) {
      assign(error, QCoreApplication::translate("lufsus::WimTool", "Invalid character in a path: %1")
                        .arg(pathInWim));
      return false;
    }
  }

  const QString normalized = normalizePath(pathInWim);
  const QStringList segments = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  if (segments.isEmpty()) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Invalid path inside the image: %1")
                      .arg(pathInWim));
    return false;
  }
  for (const QString &segment : segments) {
    if (segment == QLatin1String("..")) {
      assign(error, QCoreApplication::translate("lufsus::WimTool",
                                                "Path leaves the image directory: %1")
                        .arg(pathInWim));
      return false;
    }
  }

  setError(error, QString());
  return true;
}

bool WimTool::extractPath(const QString &wimPath, int image, const QString &pathInWim,
                          const QString &destDir, QString *error)
{
  if (!isSafeWimPath(pathInWim, error)) {
    return false;
  }
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return false;
  }
  if (!QDir().mkpath(destDir)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Failed to create directory: %1")
                      .arg(destDir));
    return false;
  }

  //--- --preserve-dir-structure обязателен: без него wimlib кладёт извлечённый
  //    файл прямо в destDir, теряя путь внутри образа ---
  const RunResult result = run(QStringList{QStringLiteral("extract"), wimPath, QString::number(image),
                                normalizePath(pathInWim), QStringLiteral("--no-globs"),
                                QStringLiteral("--preserve-dir-structure"),
                                QStringLiteral("--dest-dir=%1").arg(destDir)},
                               QByteArray(), kExtractTimeoutMs, {});
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return false;
  }

  setError(error, QString());
  return true;
}

bool WimTool::extractAll(const QString &wimPath, int image, const QString &destDir,
                         const CancelFn &isCancelled, QString *error)
{
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return false;
  }
  if (!QDir().mkpath(destDir)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "Failed to create directory: %1")
                      .arg(destDir));
    return false;
  }

  const RunResult result = run(QStringList{QStringLiteral("extract"), wimPath, QString::number(image),
                                QStringLiteral("--dest-dir=%1").arg(destDir)},
                               QByteArray(), kExtractTimeoutMs, isCancelled);
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return false;
  }

  setError(error, QString());
  return true;
}

bool WimTool::buildCommandFile(const QList<WimUpdate> &updates, QString *text, QString *error)
{
  QStringList lines;

  for (const WimUpdate &update : updates) {
    if (!isSafeWimPath(update.pathInWim, error)) {
      return false;
    }
    if (update.kind == WimUpdate::Kind::Delete) {
      lines.append(QStringLiteral("delete \"%1\"").arg(normalizePath(update.pathInWim)));
      continue;
    }
    if (update.sourcePath.isEmpty()) {
      assign(error, QCoreApplication::translate("lufsus::WimTool", "Source file is not set for %1")
                        .arg(update.pathInWim));
      return false;
    }
    //--- Порядок аргументов в add: сначала источник на диске, потом путь в WIM ---
    lines.append(QStringLiteral("add \"%1\" \"%2\"").arg(update.sourcePath, normalizePath(update.pathInWim)));
  }

  if (text != nullptr) {
    //--- Команда update читается из stdin, завершается пустой строкой ---
    *text = lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
  }
  setError(error, QString());
  return true;
}

bool WimTool::update(const QString &wimPath, int image, const QList<WimUpdate> &updates,
                     const CancelFn &isCancelled, QString *error)
{
  if (!QFileInfo::exists(wimPath)) {
    assign(error, QCoreApplication::translate("lufsus::WimTool", "WIM file not found: %1").arg(wimPath));
    return false;
  }

  QString commandFile;
  if (!buildCommandFile(updates, &commandFile, error)) {
    return false;
  }
  if (commandFile.isEmpty()) {
    setError(error, QString());
    return true;  //--- Нечего менять: не запускаем утилиту впустую ---
  }

  const RunResult result =
      run(QStringList{QStringLiteral("update"), wimPath, QString::number(image)},
          commandFile.toUtf8(), kUpdateTimeoutMs, isCancelled);
  if (!result.ok) {
    assign(error, result.error.isEmpty() ? fallbackReason(result) : result.error);
    return false;
  }

  setError(error, QString());
  return true;
}

}  // namespace lufsus
