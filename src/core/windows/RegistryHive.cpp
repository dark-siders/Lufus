#include "core/windows/RegistryHive.h"

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace lufsus {

namespace {

constexpr const char *kExecutable = "reged";

constexpr int kPollIntervalMs = 200;
constexpr int kStartTimeoutMs = 10000;

/// Правка и экспорт идут секунды на нормальном SYSTEM hive, но на медленном
/// носителе с распакованным образом это вполне может занять минуты
constexpr int kImportTimeoutMs = 300000;
constexpr int kExportTimeoutMs = 300000;

struct RunResult
{
  bool ok = false;
  bool cancelled = false;
  QByteArray stdOut;
  QByteArray stdErr;
  QString error;
};

/// Запуск reged со списком аргументов и без shell
RunResult run(const QStringList &arguments, int timeoutMs, const RegistryHive::CancelFn &isCancelled)
{
  RunResult result;

  const QString resolved = RegistryHive::executablePath();
  if (resolved.isEmpty()) {
    result.error = RegistryHive::missingReason();
    return result;
  }

  QProcess process;
  process.setProgram(resolved);
  process.setArguments(arguments);
  process.start(QIODevice::ReadOnly);

  if (!process.waitForStarted(kStartTimeoutMs)) {
    result.error = QCoreApplication::translate("lufsus::RegistryHive", "Failed to launch %1: %2")
                       .arg(QString::fromLatin1(kExecutable), process.errorString());
    return result;
  }

  int remaining = timeoutMs;
  while (!process.waitForFinished(kPollIntervalMs)) {
    if (isCancelled && isCancelled()) {
      process.kill();
      process.waitForFinished(2000);
      result.cancelled = true;
      result.error = QCoreApplication::translate("lufsus::RegistryHive", "Cancelled");
      return result;
    }
    remaining -= kPollIntervalMs;
    if (remaining <= 0) {
      process.kill();
      process.waitForFinished(2000);
      result.error = QCoreApplication::translate("lufsus::RegistryHive", "%1 did not finish in time").arg(QString::fromLatin1(kExecutable));
      return result;
    }
  }

  //--- Отмену проверяем и после завершения: на маленьком hive операция
  //    укладывается в первую же паузу ---
  if (isCancelled && isCancelled()) {
    result.cancelled = true;
    result.error = QCoreApplication::translate("lufsus::RegistryHive", "Cancelled");
    return result;
  }

  result.stdOut = process.readAllStandardOutput();
  result.stdErr = process.readAllStandardError();

  if (process.exitStatus() != QProcess::NormalExit) {
    result.error = QCoreApplication::translate("lufsus::RegistryHive", "%1 crashed").arg(QString::fromLatin1(kExecutable));
    return result;
  }

  //--- reged не всегда ставит ненулевой код: отсутствующий ключ при экспорте
  //    он считает успехом и пишет об этом только в stdout. Поэтому признак
  //    успеха — не код возврата, а разбор вывода вызывающим кодом.
  result.ok = true;
  return result;
}

/// Строка из вывода reged, по которой понятно, что операция не вышла
QString diagnostic(const RunResult &result)
{
  QString text = QString::fromLocal8Bit(result.stdErr).trimmed();
  if (text.isEmpty()) {
    text = QString::fromLocal8Bit(result.stdOut).trimmed();
  }
  text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
  //--- Многострочный вывод reged в сообщение об ошибке не годится: в журнале
  //    это выглядит как полусломанный текст. Оставляем первую строку. ---
  const int newline = text.indexOf(QLatin1Char('\n'));
  if (newline >= 0) {
    text.truncate(newline);
  }
  return text;
}

}  // namespace

QString RegistryHive::defaultPrefix()
{
  return QStringLiteral("HKEY_LOCAL_MACHINE");
}

QString RegistryHive::labConfigPath()
{
  return QStringLiteral("\\Setup\\LabConfig");
}

QString RegistryHive::systemHivePathInWim()
{
  return QStringLiteral("Windows/System32/config/SYSTEM");
}

QStringList RegistryHive::hardwareBypassNames()
{
  //--- Rufus (src/wue.c) создаёт три ключа. В новых Windows 11 (24H2+) проверяются
  //    также CPU и Storage — добавляем их для полного обхода. ---
  return {QStringLiteral("BypassTPMCheck"), QStringLiteral("BypassSecureBootCheck"),
          QStringLiteral("BypassRAMCheck"), QStringLiteral("BypassCPUCheck"),
          QStringLiteral("BypassStorageCheck")};
}

bool RegistryHive::isAvailable()
{
  return !executablePath().isEmpty();
}

QString RegistryHive::executablePath()
{
  return QStandardPaths::findExecutable(QString::fromLatin1(kExecutable));
}

QString RegistryHive::missingReason()
{
  return QCoreApplication::translate("lufsus::RegistryHive", "Registry tool %1 not found in PATH. Needed to disable the TPM, Secure Boot and RAM checks. Install the 'chntpw' package.")
      .arg(QString::fromLatin1(kExecutable));
}

bool RegistryHive::isSafeKeySpec(const QString &prefix, const QString &keyPath, QString *error)
{
  for (const QString &text : {prefix, keyPath}) {
    for (const QChar c : text) {
      //--- Перевод строки ломает построчный формат .reg, а скобки и кавычки —
      //    заголовок секции. Остальное reged переживает, но мы не хотим
      //    писать в реестр произвольные имена. ---
      if (c == QLatin1Char('\n') || c == QLatin1Char('\r') || c == QLatin1Char('[')
          || c == QLatin1Char(']') || c == QLatin1Char('"') || c.category() == QChar::Other_Control) {
        if (error) {
          *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry key specification contains a character that breaks the .reg format");
        }
        return false;
      }
    }
  }
  if (prefix.isEmpty()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry key prefix is empty");
    }
    return false;
  }
  return true;
}

