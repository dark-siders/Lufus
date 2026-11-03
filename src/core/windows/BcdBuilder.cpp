#include "core/windows/BcdBuilder.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>
#include <QUuid>

#include <cstring>

namespace lufus {

namespace {

constexpr const char *kExecutable = "hivexsh";

constexpr int kStartTimeoutMs = 10000;
constexpr int kRunTimeoutMs = 120000;
constexpr int kPollIntervalMs = 200;

/// Байты в виде списка `01,02,ff` — так их понимает hivexsh после `hex:<type>:`
QString hexBytes(const QByteArray &bytes)
{
  QStringList parts;
  parts.reserve(bytes.size());
  for (const char byte : bytes) {
    parts.append(QStringLiteral("%1").arg(quint8(byte), 2, 16, QLatin1Char('0')));
  }
  return parts.join(QLatin1Char(','));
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

/// Строка, которую можно положить в `string:` без экранирования:
/// только 7-битный ASCII, без управляющих символов и без плейсхолдеров.
bool isPlainAscii(const QString &text, QString *error)
{
  if (text.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "The value is empty"));
  }
  for (const QChar symbol : text) {
    if (symbol.unicode() < 0x20 || symbol.unicode() > 0x7E) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "Only 7-bit ASCII without control characters is supported: %1")
                               .arg(text));
    }
    if (symbol == QLatin1Char('%')) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The value must not contain placeholders: %1").arg(text));
    }
  }
  setError(error, QString());
  return true;
}

}  // namespace

bool BcdBuilder::isAvailable()
{
  return !executablePath().isEmpty();
}

QString BcdBuilder::executablePath()
{
  return QStandardPaths::findExecutable(QString::fromLatin1(kExecutable));
}

QString BcdBuilder::missingReason()
{
  return QCoreApplication::translate(
      "lufus::BcdBuilder",
      "hivexsh not found: Windows To Go boot configuration is unavailable");
}

bool BcdBuilder::hiveContainsObject(const QString &hivePath, const QString &guid, QString *error)
{
  const QString program = executablePath();
  if (program.isEmpty()) {
    return assign(error, missingReason());
  }
  const QString objectGuid = normalizeGuid(guid);
  if (objectGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Invalid BCD object GUID: %1")
                            .arg(guid));
  }

  QProcess process;
  process.start(program, {hivePath});
  if (!process.waitForStarted(kStartTimeoutMs)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to launch hivexsh: %1")
                            .arg(process.errorString()));
  }
  process.write(QStringLiteral("cd \\Objects\\{%1}\n").arg(objectGuid).toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(kRunTimeoutMs)) {
    process.kill();
    process.waitForFinished(2000);
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "hivexsh did not finish in time"));
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "BCD object {%1} is missing")
                            .arg(objectGuid));
  }
  setError(error, QString());
  return true;
}

QString BcdBuilder::normalizeGuid(const QString &guid)
{
  const QUuid uuid(guid);
  if (uuid.isNull()) {
    return QString();
  }
  return uuid.toString(QUuid::WithoutBraces).toLower();
}

bool BcdBuilder::isValidProductName(const QString &name, QString *error)
{
  return isPlainAscii(name, error);
}

QByteArray BcdBuilder::deviceElement(const QByteArray &partitionGuid,
                                     const QByteArray &diskGuid,
                                     QString *error)
{
  if (partitionGuid.size() != 16 || diskGuid.size() != 16) {
    assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                              "The device element requires 16-byte partition and disk GUIDs"));
    return QByteArray();
  }

  //--- Раскладка BCD-SYS (Linux/update_device.sh): GPT-устройство, 92 байта ---
  QByteArray element(92, '\0');
  element[16] = char(0x06);
  element[24] = char(0x48);
  element.replace(32, 16, partitionGuid);
  //--- Смещение 52: байт схемы (00 — GPT) и три нуля уже стоят ---
  element.replace(56, 16, diskGuid);

  setError(error, QString());
  return element;
}

QString BcdBuilder::hexValue(const QByteArray &bytes, const int type)
{
  return QStringLiteral("hex:%1:%2").arg(type).arg(hexBytes(bytes));
}

