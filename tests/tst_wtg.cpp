#include <QtTest>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QXmlStreamReader>

#include <unistd.h>

#include "IsoImageBuilder.h"
#include "core/IsoExtractor.h"
#include "core/PartitionTable.h"
#include "core/Types.h"
#include "core/windows/BcdBuilder.h"
#include "core/windows/WindowsToGoWriter.h"
#include "core/windows/WimTool.h"

using namespace lufus;

namespace {

constexpr quint64 kGiB = 1024ull * 1024ull * 1024ull;

QByteArray guid(const QString &text)
{
  return PartitionTable::fromString(text);
}

QVector<GptPartition> gptEntries(const WtgLayout &layout)
{
  QVector<GptPartition> parts;
  for (const WtgPartition &partition : layout.partitions) {
    GptPartition entry;
    entry.typeGuid = PartitionTable::gptTypeGuidFor(partition.kind, partition.isEsp);
    entry.uniqueGuid = partition.uniqueGuid;
    entry.firstLba = partition.firstLba;
    entry.lastLba = partition.firstLba + partition.sectors - 1;
    entry.name = partition.name;
    parts << entry;
  }
  return parts;
}

/// Канонический вид BCD: остаётся структура (объекты, элементы, типы и длины
/// значений), а изменчивые части вычищаются:
///   * `<mtime>` и `<byte_runs>` — время и раскладка значений в hive;
///   * GUID объектов, разделов и дисков → `{GUID}`;
///   * содержимое device-элементов (88 байт) → `device:88` (длина сохраняется:
///     именно 92-байтовый элемент давал пустой синий экран, §9.43);
///   * номер редакции Windows в `12000004` → `<edition>` (bcdboot пишет
///     «Windows 10» или «Windows 11» в зависимости от образа).
QString canonicalBcd(const QString &hivePath, QString *error)
{
  const QString hivexml = QStandardPaths::findExecutable(QStringLiteral("hivexml"));
  if (hivexml.isEmpty()) {
    if (error != nullptr) {
      *error = QStringLiteral("hivexml not found");
    }
    return QString();
  }

  QProcess process;
  process.start(hivexml, {hivePath});
  if (!process.waitForFinished(120000)) {
    process.kill();
    process.waitForFinished();
    if (error != nullptr) {
      *error = QStringLiteral("hivexml did not finish: %1").arg(hivePath);
    }
    return QString();
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    if (error != nullptr) {
      *error = QStringLiteral("hivexml failed with code %1: %2")
                   .arg(process.exitCode())
                   .arg(QString::fromLocal8Bit(process.readAllStandardError()));
    }
    return QString();
  }

  QString xml = QString::fromUtf8(process.readAllStandardOutput());
  xml.remove(QRegularExpression(QStringLiteral("<mtime>[^<]*</mtime>")));
  xml.remove(QRegularExpression(QStringLiteral("<byte_runs>.*?</byte_runs>"),
                                QRegularExpression::DotMatchesEverythingOption));
  xml.replace(QRegularExpression(QStringLiteral(
                  "\\{[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                  "[0-9a-fA-F]{4}-[0-9a-fA-F]{12}\\}")),
              QStringLiteral("{GUID}"));

  //--- device-элементы различаются только GUID раздела/диска, поэтому
  //    заменяем содержимое, сохраняя длину. Замены собираем с конца:
  //    иначе позиции последующих совпадений сдвинутся. ---
  struct Replacement {
    int position;
    int length;
    QString text;
  };
  QVector<Replacement> replacements;
  const QRegularExpression deviceRe(QStringLiteral(
      "<value type=\"binary\" encoding=\"base64\" key=\"Element\" value=\"([^\"]*)\">"));
  QRegularExpressionMatchIterator matches = deviceRe.globalMatch(xml);
  while (matches.hasNext()) {
    const QRegularExpressionMatch match = matches.next();
    QString payload = match.captured(1);
    payload.remove(QRegularExpression(QStringLiteral("\\s")));
    const int padding = payload.count(QLatin1Char('='));
    const int bytes = payload.size() / 4 * 3 - padding;
    if (bytes != BcdBuilder::kDeviceElementSize) {
      continue;
    }
    replacements.prepend(Replacement{int(match.capturedStart()), int(match.capturedLength()),
                                     QStringLiteral("<value type=\"binary\" "
                                                    "key=\"Element\" value=\"device:%1\">")
                                         .arg(bytes)});
  }
  for (const Replacement &replacement : replacements) {
    xml.replace(replacement.position, replacement.length, replacement.text);
  }

  static const QRegularExpression productRe(QStringLiteral(
      "(<node name=\"12000004\"><value type=\"string\" key=\"Element\" "
      "value=\"Windows )\\d+(\")"));
  xml.replace(productRe, QStringLiteral("\\1<edition>\\2"));
  return xml;
}

}  // namespace

class TstWtg : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void deviceElementLayout();
  void deviceElementMatchesRufusReference();
  void bcdTemplateMatchesWindows11Reference();
  void deviceElementRejectsBadGuid();
  void guidMixedEndian();
  void hexValueFormats();
  void displayOrderBytes();
  void displayOrderRejectsBadGuid();
  void buildScriptSubstitutes();
  void buildScriptRejectsNonAscii();
  void productNameValidation();
  void bcdBuildsWithHivex();
  void bcdRufusPatchWritesOsdevice();
  void bcdBuildFixesCorruptedReferences();
  void bcdBuildRejectsStaleReferences();
  void bcdBuildRejectsMissingCommit();
  void bcdBuildRejectsDanglingGuid();
  void bootLocaleSelection();
  void sysprepUnattendDisablesWinRe();
  void sysprepUnattendBypassesOobeAccount();
  void formatClusterForWtg();
  void fat32EspClusterBudget();
  void planLayoutForLargeDevice();
  void planLayoutRejectsSmallDevice();
  void planLayoutRejectsContent();
  void planGptRoundTrip();
  void buildApplyCommand();
  void stagedWimTrust();
  void extractSingleFile();
  void extractSingleFileRejectsUnsafePath();
  void extractSingleFileMissingMember();

private:
  QString makeIso(const QString &name);

  QTemporaryDir m_temp;
};

void TstWtg::initTestCase()
{
  Q_INIT_RESOURCE(lufus);
  QVERIFY(m_temp.isValid());
}

void TstWtg::deviceElementLayout()
{
  const QString partitionText = QStringLiteral("00112233-4455-6677-8899-aabbccddeeff");
  const QString diskText = QStringLiteral("ffeeddcc-bbaa-9988-7766-554433221100");
  const QByteArray partition = guid(partitionText);
  const QByteArray disk = guid(diskText);

  QString error;
  const QByteArray element = BcdBuilder::deviceElement(partition, disk, &error);
  QVERIFY2(!element.isEmpty(), qPrintable(error));
  //--- 88 байт — длина эталона bcdboot (BCD-RUFUS). 92-байтовый элемент из
  //    BCD-SYS Windows отвергает: пустой синий экран до загрузки winload. ---
  QCOMPARE(element.size(), BcdBuilder::kDeviceElementSize);
  QCOMPARE(element.size(), 88);
  QCOMPARE(element.mid(0, 16), QByteArray(16, '\0'));
  QCOMPARE(element.mid(16, 2), QByteArray("\x06\x00", 2));
  QCOMPARE(element.mid(24, 2), QByteArray("\x48\x00", 2));
  QCOMPARE(element.mid(32, 16), partition);
  QCOMPARE(element.mid(48, 4), QByteArray(4, '\0'));
  QCOMPARE(element.at(52), '\0');
  QCOMPARE(element.mid(53, 3), QByteArray(3, '\0'));
  QCOMPARE(element.mid(56, 16), disk);
  QCOMPARE(element.mid(72, 16), QByteArray(16, '\0'));
}