QByteArray RegistryHive::buildImportReg(const QString &prefix, const QString &keyPath,
                                        const QList<RegistryDword> &values)
{
  QString text;
  text += QLatin1String("Windows Registry Editor Version 5.00\r\n\r\n");
  text += QLatin1Char('[') + prefix + keyPath + QLatin1String("]\r\n");
  for (const RegistryDword &dword : values) {
    text += QLatin1Char('"') + dword.name + QLatin1String("\"=dword:");
    text += QStringLiteral("%1").arg(dword.value, 8, 16, QLatin1Char('0'));
    text += QLatin1String("\r\n");
  }
  text += QLatin1String("\r\n");
  return text.toLatin1();
}

QList<quint32> RegistryHive::parseDwords(const QByteArray &reg, const QString &prefix,
                                         const QString &keyPath, const QStringList &names)
{
  QList<quint32> result;

  const QString text = QString::fromLatin1(reg);
  //--- Ищем секцию нужного ключа. reged пишет CRLF, но на всякий случай
  //    приводим строки к единому виду. ---
  const QStringList lines = text.split(QRegularExpression(QStringLiteral("\r\n|\n|\r")));

  const QString wanted = QLatin1Char('[') + prefix + keyPath + QLatin1Char(']');
  bool inside = false;
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
      inside = line.compare(wanted, Qt::CaseInsensitive) == 0;
      continue;
    }
    if (!inside || !line.startsWith(QLatin1Char('"'))) {
      continue;
    }
    const int close = line.indexOf(QLatin1String("\"=dword:"), 1);
    if (close < 0) {
      continue;
    }
    const QString name = line.mid(1, close - 1);
    const QString digits = line.mid(close + 9).trimmed();
    bool ok = false;
    const quint32 value = digits.toUInt(&ok, 16);
    if (!ok) {
      continue;
    }
    if (names.isEmpty() || names.contains(name, Qt::CaseInsensitive)) {
      result.append(value);
    }
  }
  return result;
}