QByteArray BcdBuilder::displayOrder(const QString &loaderGuid, QString *error)
{
  const QString guid = normalizeGuid(loaderGuid);
  if (guid.isEmpty()) {
    assign(error, QCoreApplication::translate("lufus::BcdBuilder", "Invalid loader GUID: %1")
                      .arg(loaderGuid));
    return QByteArray();
  }

  //--- REG_MULTI_SZ: «{guid}» в UTF-16LE, 00 00 — конец строки, 00 00 — конец
  //    списка. Для GUID в скобках всегда 76 + 2 + 2 = 80 байт ---
  const QString text = QStringLiteral("{%1}").arg(guid);
  QByteArray bytes(reinterpret_cast<const char *>(text.utf16()), int(text.size()) * 2);
  bytes.append(QByteArray(4, '\0'));

  setError(error, QString());
  return bytes;
}

bool BcdBuilder::buildScript(const QString &scriptTemplatePath, const Options &options,
                             QString *script, QString *error)
{
  QFile templateFile(scriptTemplatePath);
  if (!templateFile.open(QIODevice::ReadOnly)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to read the BCD script template: %1")
                            .arg(scriptTemplatePath));
  }
  const QString source = QString::fromUtf8(templateFile.readAll());
  templateFile.close();

  const QString loaderGuid = normalizeGuid(options.loaderGuid);
  const QString resumeGuid = normalizeGuid(options.resumeGuid);
  if (loaderGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "Invalid loader GUID: %1")
                            .arg(options.loaderGuid));
  }
  if (resumeGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "Invalid resume GUID: %1")
                            .arg(options.resumeGuid));
  }
  if (!isPlainAscii(options.locale, error)) {
    return false;
  }
  if (!isPlainAscii(options.productName, error)) {
    return false;
  }

  QString deviceEspError;
  const QByteArray deviceEsp = deviceElement(options.espPartitionGuid, options.diskGuid, &deviceEspError);
  if (deviceEsp.isEmpty()) {
    return assign(error, deviceEspError);
  }
  QString deviceWindowsError;
  const QByteArray deviceWindows =
      deviceElement(options.windowsPartitionGuid, options.diskGuid, &deviceWindowsError);
  if (deviceWindows.isEmpty()) {
    return assign(error, deviceWindowsError);
  }
  QString orderError;
  const QByteArray order = displayOrder(loaderGuid, &orderError);
  if (order.isEmpty()) {
    return assign(error, orderError);
  }

  QString result = source;
  //--- Сначала ESP: у плейсхолдеров общий префикс, порядок замены важен ---
  result.replace(QStringLiteral("%DEVICE_ESP%"), hexValue(deviceEsp));
  result.replace(QStringLiteral("%DEVICE%"), hexValue(deviceWindows));
  //--- Шаблон уже содержит префикс `hex:7:` — подставляем только байты ---
  result.replace(QStringLiteral("%DISPLAY_ORDER%"), hexBytes(order));
  result.replace(QStringLiteral("%LOADER_GUID%"), loaderGuid);
  result.replace(QStringLiteral("%RESUME_GUID%"), resumeGuid);
  result.replace(QStringLiteral("%LOCALE%"), options.locale);
  result.replace(QStringLiteral("%PRODUCT%"), options.productName);

  //--- Незаполненный плейсхолдер означает, что шаблон и код разошлись.
  //    Лучше остановиться, чем собрать BCD со строкой «%LOCALE%» ---
  const QStringList placeholders{
      QStringLiteral("%DEVICE_ESP%"), QStringLiteral("%DEVICE%"),
      QStringLiteral("%DISPLAY_ORDER%"), QStringLiteral("%LOADER_GUID%"),
      QStringLiteral("%RESUME_GUID%"), QStringLiteral("%LOCALE%"),
      QStringLiteral("%PRODUCT%")};
  for (const QString &placeholder : placeholders) {
    if (result.contains(placeholder)) {
      return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                       "Unresolved placeholder in the BCD script: %1")
                              .arg(placeholder));
    }
  }

  if (script != nullptr) {
    *script = result;
  }
  setError(error, QString());
  return true;
}