void TstWtg::deviceElementMatchesRufusReference()
{
  //--- Golden-тест: раскладка device-элемента должна побайтно совпадать с
  //    эталоном bcdboot (BCD-RUFUS). Именно расхождение в 4 нулевых байта
  //    (92 вместо 88) давало пустой синий экран на реальной флешке. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: эталон BCD-RUFUS не читается");
  }

  const QString referencePath = m_temp.filePath(QStringLiteral("BCD-rufus-layout"));
  QFile::remove(referencePath);
  QVERIFY(QFile::copy(QStringLiteral(":/windows/bcd/BCD-RUFUS"), referencePath));

  const QString loaderObject = QStringLiteral("{f6839bc7-d455-11f1-a52b-e884a56b72d0}");
  QByteArray reference;
  int type = 0;
  QString error;
  QVERIFY2(BcdBuilder::hiveElementValue(referencePath, loaderObject,
                                        QStringLiteral("11000001"), &reference, &type, &error),
           qPrintable(error));
  QCOMPARE(type, 3);
  QCOMPARE(reference.size(), BcdBuilder::kDeviceElementSize);

  const QByteArray partition = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  const QByteArray disk = guid(QStringLiteral("ffeeddcc-bbaa-9988-7766-554433221100"));
  QByteArray expected = reference;
  expected.replace(32, 16, partition);
  expected.replace(56, 16, disk);

  error.clear();
  const QByteArray element = BcdBuilder::deviceElement(partition, disk, &error);
  QVERIFY2(!element.isEmpty(), qPrintable(error));
  QCOMPARE(element, expected);
}

void TstWtg::bcdTemplateMatchesWindows11Reference()
{
  //--- Эталон снят с флешки, записанной Rufus 4.15 на Windows 11 26H2:
  //    BCD создан `bcdboot` и структурно совпадает с нашим шаблоном. Тест
  //    фиксирует это соответствие: если BCD-RUFUS (или эталон) разойдётся по
  //    составу объектов/элементов, длины device-элемента или набору атрибутов,
  //    сборка Windows To Go перестанет быть эквивалентной bcdboot.
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: BCD не читается");
  }

  const QString referencePath =
      QStringLiteral(LUFUS_TEST_DATA_DIR "/wtg/BCD-win11.bin");
  QVERIFY2(QFileInfo::exists(referencePath), qPrintable(referencePath));

  //--- Хеш фиксируем отдельно: иначе «починка» теста правкой эталона
  //    (подогнать фикстуру под шаблон) прошла бы молча. ---
  QFile reference(referencePath);
  QVERIFY(reference.open(QIODevice::ReadOnly));
  QCOMPARE(QCryptographicHash::hash(reference.readAll(), QCryptographicHash::Sha256).toHex(),
           QByteArray("acd04ed5fd8cf72295c404d73d114bb8faa65611b62adda3f1adbda6c6213296"));

  const QString templatePath = m_temp.filePath(QStringLiteral("BCD-win11-template"));
  QFile::remove(templatePath);
  QVERIFY(QFile::copy(QStringLiteral(":/windows/bcd/BCD-RUFUS"), templatePath));

  QString error;
  const QString referenceXml = canonicalBcd(referencePath, &error);
  if (referenceXml.isEmpty()) {
    QSKIP(qPrintable(QStringLiteral("hivexml недоступен: %1").arg(error)));
  }
  error.clear();
  const QString templateXml = canonicalBcd(templatePath, &error);
  QVERIFY2(!templateXml.isEmpty(), qPrintable(error));

  //--- Защита от вырожденной нормализации: шаблон и эталон обязаны остаться
  //    содержательными — пять device-элементов по 88 байт и элементы
  //    загрузчика/winload на месте. ---
  QCOMPARE(referenceXml.count(QStringLiteral("value=\"device:88\"")), 5);
  QCOMPARE(templateXml.count(QStringLiteral("value=\"device:88\"")), 5);
  QVERIFY(referenceXml.contains(QStringLiteral("<node name=\"11000001\">")));
  QVERIFY(referenceXml.contains(QStringLiteral("\\Windows\\system32\\winload.efi")));
  QVERIFY(referenceXml.size() > 4000);

  if (templateXml != referenceXml) {
    int offset = 0;
    while (offset < templateXml.size() && offset < referenceXml.size()
           && templateXml.at(offset) == referenceXml.at(offset)) {
      ++offset;
    }
    const int from = qMax(0, offset - 90);
    QFAIL(qPrintable(QStringLiteral(
                         "BCD-RUFUS diverges from the Windows 11 reference at offset %1\n"
                         "template:  ...%2...\n"
                         "reference: ...%3...")
                         .arg(offset)
                         .arg(templateXml.mid(from, 180), referenceXml.mid(from, 180))));
  }
}

void TstWtg::deviceElementRejectsBadGuid()
{
  QString error;
  QVERIFY(BcdBuilder::deviceElement(QByteArray(8, '\0'), QByteArray(16, '\0'), &error).isEmpty());
  QVERIFY(!error.isEmpty());

  error.clear();
  QVERIFY(BcdBuilder::deviceElement(QByteArray(16, '\0'), QByteArray(), &error).isEmpty());
  QVERIFY(!error.isEmpty());
}