bool RegistryHive::writeDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                               const QList<RegistryDword> &values, const CancelFn &isCancelled,
                               QString *error)
{
  if (!isSafeKeySpec(prefix, keyPath, error)) {
    return false;
  }
  if (values.isEmpty()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "No registry values to write");
    }
    return false;
  }
  if (!QFile::exists(hivePath)) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry hive not found: %1").arg(hivePath);
    }
    return false;
  }

  QTemporaryDir dir;
  if (!dir.isValid()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Cannot create temporary directory: %1").arg(dir.errorString());
    }
    return false;
  }

  const QString regPath = dir.filePath(QStringLiteral("import.reg"));
  QFile reg(regPath);
  if (!reg.open(QIODevice::WriteOnly)) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Cannot write %1: %2").arg(regPath, reg.errorString());
    }
    return false;
  }
  const QByteArray content = buildImportReg(prefix, keyPath, values);
  if (reg.write(content) != content.size()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Cannot write %1: %2").arg(regPath, reg.errorString());
    }
    return false;
  }
  reg.close();

  //--- Порядок аргументов именно такой: глагол, hive, префикс, файл.
  //    -C заставляет reged сохранить hive без вопроса. ---
  const RunResult result = run({QStringLiteral("-C"), QStringLiteral("-I"), hivePath, prefix, regPath},
                               kImportTimeoutMs, isCancelled);
  if (!result.ok) {
    if (error) {
      *error = result.error;
    }
    return false;
  }

  const QString output = QString::fromLocal8Bit(result.stdOut);
  if (output.contains(QLatin1String("FAILED"), Qt::CaseInsensitive)) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry import failed: %1").arg(diagnostic(result));
    }
    return false;
  }
  return true;
}

bool RegistryHive::verifyDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                                const QStringList &names, quint32 expected, const CancelFn &isCancelled,
                                QString *error)
{
  if (!isSafeKeySpec(prefix, keyPath, error)) {
    return false;
  }

  QTemporaryDir dir;
  if (!dir.isValid()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Cannot create temporary directory: %1").arg(dir.errorString());
    }
    return false;
  }

  const QString regPath = dir.filePath(QStringLiteral("verify.reg"));
  const RunResult result = run({QStringLiteral("-x"), hivePath, prefix, keyPath, regPath},
                               kExportTimeoutMs, isCancelled);
  if (!result.ok) {
    if (error) {
      *error = result.error;
    }
    return false;
  }

  //--- reged создаёт файл с одной шапкой даже когда ключа нет, поэтому
  //    проверяем содержимое, а не код возврата. ---
  QFile reg(regPath);
  if (!reg.open(QIODevice::ReadOnly)) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Cannot read %1: %2").arg(regPath, reg.errorString());
    }
    return false;
  }
  const QList<quint32> found = parseDwords(reg.readAll(), prefix, keyPath, names);
  reg.close();

  if (found.size() != names.size()) {
    if (error) {
      *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry key %1%2 has %3 of %4 expected values")
                   .arg(prefix, keyPath)
                   .arg(found.size())
                   .arg(names.size());
    }
    return false;
  }
  for (const quint32 value : found) {
    if (value != expected) {
      if (error) {
        *error = QCoreApplication::translate("lufsus::RegistryHive", "Registry value is 0x%1, expected 0x%2")
                     .arg(QString::number(value, 16), QString::number(expected, 16));
      }
      return false;
    }
  }
  return true;
}

bool RegistryHive::applyDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                               const QList<RegistryDword> &values, const CancelFn &isCancelled,
                               QString *error)
{
  if (!writeDwords(hivePath, prefix, keyPath, values, isCancelled, error)) {
    return false;
  }
  //--- Проверяем тем же значением, что и писали: сейчас их всегда 1 ---
  quint32 expected = 0;
  if (!values.isEmpty()) {
    expected = values.first().value;
  }
  QStringList names;
  names.reserve(values.size());
  for (const RegistryDword &dword : values) {
    names.append(dword.name);
  }
  return verifyDwords(hivePath, prefix, keyPath, names, expected, isCancelled, error);
}

}  // namespace lufsus