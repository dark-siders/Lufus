#include "core/windows/BcdBuilder.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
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

/// Запустить hivexsh с набором команд. Возвращает код выхода процесса;
/// false — только если процесс не удалось запустить/дождаться.
bool runHivexshScript(const QString &hivePath, const QString &script, int *exitCode,
                      QByteArray *output, QString *error)
{
  const QString program = BcdBuilder::executablePath();
  if (program.isEmpty()) {
    return assign(error, BcdBuilder::missingReason());
  }

  QProcess process;
  process.start(program, {hivePath});
  if (!process.waitForStarted(kStartTimeoutMs)) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Failed to launch hivexsh: %1")
                            .arg(process.errorString()));
  }
  process.write(script.toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(kRunTimeoutMs)) {
    process.kill();
    process.waitForFinished(2000);
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "hivexsh did not finish in time"));
  }
  if (process.exitStatus() != QProcess::NormalExit) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "hivexsh terminated abnormally"));
  }

  if (exitCode != nullptr) {
    *exitCode = process.exitCode();
  }
  if (output != nullptr) {
    *output = process.readAllStandardOutput();
  }
  setError(error, QString());
  return true;
}

/// Развернуть строку из вывода `lsval`: hivexsh экранирует `\\`, `"` и
/// непечатаемые символы (`\n`, `\r`, `\t`, `\xNN`).
QByteArray unescapeHivexString(const QString &text)
{
  QByteArray result;
  result.reserve(text.size());
  for (int i = 0; i < text.size(); ++i) {
    const QChar symbol = text.at(i);
    if (symbol != QLatin1Char('\\')) {
      result.append(char(symbol.unicode()));
      continue;
    }
    if (++i >= text.size()) {
      result.append('\\');
      break;
    }
    const QChar escaped = text.at(i);
    switch (escaped.unicode()) {
    case '\\':
      result.append('\\');
      break;
    case '"':
      result.append('"');
      break;
    case 'n':
      result.append('\n');
      break;
    case 'r':
      result.append('\r');
      break;
    case 't':
      result.append('\t');
      break;
    case 'x': {
      if (i + 2 >= text.size()) {
        return QByteArray();
      }
      bool ok = false;
      const int value = text.mid(i + 1, 2).toInt(&ok, 16);
      if (!ok) {
        return QByteArray();
      }
      result.append(char(value));
      i += 2;
      break;
    }
    default:
      result.append(char(escaped.unicode()));
      break;
    }
  }
  return result;
}

/// Разобрать `hex(7):7b,00,...` в байты. Пустой список — пустое значение.
QByteArray parseHivexHex(const QString &text)
{
  QByteArray result;
  const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
  result.reserve(parts.size());
  for (const QString &part : parts) {
    bool ok = false;
    const int value = part.trimmed().toInt(&ok, 16);
    if (!ok || value < 0 || value > 0xFF) {
      return QByteArray();
    }
    result.append(char(value));
  }
  return result;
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
  const QString objectGuid = normalizeGuid(guid);
  if (objectGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Invalid BCD object GUID: %1")
                            .arg(guid));
  }

  int exitCode = 0;
  QString processError;
  if (!runHivexshScript(hivePath,
                        QStringLiteral("cd \\Objects\\{%1}\n").arg(objectGuid), &exitCode,
                        nullptr, &processError)) {
    return assign(error, processError);
  }
  if (exitCode != 0) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "BCD object {%1} is missing")
                            .arg(objectGuid));
  }
  setError(error, QString());
  return true;
}