void TstWtg::guidMixedEndian()
{
  const QByteArray bytes = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  QCOMPARE(bytes, QByteArray::fromHex("33221100554477668899aabbccddeeff"));

  QCOMPARE(BcdBuilder::normalizeGuid(
               QStringLiteral("{00112233-4455-6677-8899-AABBCCDDEEFF}")),
           QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  QVERIFY(BcdBuilder::normalizeGuid(QStringLiteral("not-a-guid")).isEmpty());
}

void TstWtg::hexValueFormats()
{
  const QByteArray bytes = QByteArray::fromHex("0102ff");
  QCOMPARE(BcdBuilder::hexValue(bytes), QStringLiteral("hex:3:01,02,ff"));
  QCOMPARE(BcdBuilder::hexValue(bytes, 7), QStringLiteral("hex:7:01,02,ff"));
  QCOMPARE(BcdBuilder::hexValue(QByteArray()), QStringLiteral("hex:3:"));
}

void TstWtg::displayOrderBytes()
{
  const QString loader = QStringLiteral("00112233-4455-6677-8899-aabbccddeeff");
  QString error;
  const QByteArray value = BcdBuilder::displayOrder(loader, &error);
  QVERIFY2(!value.isEmpty(), qPrintable(error));
  QCOMPARE(value.size(), 80);
  QCOMPARE(value.right(4), QByteArray(4, '\0'));

  const QString text = QString::fromUtf16(reinterpret_cast<const char16_t *>(value.constData()), 38);
  QCOMPARE(text, QStringLiteral("{00112233-4455-6677-8899-aabbccddeeff}"));
}

void TstWtg::displayOrderRejectsBadGuid()
{
  QString error;
  QVERIFY(BcdBuilder::displayOrder(QStringLiteral("broken"), &error).isEmpty());
  QVERIFY(!error.isEmpty());
}

void TstWtg::buildScriptSubstitutes()
{
  const QString templatePath = m_temp.filePath(QStringLiteral("template.hivex"));
  QFile file(templatePath);
  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  file.write("%LOADER_GUID%\n%RESUME_GUID%\n%DEVICE_ESP%\n%DEVICE%\n%LOCALE%\n%PRODUCT%\nhex:7:%DISPLAY_ORDER%\n");
  file.close();

  BcdBuilder::Options options;
  options.loaderGuid = QStringLiteral("11111111-2222-3333-4444-555555555555");
  options.resumeGuid = QStringLiteral("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");
  options.locale = QStringLiteral("en-US");

  QString script;
  QString error;
  QVERIFY2(BcdBuilder::buildScript(templatePath, options, &script, &error), qPrintable(error));

  QVERIFY(!script.contains(QLatin1Char('%')));
  QVERIFY(script.contains(options.loaderGuid));
  QVERIFY(script.contains(options.resumeGuid));
  QVERIFY(script.contains(QStringLiteral("Windows 11 Pro")));
  QVERIFY(script.contains(QStringLiteral("en-US")));

  const QByteArray windowsElement = BcdBuilder::deviceElement(
      options.windowsPartitionGuid, options.diskGuid);
  const QByteArray espElement = BcdBuilder::deviceElement(
      options.espPartitionGuid, options.diskGuid);
  QVERIFY(script.contains(BcdBuilder::hexValue(windowsElement)));
  QVERIFY(script.contains(BcdBuilder::hexValue(espElement)));
  QVERIFY(script.contains(
      BcdBuilder::hexValue(BcdBuilder::displayOrder(options.loaderGuid), 7)));
}

void TstWtg::buildScriptRejectsNonAscii()
{
  const QString templatePath = m_temp.filePath(QStringLiteral("template-nonascii.hivex"));
  QFile file(templatePath);
  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  file.write("%PRODUCT%\n");
  file.close();

  BcdBuilder::Options options;
  options.loaderGuid = QStringLiteral("11111111-2222-3333-4444-555555555555");
  options.resumeGuid = QStringLiteral("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows Профессиональная");

  QString script;
  QString error;
  QVERIFY(!BcdBuilder::buildScript(templatePath, options, &script, &error));
  QVERIFY(script.isEmpty());
  QVERIFY(!error.isEmpty());
}

void TstWtg::productNameValidation()
{
  QString error;
  QVERIFY2(BcdBuilder::isValidProductName(QStringLiteral("Windows 11 Pro"), &error),
           qPrintable(error));
  QVERIFY(error.isEmpty());

  QVERIFY(!BcdBuilder::isValidProductName(QStringLiteral("Windows Профессиональная")));
  QVERIFY(!BcdBuilder::isValidProductName(QString()));
  QVERIFY(!BcdBuilder::isValidProductName(QStringLiteral("Windows %PRODUCT%")));
}

void TstWtg::bcdBuildsWithHivex()
{
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: сборка BCD не проверяется");
  }

  BcdBuilder::Options options;
  options.loaderGuid = QStringLiteral("11111111-2222-3333-4444-555555555555");
  options.resumeGuid = QStringLiteral("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY2(BcdBuilder::build(QStringLiteral(":/windows/bcd/BCD-NEW"),
                             QStringLiteral(":/windows/bcd/winload.hivex"), hivePath, options, {},
                             {}, &error),
           qPrintable(error));

  QFile hive(hivePath);
  QVERIFY(hive.open(QIODevice::ReadOnly));
  const QByteArray contents = hive.readAll();
  hive.close();
  QCOMPARE(contents.left(4), QByteArray("regf"));
  QVERIFY(contents.size() >= 8192);

  //--- hivexml в hivex 1.3.24 сломан, поэтому проверяем через hivexsh ---
  QProcess list;
  list.start(BcdBuilder::executablePath(), {hivePath});
  QVERIFY(list.waitForStarted(5000));
  list.write("cd \\Description\n"
             "lsval KeyName\n"
             "cd \\Objects\n"
             "ls\n"
             "cd \\Objects\\{11111111-2222-3333-4444-555555555555}\\Elements\\12000004\n"
             "lsval Element\n"
             "cd \\Objects\\{11111111-2222-3333-4444-555555555555}\\Elements\\12000002\n"
             "lsval Element\n"
             "cd \\Objects\\{b2721d73-1db4-4c62-bf78-c548a880142d}\\Elements\\12000004\n"
             "lsval Element\n");
  list.closeWriteChannel();
  QVERIFY(list.waitForFinished(10000));
  QVERIFY2(list.exitStatus() == QProcess::NormalExit && list.exitCode() == 0,
           list.readAllStandardError().constData());
  const QByteArray output = list.readAllStandardOutput();
  QVERIFY2(output.contains("BCD00000000"), output.constData());
  QVERIFY2(output.contains("Windows 11 Pro"), output.constData());
  QVERIFY2(output.contains("\\Windows\\system32\\winload.efi"), output.constData());
  QVERIFY2(output.contains("{b2721d73-1db4-4c62-bf78-c548a880142d}"), output.constData());
  QVERIFY2(output.contains("{7ea2e1ac-2e61-4728-aaa3-896d9d0a9f0e}"), output.constData());
  QVERIFY2(output.contains("Windows Memory Diagnostic"), output.constData());
}

/// Выполняет скрипт hivexsh на hive и возвращает stdout.
/// Локально в тесте: сборка BCD идёт через тот же бинарь, что и в продукте.
static QByteArray runHivexsh(const QString &hivePath, const QString &script)
{
  QProcess process;
  process.start(BcdBuilder::executablePath(), {hivePath});
  if (!process.waitForStarted(5000)) {
    return QByteArray();
  }
  process.write(script.toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(15000)) {
    process.kill();
    return QByteArray();
  }
  return process.readAllStandardOutput();
}

/// Выполняет записывающий скрипт hivexsh на hive. Нужен, чтобы имитировать
/// «испорченный» шаблон BCD (ссылки на чужие GUID) и патч без commit.
static bool runHivexshWrite(const QString &hivePath, const QString &script)
{
  const QString scriptPath = hivePath + QStringLiteral(".write.hivex");
  QFile scriptFile(scriptPath);
  if (!scriptFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    qWarning() << "runHivexshWrite: cannot write" << scriptPath;
    return false;
  }
  scriptFile.write(script.toUtf8());
  scriptFile.close();

  QProcess process;
  process.start(BcdBuilder::executablePath(), {QStringLiteral("-w"), hivePath, QStringLiteral("-f"),
                                               scriptPath});
  bool ok = process.waitForStarted(5000) && process.waitForFinished(15000)
      && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
  if (!ok) {
    qWarning() << "runHivexshWrite failed:" << process.errorString()
               << process.readAllStandardError() << process.readAllStandardOutput();
  }
  QFile::remove(scriptPath);
  return ok;
}

static QString bootManagerReference()
{
  return QString::fromLatin1(BcdBuilder::kTemplateBootManagerGuid);
}