bool BcdBuilder::build(const QString &templateHivePath, const QString &scriptTemplatePath,
                       const QString &outputHivePath, const Options &options,
                       const LogFn &log, const CancelFn &cancelled, QString *error)
{
  if (outputHivePath.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "The output hive path is empty"));
  }
  const QString program = executablePath();
  if (program.isEmpty()) {
    return assign(error, missingReason());
  }

  //--- Шаблон — настоящий hive: сигнатура regf и размер не меньше заголовка.
  //    Подменённый или обрезанный ресурс должен остановить сборку ---
  QFile templateFile(templateHivePath);
  if (!templateFile.open(QIODevice::ReadOnly)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to read the BCD template: %1")
                            .arg(templateHivePath));
  }
  const QByteArray hive = templateFile.readAll();
  templateFile.close();
  if (hive.size() < 512 || !hive.startsWith("regf")) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "The BCD template is not a registry hive: %1")
                            .arg(templateHivePath));
  }

  if (!QDir().mkpath(QFileInfo(outputHivePath).absolutePath())) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to create the directory for %1")
                            .arg(outputHivePath));
  }
  QFile::remove(outputHivePath);
  QFile output(outputHivePath);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to write the BCD hive: %1")
                            .arg(outputHivePath));
  }
  if (output.write(hive) != hive.size()) {
    output.close();
    QFile::remove(outputHivePath);
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to write the BCD hive: %1")
                            .arg(outputHivePath));
  }
  output.close();

  QString script;
  if (!buildScript(scriptTemplatePath, options, &script, error)) {
    QFile::remove(outputHivePath);
    return false;
  }

  const QString scriptPath = outputHivePath + QStringLiteral(".hivex");
  QFile scriptFile(scriptPath);
  if (!scriptFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    QFile::remove(outputHivePath);
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to write the BCD script: %1")
                            .arg(scriptPath));
  }
  scriptFile.write(script.toUtf8());
  scriptFile.close();

  if (log) {
    log(QCoreApplication::translate("lufus::BcdBuilder", "Building the BCD with hivexsh..."));
  }

  QProcess process;
  process.start(program, {QStringLiteral("-w"), outputHivePath, QStringLiteral("-f"), scriptPath});
  if (!process.waitForStarted(kStartTimeoutMs)) {
    QFile::remove(scriptPath);
    QFile::remove(outputHivePath);
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "Failed to launch hivexsh: %1")
                            .arg(process.errorString()));
  }

  QElapsedTimer timer;
  timer.start();
  while (!process.waitForFinished(kPollIntervalMs)) {
    if (cancelled && cancelled()) {
      process.kill();
      process.waitForFinished(2000);
      QFile::remove(scriptPath);
      QFile::remove(outputHivePath);
      return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "Cancelled"));
    }
    if (timer.elapsed() > kRunTimeoutMs) {
      process.kill();
      process.waitForFinished(2000);
      QFile::remove(scriptPath);
      QFile::remove(outputHivePath);
      return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                       "hivexsh did not finish in time"));
    }
  }

  QFile::remove(scriptPath);

  const QString standardError = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    QFile::remove(outputHivePath);
    const QString reason = standardError.isEmpty()
                               ? QCoreApplication::translate("lufus::BcdBuilder",
                                                             "hivexsh exited with code %1")
                                     .arg(process.exitCode())
                               : standardError;
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder", "BCD build failed: %1")
                            .arg(reason));
  }
  if (!QFileInfo::exists(outputHivePath)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "hivexsh did not produce a BCD hive: %1")
                            .arg(outputHivePath));
  }

  //--- Ссылки в BCD — это GUID объектов: WBM ищет загрузчик и resume именно
  //    по ним. Скрипт подставляет %LOADER_GUID%/%RESUME_GUID% только в ссылки,
  //    а объекты лежат в шаблоне, поэтому случайный GUID даёт висячую ссылку:
  //    bootmgr.efi не находит объект и падает до winload.efi — пустой синий
  //    экран без кода. Проверяем, что оба объекта реально есть в hive. ---
  for (const QString &guid : {options.loaderGuid, options.resumeGuid}) {
    QString objectError;
    if (!hiveContainsObject(outputHivePath, guid, &objectError)) {
      QFile::remove(outputHivePath);
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The boot configuration references a missing BCD object: %1")
                              .arg(objectError));
    }
  }

  if (log) {
    log(QCoreApplication::translate("lufus::BcdBuilder", "BCD built (%1 bytes)")
            .arg(QFileInfo(outputHivePath).size()));
  }
  setError(error, QString());
  return true;
}

}  // namespace lufus