bool BcdBuilder::hiveElementValue(const QString &hivePath, const QString &objectGuid,
                                  const QString &element, QByteArray *data, int *type,
                                  QString *error)
{
  const QString object = normalizeGuid(objectGuid);
  if (object.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Invalid BCD object GUID: %1")
                            .arg(objectGuid));
  }
  if (element.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "The BCD element name is empty"));
  }

  int exitCode = 0;
  QByteArray output;
  QString processError;
  const QString script = QStringLiteral("cd \\Objects\\{%1}\\Elements\\%2\nlsval\n")
                             .arg(object, element);
  if (!runHivexshScript(hivePath, script, &exitCode, &output, &processError)) {
    return assign(error, processError);
  }
  if (exitCode != 0) {
    return assign(error, QCoreApplication::translate(
                             "lufus::BcdBuilder",
                             "BCD element %1\\%2 is missing").arg(object, element));
  }

  //--- Полный lsval печатает тип и значение: `"Element"="текст"` для REG_SZ
  //    или `"Element"=hex(7):01,02` для двоичных. Разбор по префиксу, чтобы
  //    не спутать отсутствующее значение с пустым. ---
  const QString prefix = QStringLiteral("\"Element\"=");
  const QStringList lines = QString::fromLocal8Bit(output).split(QLatin1Char('\n'));
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (!line.startsWith(prefix)) {
      continue;
    }
    const QString value = line.mid(prefix.size());
    if (value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))) {
      if (data != nullptr) {
        *data = unescapeHivexString(value.mid(1, value.size() - 2));
      }
      if (type != nullptr) {
        *type = 1;  // REG_SZ
      }
      setError(error, QString());
      return true;
    }
    if (value.startsWith(QStringLiteral("hex("))) {
      const int close = value.indexOf(QLatin1Char(')'));
      if (close < 0 || close + 1 >= value.size() || value.at(close + 1) != QLatin1Char(':')) {
        break;
      }
      bool ok = false;
      const int regType = value.mid(4, close - 4).toInt(&ok, 16);
      if (!ok) {
        break;
      }
      if (data != nullptr) {
        *data = parseHivexHex(value.mid(close + 2));
      }
      if (type != nullptr) {
        *type = regType;
      }
      setError(error, QString());
      return true;
    }
    break;
  }

  return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                   "BCD element %1\\%2 has no value")
                          .arg(object, element));
}