static QString loaderReference()
{
  return QString::fromLatin1(BcdBuilder::kTemplateLoaderGuid);
}

static QString resumeReference()
{
  return QString::fromLatin1(BcdBuilder::kTemplateResumeGuid);
}

/// Копия BCD-RUFUS, в которой ссылки WBM/загрузчика указывают на чужие GUID.
/// Так выглядел BCD после бага: объекты шаблона на месте, а ссылки — от
/// случайного QUuid (или от чужой машины), то есть заведомо висячие.
static bool makeStaleReferenceTemplate(const QString &targetPath)
{
  QFile::remove(targetPath);
  if (!QFile::copy(QStringLiteral(":/windows/bcd/BCD-RUFUS"), targetPath)) {
    return false;
  }
  //--- QFile::copy переносит права ресурса (read-only): hivexsh -w не сможет
  //    его открыть ---
  if (!QFile::setPermissions(targetPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                             | QFileDevice::ReadGroup | QFileDevice::ReadOther)) {
    return false;
  }
  const QString staleLoader = QStringLiteral("{11111111-2222-3333-4444-555555555555}");
  const QString staleResume = QStringLiteral("{aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee}");
  const QString script =
      QStringLiteral("cd \\Objects\\{%1}\\Elements\\23000003\n"
                     "setval 1\n"
                     "Element\n"
                     "string:%3\n"
                     "cd \\Objects\\{%1}\\Elements\\23000006\n"
                     "setval 1\n"
                     "Element\n"
                     "string:%4\n"
                     "cd \\Objects\\{%2}\\Elements\\23000003\n"
                     "setval 1\n"
                     "Element\n"
                     "string:%4\n"
                     "commit\n"
                     "unload\n")
          .arg(bootManagerReference(), loaderReference(), staleLoader, staleResume);
  return runHivexshWrite(targetPath, script);
}

void TstWtg::bcdRufusPatchWritesOsdevice()
{
  //--- Шаблон BCD-RUFUS собран bcdboot на чужой машине: все device-элементы
  //    указывают на её разделы. Патч обязан переписать их на целевые, иначе
  //    winload.efi ищет \Windows\System32\config\SYSTEM не там и падает с
  //    пустым синим экраном ещё до инициализации UI ошибок. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: патч BCD-RUFUS не проверяется");
  }

  BcdBuilder::Options options;
  //--- GUID объектов — из шаблона BCD-RUFUS: скрипт патча переписывает только
  //    ссылки, поэтому случайные GUID оставили бы WBM без загрузчика. ---
  options.loaderGuid = QString::fromLatin1(BcdBuilder::kTemplateLoaderGuid);
  options.resumeGuid = QString::fromLatin1(BcdBuilder::kTemplateResumeGuid);
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");
  options.locale = QStringLiteral("ru-RU");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD-rufus"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY2(BcdBuilder::build(QStringLiteral(":/windows/bcd/BCD-RUFUS"),
                             QStringLiteral(":/windows/bcd/winload-patch-rufus.hivex"), hivePath,
                             options, {}, {}, &error),
           qPrintable(error));

  const QByteArray windowsElement =
      BcdBuilder::deviceElement(options.windowsPartitionGuid, options.diskGuid);
  const QByteArray espElement =
      BcdBuilder::deviceElement(options.espPartitionGuid, options.diskGuid);
  QVERIFY(!windowsElement.isEmpty());
  QVERIFY(!espElement.isEmpty());

  //--- GUID объектов берётся из шаблона BCD-RUFUS (как и у bcdboot): %LOADER_GUID%
  //    подставляется только в ссылки, поэтому объект остаётся шаблонным. ---
  const QString loaderObject = QStringLiteral("{f6839bc7-d455-11f1-a52b-e884a56b72d0}");

  //--- 21000001 — osdevice загрузчика: должен быть device-элементом целевого
  //    раздела, а не строкой и не разделом из чужого BCD ---
  const QByteArray osdevice = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\%1\\Elements\\21000001\nlsval Element\n")
                    .arg(loaderObject));
  QVERIFY2(osdevice.contains(windowsElement), osdevice.toHex().constData());

  //--- 22000002 — systemroot, именно строка \Windows ---
  const QByteArray systemroot = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\%1\\Elements\\22000002\nlsval Element\n")
                    .arg(loaderObject));
  QVERIFY2(systemroot.contains("\\Windows"), systemroot.constData());

  //--- 11000001 загрузчика и загрузчика WBM: device целевых разделов ---
  const QByteArray loaderDevice = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\%1\\Elements\\11000001\nlsval Element\n")
                    .arg(loaderObject));
  QVERIFY2(loaderDevice.contains(windowsElement), loaderDevice.toHex().constData());

  const QByteArray managerDevice = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}"
                               "\\Elements\\11000001\nlsval Element\n"));
  QVERIFY2(managerDevice.contains(espElement), managerDevice.toHex().constData());

  //--- Длина device-элементов: Windows принимает только эталонные 88 байт.
  //    92-байтовый элемент (раскладка BCD-SYS) давал пустой синий экран. ---
  struct LengthCheck {
    QString object;
    QString element;
  };
  for (const LengthCheck &check :
       {LengthCheck{loaderObject, QStringLiteral("11000001")},
        LengthCheck{loaderObject, QStringLiteral("21000001")},
        LengthCheck{QStringLiteral("{9dea862c-5cdd-4e70-acc1-f32b344d4795}"),
                    QStringLiteral("11000001")}}) {
    QByteArray data;
    int type = 0;
    QString readError;
    QVERIFY2(BcdBuilder::hiveElementValue(hivePath, check.object, check.element, &data, &type,
                                          &readError),
             qPrintable(readError));
    QCOMPARE(type, 3);
    QCOMPARE(data.size(), BcdBuilder::kDeviceElementSize);
  }

  //--- Ссылки WBM и загрузчика обязаны указывать на существующие объекты:
  //    висячая ссылка = bootmgr не находит загрузчик и падает до winload
  //    (пустой синий экран без кода). Случайные GUID это ломали. ---
  const QString templateLoader =
      QStringLiteral("{f6839bc7-d455-11f1-a52b-e884a56b72d0}");
  const QString templateResume =
      QStringLiteral("{f6839bc6-d455-11f1-a52b-e884a56b72d0}");
  const QByteArray managerDefault = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}"
                               "\\Elements\\23000003\nlsval Element\n"));
  QVERIFY2(managerDefault.contains(templateLoader.toUtf8()), managerDefault.constData());
  const QByteArray managerResume = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}"
                               "\\Elements\\23000006\nlsval Element\n"));
  QVERIFY2(managerResume.contains(templateResume.toUtf8()), managerResume.constData());
  const QByteArray loaderResume = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\%1\\Elements\\23000003\nlsval Element\n")
                    .arg(loaderObject));
  QVERIFY2(loaderResume.contains(templateResume.toUtf8()), loaderResume.constData());
  QString objectError;
  QVERIFY2(BcdBuilder::hiveContainsObject(
               hivePath, QString::fromLatin1(BcdBuilder::kTemplateLoaderGuid), &objectError),
           qPrintable(objectError));
  QVERIFY2(BcdBuilder::hiveContainsObject(
               hivePath, QString::fromLatin1(BcdBuilder::kTemplateResumeGuid), &objectError),
           qPrintable(objectError));

  //--- Ни один device-элемент не должен остаться от чужого носителя.
  //    Это же ловит регресс «забыли commit»: без него hivexsh молча ничего
  //    не пишет, и в файле остаются шаблонные GUID'ы. ---
  QFile hive(hivePath);
  QVERIFY(hive.open(QIODevice::ReadOnly));
  const QByteArray contents = hive.readAll();
  hive.close();
  QVERIFY(!contents.contains(guid(QStringLiteral("bc3a85ea-ffd9-744e-95f2-f82c21da1cdd"))));
  QVERIFY(!contents.contains(guid(QStringLiteral("29203a5a-005a-c243-9529-86fc1e9b3778"))));
  QVERIFY(!contents.contains(guid(QStringLiteral("d8002233-f2ca-df45-b237-31410cbbc55b"))));

  //--- Локаль загрузчика берётся из настроек, а не из шаблона ---
  const QByteArray locale = runHivexsh(
      hivePath, QStringLiteral("cd \\Objects\\%1\\Elements\\12000005\nlsval Element\n")
                    .arg(loaderObject));
  QVERIFY2(locale.contains("ru-RU"), locale.constData());
}

void TstWtg::bcdBuildFixesCorruptedReferences()
{
  //--- Регресс §9.40: ссылки WBM/загрузчика остались от случайного QUuid,
  //    хотя объекты шаблона на месте. Патч с константами обязан переписать
  //    их, а commit — довести изменения до диска. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: патч BCD-RUFUS не проверяется");
  }

  const QString templatePath = m_temp.filePath(QStringLiteral("BCD-stale"));
  QVERIFY2(makeStaleReferenceTemplate(templatePath), "не удалось подготовить испорченный шаблон");

  //--- До сборки ссылки действительно чужие (иначе тест ничего не проверяет) ---
  QByteArray before;
  int beforeType = 0;
  QString readError;
  QVERIFY2(BcdBuilder::hiveElementValue(templatePath, bootManagerReference(),
                                        QStringLiteral("23000003"), &before, &beforeType,
                                        &readError),
           qPrintable(readError));
  QCOMPARE(beforeType, 1);
  QCOMPARE(QString::fromLatin1(before),
           QStringLiteral("{11111111-2222-3333-4444-555555555555}"));

  BcdBuilder::Options options;
  options.loaderGuid = loaderReference();
  options.resumeGuid = resumeReference();
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");
  options.locale = QStringLiteral("en-US");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD-stale-fixed"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY2(BcdBuilder::build(templatePath,
                             QStringLiteral(":/windows/bcd/winload-patch-rufus.hivex"),
                             hivePath, options, {}, {}, &error),
           qPrintable(error));

  //--- Ссылки WBM и загрузчика точно совпадают с объектами ---
  const QList<QPair<QString, QString>> references{
      {bootManagerReference(), QStringLiteral("23000003")},
      {bootManagerReference(), QStringLiteral("23000006")},
      {loaderReference(), QStringLiteral("23000003")}};
  const QStringList expected{QStringLiteral("{%1}").arg(loaderReference()),
                             QStringLiteral("{%1}").arg(resumeReference()),
                             QStringLiteral("{%1}").arg(resumeReference())};
  for (int i = 0; i < references.size(); ++i) {
    QByteArray value;
    int type = 0;
    QVERIFY2(BcdBuilder::hiveElementValue(hivePath, references.at(i).first,
                                          references.at(i).second, &value, &type, &error),
             qPrintable(error));
    QCOMPARE(type, 1);
    QCOMPARE(QString::fromLatin1(value), expected.at(i));
  }

  //--- 24000001 — REG_MULTI_SZ, а не строка: bootmgr читает порядок загрузки
  //    именно оттуда. Сверяем байты, а не «похожесть». ---
  QByteArray order;
  int orderType = 0;
  QVERIFY2(BcdBuilder::hiveElementValue(hivePath, bootManagerReference(),
                                        QStringLiteral("24000001"), &order, &orderType, &error),
           qPrintable(error));
  QCOMPARE(orderType, 7);
  const QByteArray expectedOrder = BcdBuilder::displayOrder(options.loaderGuid);
  QVERIFY(!expectedOrder.isEmpty());
  QCOMPARE(order, expectedOrder);

  QVERIFY2(BcdBuilder::verifyBootReferences(hivePath, options, &error), qPrintable(error));
}

void TstWtg::bcdBuildRejectsStaleReferences()
{
  //--- Самый опасный класс ошибки: объекты есть (проверка hiveContainsObject
  //    проходит), а ссылки 23000003/23000006 ведут в никуда. Такой BCD
  //    грузится до bootmgr и даёт пустой синий экран без кода. Сборка обязана
  //    отклонить его, а не записать на носитель. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: проверка ссылок не выполняется");
  }

  const QString templatePath = m_temp.filePath(QStringLiteral("BCD-stale-reject"));
  QVERIFY2(makeStaleReferenceTemplate(templatePath), "не удалось подготовить испорченный шаблон");

  //--- Патч, который «забыл» про ссылки: объекты шаблона остаются, но
  //    значения 23000003/23000006 не перезаписываются ---
  const QString scriptPath = m_temp.filePath(QStringLiteral("patch-no-references.hivex"));
  QFile script(scriptPath);
  QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Truncate));
  script.write("#--- патч без переписывания ссылок ---\n"
               "cd \\Description\n"
               "setval 1\n"
               "KeyName\n"
               "string:BCD00000001\n"
               "commit\n"
               "unload\n");
  script.close();

  BcdBuilder::Options options;
  options.loaderGuid = loaderReference();
  options.resumeGuid = resumeReference();
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD-stale-rejected"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY(!BcdBuilder::build(templatePath, scriptPath, hivePath, options, {}, {}, &error));
  QVERIFY2(error.contains(QStringLiteral("inconsistent")), qPrintable(error));
  QVERIFY(!QFileInfo::exists(hivePath));
}

void TstWtg::bcdBuildRejectsMissingCommit()
{
  //--- Без commit hivexsh с ключом -w молча ничего не пишет и возвращает 0.
  //    Проверка содержимого элементов обязана это поймать; раньше сборка
  //    «успешно» отдавала шаблонный BCD. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: проверка commit не выполняется");
  }

  const QString templatePath = m_temp.filePath(QStringLiteral("BCD-no-commit"));
  QVERIFY2(makeStaleReferenceTemplate(templatePath), "не удалось подготовить испорченный шаблон");

  const QString scriptPath = m_temp.filePath(QStringLiteral("patch-no-commit.hivex"));
  QFile script(scriptPath);
  QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Truncate));
  script.write("cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}\\Elements\\23000003\n"
               "setval 1\n"
               "Element\n"
               "string:{%LOADER_GUID%}\n"
               "cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}\\Elements\\23000006\n"
               "setval 1\n"
               "Element\n"
               "string:{%RESUME_GUID%}\n"
               "cd \\Objects\\{f6839bc7-d455-11f1-a52b-e884a56b72d0}\\Elements\\23000003\n"
               "setval 1\n"
               "Element\n"
               "string:{%RESUME_GUID%}\n"
               "cd \\Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}\\Elements\\24000001\n"
               "setval 1\n"
               "Element\n"
               "hex:7:%DISPLAY_ORDER%\n");
  script.close();

  BcdBuilder::Options options;
  options.loaderGuid = loaderReference();
  options.resumeGuid = resumeReference();
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD-no-commit-rejected"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY(!BcdBuilder::build(templatePath, scriptPath, hivePath, options, {}, {}, &error));
  QVERIFY2(error.contains(QStringLiteral("inconsistent")), qPrintable(error));
  QVERIFY(!QFileInfo::exists(hivePath));
}