bool BcdBuilder::verifyBootReferences(const QString &hivePath, const Options &options,
                                      QString *error)
{
  const QString loaderGuid = normalizeGuid(options.loaderGuid);
  const QString resumeGuid = normalizeGuid(options.resumeGuid);
  if (loaderGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Invalid loader GUID: %1")
                            .arg(options.loaderGuid));
  }
  if (resumeGuid.isEmpty()) {
    return assign(error, QCoreApplication::translate("lufus::BcdBuilder",
                                                     "Invalid resume GUID: %1")
                            .arg(options.resumeGuid));
  }

  const QString bootManager = QString::fromLatin1(kTemplateBootManagerGuid);
  const QString loaderReference = QStringLiteral("{%1}").arg(loaderGuid);
  const QString resumeReference = QStringLiteral("{%1}").arg(resumeGuid);

  struct Reference {
    QString object;
    QString element;
    QString label;
    QString expected;
  };
  const QList<Reference> references{
      {bootManager, QStringLiteral("23000003"), QStringLiteral("Windows Boot Manager/23000003"),
       loaderReference},
      {bootManager, QStringLiteral("23000006"), QStringLiteral("Windows Boot Manager/23000006"),
       resumeReference},
      {loaderGuid, QStringLiteral("23000003"), QStringLiteral("Windows Boot Loader/23000003"),
       resumeReference}};

  for (const Reference &reference : references) {
    QByteArray data;
    int type = 0;
    QString readError;
    if (!hiveElementValue(hivePath, reference.object, reference.element, &data, &type,
                          &readError)) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The BCD element %1 is missing: %2")
                              .arg(reference.label, readError));
    }
    const QString actual = type == 1 ? QString::fromLatin1(data)
                                     : hexValue(data, type);
    if (type != 1 || actual.compare(reference.expected, Qt::CaseInsensitive) != 0) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The BCD element %1 points to %2 instead of %3")
                              .arg(reference.label, actual.isEmpty() ? QStringLiteral("-") : actual,
                                   reference.expected));
    }
  }

  //--- 24000001 — REG_MULTI_SZ с порядком загрузки. Именно её читает bootmgr,
  //    чтобы найти объект загрузчика; текстовая ссылка 23000003 без этой
  //    записи тоже даёт пустой синий экран. ---
  QByteArray order;
  int orderType = 0;
  QString orderError;
  if (!hiveElementValue(hivePath, bootManager, QStringLiteral("24000001"), &order, &orderType,
                        &orderError)) {
    return assign(error, QCoreApplication::translate(
                             "lufus::BcdBuilder",
                             "The BCD element Windows Boot Manager/24000001 is missing: %1")
                            .arg(orderError));
  }
  QString displayOrderError;
  const QByteArray expectedOrder = displayOrder(loaderGuid, &displayOrderError);
  if (expectedOrder.isEmpty()) {
    return assign(error, displayOrderError);
  }
  if (orderType != 7 || order != expectedOrder) {
    return assign(error, QCoreApplication::translate(
                             "lufus::BcdBuilder",
                             "The BCD element Windows Boot Manager/24000001 does not list "
                             "the boot loader object"));
  }

  //--- device-элементы 11000001/21000001. Длина критична: Windows принимает
  //    только эталонные 88 байт, а 92-байтовый элемент (раскладка BCD-SYS)
  //    даёт пустой синий экран — bootmgr падает раньше, чем отрисует текст
  //    ошибки. Проверяем и длину (жёстко), и содержимое: одно лишь равенство
  //    с deviceElement() регресс не ловит, обе стороны могут вырасти вместе. ---
  struct DeviceReference {
    QString object;
    QString element;
    QString label;
    QByteArray expected;
  };
  const QList<DeviceReference> devices{
      {bootManager, QStringLiteral("11000001"),
       QStringLiteral("Windows Boot Manager/11000001"),
       deviceElement(options.espPartitionGuid, options.diskGuid)},
      {loaderGuid, QStringLiteral("11000001"),
       QStringLiteral("Windows Boot Loader/11000001"),
       deviceElement(options.windowsPartitionGuid, options.diskGuid)},
      {loaderGuid, QStringLiteral("21000001"),
       QStringLiteral("Windows Boot Loader/21000001"),
       deviceElement(options.windowsPartitionGuid, options.diskGuid)}};

  for (const DeviceReference &device : devices) {
    if (device.expected.size() != kDeviceElementSize) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The device element requires 16-byte partition and disk GUIDs"));
    }
    QByteArray data;
    int type = 0;
    QString readError;
    if (!hiveElementValue(hivePath, device.object, device.element, &data, &type,
                          &readError)) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The BCD element %1 is missing: %2")
                              .arg(device.label, readError));
    }
    if (data.size() != kDeviceElementSize) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The BCD element %1 has %2 bytes instead of %3")
                              .arg(device.label)
                              .arg(data.size())
                              .arg(kDeviceElementSize));
    }
    if (data != device.expected) {
      return assign(error, QCoreApplication::translate(
                               "lufus::BcdBuilder",
                               "The BCD element %1 points to another device")
                              .arg(device.label));
    }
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

  //--- Раскладка эталона bcdboot (`BCD-RUFUS`): GPT-устройство, 88 байт.
  //    Длина критична: 92-байтовый элемент из BCD-SYS (Linux/update_device.sh)
  //    Windows отвергает — bootmgr.efi падает до winload.efi с пустым синим
  //    экраном (проверено на железе и в QEMU). ---
  QByteArray element(kDeviceElementSize, '\0');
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

  //--- Проверки существования объектов мало: BCD-RUFUS уже содержит нужные
  //    объекты, поэтому патч, который «забыл» переписать 23000003/23000006
  //    или не выполнил commit, пройдёт её молча. Читаем сами элементы и
  //    сверяем ссылки с ожидаемыми GUID. ---
  QString referenceError;
  if (!verifyBootReferences(outputHivePath, options, &referenceError)) {
    QFile::remove(outputHivePath);
    return assign(error, QCoreApplication::translate(
                             "lufus::BcdBuilder",
                             "The boot configuration has inconsistent references: %1")
                            .arg(referenceError));
  }

  if (log) {
    log(QCoreApplication::translate("lufus::BcdBuilder",
                                    "BCD references verified (loader, resume, boot order)"));
  }

  if (log) {
    log(QCoreApplication::translate("lufus::BcdBuilder", "BCD built (%1 bytes)")
            .arg(QFileInfo(outputHivePath).size()));
  }
  setError(error, QString());
  return true;
}

}  // namespace lufus