void TstWtg::bcdBuildRejectsDanglingGuid()
{
  //--- Регресс: в шаблоне BCD-RUFUS объекты загрузчика и resume имеют
  //    фиксированные GUID, а скрипт патча переписывает только ссылки. Если
  //    подставить случайные GUID, WBM сошлётся на несуществующие объекты и
  //    bootmgr.efi упадёт до winload.efi. Сборка обязана это отклонить, а не
  //    отдать заведомо незагружаемый BCD. ---
  if (!BcdBuilder::isAvailable()) {
    QSKIP("hivexsh не установлен: проверка висячих ссылок не выполняется");
  }

  BcdBuilder::Options options;
  options.loaderGuid = QStringLiteral("11111111-2222-3333-4444-555555555555");
  options.resumeGuid = QStringLiteral("aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee");
  options.diskGuid = guid(QStringLiteral("00112233-4455-6677-8899-aabbccddeeff"));
  options.espPartitionGuid = guid(QStringLiteral("11112222-3333-4444-5555-666677778888"));
  options.windowsPartitionGuid = guid(QStringLiteral("9999aaaa-bbbb-cccc-dddd-eeeeffff0000"));
  options.productName = QStringLiteral("Windows 11 Pro");

  const QString hivePath = m_temp.filePath(QStringLiteral("BCD-dangling"));
  QFile::remove(hivePath);
  QString error;
  QVERIFY(!BcdBuilder::build(QStringLiteral(":/windows/bcd/BCD-RUFUS"),
                             QStringLiteral(":/windows/bcd/winload-patch-rufus.hivex"), hivePath,
                             options, {}, {}, &error));
  QVERIFY2(error.contains(QStringLiteral("missing")), qPrintable(error));
  QVERIFY(!QFileInfo::exists(hivePath));
}

void TstWtg::bootLocaleSelection()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString efi = root.filePath(QStringLiteral("Windows/Boot/EFI"));
  QVERIFY(QDir().mkpath(efi + QStringLiteral("/en-US")));

  WimImageInfo image;
  image.defaultLanguage = QStringLiteral("ru-RU");
  image.languages = {QStringLiteral("ru-RU"), QStringLiteral("en-US")};

  //--- Каталог MUI есть только под второй язык образа — берём его:
  //    winload грузит ресурсы по этой локали ---
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(root.path(), image), QStringLiteral("en-US"));

  //--- Появился каталог под основной язык — приоритет у него ---
  QVERIFY(QDir().mkpath(efi + QStringLiteral("/ru-RU")));
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(root.path(), image), QStringLiteral("ru-RU"));

  //--- Основной язык не подходит, второй — подходит ---
  WimImageInfo second;
  second.defaultLanguage = QStringLiteral("de-DE");
  second.languages = {QStringLiteral("de-DE"), QStringLiteral("en-US")};
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(root.path(), second), QStringLiteral("en-US"));

  //--- Не-ASCII локаль hivexsh записать не сможет — откат на en-US ---
  WimImageInfo nonAscii;
  nonAscii.defaultLanguage = QStringLiteral("ru_RU.UTF-8");
  nonAscii.languages = {QStringLiteral("ru_RU.UTF-8")};
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(root.path(), nonAscii), QStringLiteral("en-US"));

  //--- Пустой образ и отсутствующий каталог: безопасный en-US ---
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(root.path(), WimImageInfo()), QStringLiteral("en-US"));
  QCOMPARE(WindowsToGoWriter::bootLocaleFor(QString(), image), QStringLiteral("ru-RU"));
}

void TstWtg::sysprepUnattendDisablesWinRe()
{
  const QString xml = WindowsToGoWriter::sysprepUnattendXml();
  QVERIFY(!xml.isEmpty());

  //--- Разбираем как XML: setup.exe не примет синтаксически битый ответный файл ---
  QXmlStreamReader reader(xml);
  QString pass;
  QStringList architectures;
  int uninstallCount = 0;
  bool insideRecoveryAgent = false;
  while (!reader.atEnd()) {
    reader.readNext();
    if (!reader.isStartElement()) {
      continue;
    }
    const QString element = reader.name().toString();
    if (element == QLatin1String("settings")) {
      pass = reader.attributes().value(QStringLiteral("pass")).toString();
    } else if (element == QLatin1String("component")) {
      insideRecoveryAgent =
          reader.attributes().value(QStringLiteral("name"))
          == QLatin1String("Microsoft-Windows-WinRE-RecoveryAgent");
      if (insideRecoveryAgent) {
        architectures << reader.attributes()
                             .value(QStringLiteral("processorArchitecture"))
                             .toString();
      }
    } else if (element == QLatin1String("UninstallWindowsRE") && insideRecoveryAgent) {
      ++uninstallCount;
      //--- Именно true: false оставил бы попытку развернуть WinRE на съёмный
      //    носитель без раздела восстановления (падение setup.exe в oobeSystem) ---
      QCOMPARE(reader.readElementText(), QStringLiteral("true"));
    }
  }
  QVERIFY2(!reader.hasError(), qPrintable(reader.errorString()));

  QCOMPARE(pass, QStringLiteral("oobeSystem"));
  QCOMPARE(uninstallCount, 2);
  QVERIFY(architectures.contains(QStringLiteral("x86")));
  QVERIFY(architectures.contains(QStringLiteral("amd64")));

  //--- hivexsh и setup.exe читают файл как 7-bit ASCII; ничего лишнего не пишем ---
  QCOMPARE(xml.toLatin1().size(), xml.size());
}

void TstWtg::sysprepUnattendBypassesOobeAccount()
{
  //--- Обход создания учётной записи, как в ISO-режиме: без него Windows 10
  //    на съёмном носителе падает с OOBESETTINGS после создания пользователя ---
  UnattendOptions options;
  options.bypassOnlineAccount = true;
  options.localUsername = QStringLiteral("User");
  options.localPassword = QStringLiteral("p&ss<1");
  options.disableTelemetry = true;

  const QString xml = WindowsToGoWriter::sysprepUnattendXml(options);
  QVERIFY(!xml.isEmpty());

  QXmlStreamReader reader(xml);
  QStringList path;
  QString pass;
  QString shellSetupArchitecture;
  QString accountName;
  QString accountDisplayName;
  QString accountGroup;
  QString passwordValue;
  QString plainText;
  QString localAccountAction;
  int shellSetupCount = 0;
  int localAccountCount = 0;
  int uninstallCount = 0;
  bool hideOnline = false;
  bool hideWireless = false;
  bool protectYourPc = false;

  while (!reader.atEnd()) {
    const QXmlStreamReader::TokenType token = reader.readNext();
    if (token == QXmlStreamReader::EndElement) {
      path.removeLast();
      continue;
    }
    if (token != QXmlStreamReader::StartElement) {
      continue;
    }

    path << reader.name().toString();
    const QString current = path.join(QLatin1Char('/'));

    if (current == QLatin1String("unattend")) {
      //--- Пространство wcm нужно для wcm:action у LocalAccount ---
      QVERIFY(xml.contains(QStringLiteral("xmlns:wcm=\"http://schemas.microsoft.com/WMIConfig/2002/State\"")));
    } else if (current == QLatin1String("unattend/settings")) {
      pass = reader.attributes().value(QStringLiteral("pass")).toString();
    } else if (current == QLatin1String("unattend/settings/component")) {
      const QString name =
          reader.attributes().value(QStringLiteral("name")).toString();
      if (name == QLatin1String("Microsoft-Windows-Shell-Setup")) {
        ++shellSetupCount;
        shellSetupArchitecture =
            reader.attributes().value(QStringLiteral("processorArchitecture")).toString();
      }
    } else if (current == QLatin1String(
                   "unattend/settings/component/UninstallWindowsRE")) {
      ++uninstallCount;
      QCOMPARE(reader.readElementText(), QStringLiteral("true"));
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount")) {
      ++localAccountCount;
      localAccountAction =
          reader.attributes().value(QStringLiteral("wcm:action")).toString();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount/Name")) {
      accountName = reader.readElementText();
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount/DisplayName")) {
      accountDisplayName = reader.readElementText();
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount/Group")) {
      accountGroup = reader.readElementText();
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount/Password/Value")) {
      //--- Значение из диалога должно пережить XML-экранирование без потерь ---
      passwordValue = reader.readElementText();
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/UserAccounts/LocalAccounts/LocalAccount/Password/PlainText")) {
      plainText = reader.readElementText();
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/OOBE/HideOnlineAccountScreens")) {
      hideOnline = reader.readElementText() == QLatin1String("true");
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/OOBE/HideWirelessSetupInOOBE")) {
      hideWireless = reader.readElementText() == QLatin1String("true");
      path.removeLast();
    } else if (current == QLatin1String(
                   "unattend/settings/component/OOBE/ProtectYourPC")) {
      protectYourPc = reader.readElementText() == QLatin1String("3");
      path.removeLast();
    }
  }
  QVERIFY2(!reader.hasError(), qPrintable(reader.errorString()));

  QCOMPARE(pass, QStringLiteral("oobeSystem"));
  QCOMPARE(shellSetupCount, 1);
  QCOMPARE(shellSetupArchitecture, QStringLiteral("amd64"));
  QCOMPARE(localAccountCount, 1);
  QCOMPARE(localAccountAction, QStringLiteral("add"));
  QCOMPARE(accountName, options.localUsername);
  QCOMPARE(accountDisplayName, options.localUsername);
  QCOMPARE(accountGroup, QStringLiteral("Administrators"));
  QCOMPARE(passwordValue, options.localPassword);
  QCOMPARE(plainText, QStringLiteral("true"));
  QVERIFY(hideOnline);
  QVERIFY(hideWireless);
  QVERIFY(protectYourPc);
  //--- WinRE-компонент никуда не делся: он лечит падение 0x8007001F ---
  QCOMPARE(uninstallCount, 2);

  //--- Без обхода учётной записи ответный файл остаётся прежним (только WinRE) ---
  const QString plainXml = WindowsToGoWriter::sysprepUnattendXml();
  QVERIFY(!plainXml.contains(QStringLiteral("LocalAccounts")));
  QVERIFY(!plainXml.contains(QStringLiteral("Shell-Setup")));
  QVERIFY(plainXml.contains(QStringLiteral("UninstallWindowsRE")));

  //--- setup.exe читает файл как 7-bit ASCII ---
  QCOMPARE(xml.toLatin1().size(), xml.size());
}

void TstWtg::formatClusterForWtg()
{
  //--- Кластер не меньше 4 КиБ: 4 КиБ — минимум для 4Kn и 76800 кластеров
  //    на 300-МиБ ESP (FAT32 требует >= 65525). Для NTFS это ещё и кластер
  //    по умолчанию у mkntfs: с 1 КиБ wimlib пишет образ в разы медленнее. ---
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(0), 4096u);
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(512), 4096u);
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(1024), 4096u);
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(2048), 4096u);
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(4096), 4096u);
  QCOMPARE(WindowsToGoWriter::clusterSizeFor(8192), 8192u);
}

void TstWtg::fat32EspClusterBudget()
{
  QVERIFY(WindowsToGoWriter::fat32HasEnoughClusters(WindowsToGoWriter::kEspBytes, 4096));
  QVERIFY(!WindowsToGoWriter::fat32HasEnoughClusters(WindowsToGoWriter::kEspBytes, 8192));
  QVERIFY(!WindowsToGoWriter::fat32HasEnoughClusters(255ull * 1024 * 1024, 4096));
  QVERIFY(WindowsToGoWriter::fat32HasEnoughClusters(256ull * 1024 * 1024, 4096));
  QVERIFY(!WindowsToGoWriter::fat32HasEnoughClusters(1024 * 1024, 0));
}

void TstWtg::planLayoutForLargeDevice()
{
  const WtgLayout layout = WindowsToGoWriter::planLayout(64 * kGiB, 10 * kGiB);
  QVERIFY2(layout.ok(), qPrintable(layout.warnings.join(QStringLiteral("; "))));
  QCOMPARE(layout.partitions.size(), 2);
  QVERIFY(layout.diskGuid.size() == 16);

  const WtgPartition *esp = layout.esp();
  const WtgPartition *windows = layout.windows();
  QVERIFY(esp != nullptr);
  QVERIFY(windows != nullptr);

  QCOMPARE(esp->sizeBytes, WindowsToGoWriter::kEspBytes);
  QCOMPARE(esp->firstLba, quint64(2048));
  //--- Руководствуясь советом Rufus: ESP без метки ---
  QCOMPARE(esp->label, QString());
  QCOMPARE(esp->kind, FileSystemKind::Fat32);
  QVERIFY(esp->uniqueGuid.size() == 16);

  QCOMPARE(windows->kind, FileSystemKind::Ntfs);
  QCOMPARE(windows->label, QStringLiteral("Windows"));
  QVERIFY(windows->uniqueGuid.size() == 16);
  QVERIFY(windows->firstLba >= esp->firstLba + esp->sectors);
  QCOMPARE(windows->firstLba % 2048, quint64(0));
  QCOMPARE(windows->firstLba + windows->sectors - 1,
           GptLayout::lastUsableLba(layout.diskSectors));
  QVERIFY(windows->sizeBytes >= 10 * kGiB + WindowsToGoWriter::kWindowsReserveBytes);
  QVERIFY(layout.describe().contains(QStringLiteral("GPT")));

  //--- Минимальный носитель и ESS: план помещается целиком ---
  const WtgLayout minimal = WindowsToGoWriter::planLayout(32 * kGiB, 1 * kGiB);
  QVERIFY2(minimal.ok(), qPrintable(minimal.warnings.join(QStringLiteral("; "))));
}

void TstWtg::planLayoutRejectsSmallDevice()
{
  const WtgLayout layout = WindowsToGoWriter::planLayout(16 * kGiB, 1 * kGiB);
  QVERIFY(!layout.ok());
  QVERIFY(!layout.warnings.isEmpty());
  const QString warning = layout.warnings.join(QStringLiteral(" "));
  QVERIFY2(warning.contains(QStringLiteral("at least")), qPrintable(warning));
}

void TstWtg::planLayoutRejectsContent()
{
  const WtgLayout tooLarge = WindowsToGoWriter::planLayout(64 * kGiB, 64 * kGiB);
  QVERIFY(!tooLarge.ok());
  QVERIFY(!tooLarge.warnings.isEmpty());

  const WtgLayout unknown = WindowsToGoWriter::planLayout(64 * kGiB, 0);
  QVERIFY(!unknown.ok());
  QVERIFY(!unknown.warnings.isEmpty());
}

void TstWtg::planGptRoundTrip()
{
  const WtgLayout layout = WindowsToGoWriter::planLayout(64 * kGiB, 10 * kGiB);
  QVERIFY2(layout.ok(), qPrintable(layout.warnings.join(QStringLiteral("; "))));

  const QVector<GptPartition> entries = gptEntries(layout);
  const QByteArray primary = PartitionTable::buildGpt(entries, layout.diskSectors,
                                                      layout.diskGuid);
  const QByteArray backup = PartitionTable::buildGptBackup(entries, layout.diskSectors,
                                                           layout.diskGuid);
  QVERIFY(!primary.isEmpty());
  QVERIFY(!backup.isEmpty());

  quint64 sectors = 0;
  QVector<GptPartition> parsed;
  QString error;
  QVERIFY2(PartitionTable::parseGpt(primary, &sectors, &parsed, &error), qPrintable(error));
  QCOMPARE(sectors, layout.diskSectors);
  QCOMPARE(parsed.size(), 2);
  QCOMPARE(parsed.at(0).typeGuid, PartitionTable::espGuid());
  QCOMPARE(parsed.at(1).typeGuid, PartitionTable::basicDataGuid());
  QCOMPARE(parsed.at(0).uniqueGuid, layout.esp()->uniqueGuid);
  QCOMPARE(parsed.at(1).uniqueGuid, layout.windows()->uniqueGuid);
  QCOMPARE(parsed.at(1).firstLba, layout.windows()->firstLba);
  QCOMPARE(parsed.at(1).sectors(), layout.windows()->sectors);

  QVector<GptPartition> backupParts;
  QVERIFY2(PartitionTable::parseGptBackup(backup, layout.diskSectors, &backupParts, &error),
           qPrintable(error));
  QCOMPARE(backupParts.size(), 2);
  QCOMPARE(backupParts.at(1).uniqueGuid, layout.windows()->uniqueGuid);
}

void TstWtg::buildApplyCommand()
{
  QStringList arguments;
  QString error;
  QVERIFY2(WimTool::buildApplyCommand(QStringLiteral("/tmp/install.wim"), 3,
                                      QStringLiteral("/dev/sdz2"), &arguments, &error),
           qPrintable(error));
  QCOMPARE(arguments,
           (QStringList{QStringLiteral("apply"), QStringLiteral("/tmp/install.wim"),
                        QStringLiteral("3"), QStringLiteral("/dev/sdz2")}));

  arguments.clear();
  error.clear();
  QVERIFY(!WimTool::buildApplyCommand(QString(), 1, QStringLiteral("/dev/sdz2"), &arguments,
                                      &error));
  QVERIFY(!error.isEmpty());

  error.clear();
  QVERIFY(!WimTool::buildApplyCommand(QStringLiteral("/tmp/install.wim"), 0,
                                      QStringLiteral("/dev/sdz2"), &arguments, &error));
  QVERIFY(!error.isEmpty());
}

QString TstWtg::makeIso(const QString &name)
{
  IsoImageBuilder::Options options;
  options.files = {QStringLiteral("sources/install.wim"),
                   QStringLiteral("sources/boot.wim")};
  QByteArray payload(5000, '\0');
  for (qsizetype i = 0; i < payload.size(); ++i) {
    payload[i] = char('a' + (i % 26));
  }
  options.fileContents.insert(QStringLiteral("sources/install.wim"), payload);

  const QString path = m_temp.filePath(name);
  if (!IsoImageBuilder::write(path, options)) {
    return QString();
  }
  return path;
}

void TstWtg::stagedWimTrust()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("install.wim"));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(QByteArray(1024, 'x')), qint64(1024));
  file.close();

  const QByteArray previous = qgetenv("PKEXEC_UID");
  const QByteArray self = QByteArray::number(static_cast<uint>(::geteuid()));
  qputenv("PKEXEC_UID", self);

  QVERIFY(WindowsToGoWriter::isTrustedStagedWim(path, 1024));
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(path, 1023));
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(path, 0));
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(QString(), 1024));
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(dir.path(), 1024));

  qputenv("PKEXEC_UID", QByteArray::number(static_cast<uint>(::geteuid()) + 1));
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(path, 1024));

  qunsetenv("PKEXEC_UID");
  QVERIFY(!WindowsToGoWriter::isTrustedStagedWim(path, 1024));

  if (previous.isEmpty()) {
    qunsetenv("PKEXEC_UID");
  } else {
    qputenv("PKEXEC_UID", previous);
  }
}

void TstWtg::extractSingleFile()
{
  const QString iso = makeIso(QStringLiteral("single.iso"));
  QVERIFY(!iso.isEmpty());

  QByteArray expected(5000, '\0');
  for (qsizetype i = 0; i < expected.size(); ++i) {
    expected[i] = char('a' + (i % 26));
  }

  const QString destination = m_temp.filePath(QStringLiteral("single-out"));
  const IsoExtractor::Result result =
      IsoExtractor::extractSingleFile(iso, QStringLiteral("sources/install.wim"), destination);
  QVERIFY2(result.ok, qPrintable(result.error));
  QCOMPARE(result.files, 1);
  QCOMPARE(result.bytes, quint64(expected.size()));

  QFile extracted(destination + QStringLiteral("/sources/install.wim"));
  QVERIFY(extracted.open(QIODevice::ReadOnly));
  QCOMPARE(extracted.readAll(), expected);
}

void TstWtg::extractSingleFileRejectsUnsafePath()
{
  const QString iso = makeIso(QStringLiteral("unsafe.iso"));
  QVERIFY(!iso.isEmpty());

  const QString destination = m_temp.filePath(QStringLiteral("unsafe-out"));
  const IsoExtractor::Result result =
      IsoExtractor::extractSingleFile(iso, QStringLiteral("../escape.bin"), destination);
  QVERIFY(!result.ok);
  QVERIFY(!result.error.isEmpty());
  QVERIFY(!QFileInfo::exists(m_temp.filePath(QStringLiteral("escape.bin"))));
}

void TstWtg::extractSingleFileMissingMember()
{
  const QString iso = makeIso(QStringLiteral("missing.iso"));
  QVERIFY(!iso.isEmpty());

  const QString destination = m_temp.filePath(QStringLiteral("missing-out"));
  const IsoExtractor::Result result = IsoExtractor::extractSingleFile(
      iso, QStringLiteral("sources/absent.wim"), destination);
  QVERIFY(!result.ok);
  QVERIFY(!result.error.isEmpty());
}

QTEST_GUILESS_MAIN(TstWtg)
#include "tst_wtg.moc"
