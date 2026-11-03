#include <QtTest>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QXmlStreamWriter>

#include "core/windows/WimTool.h"
#include "core/windows/WindowsApplier.h"

using namespace lufus;

namespace {

/// UTF-16LE с BOM — именно так wimlib отдаёт XML-описание.
/// QString::toUtf16() в Qt 6 удалён, поэтому кодируем сами.
QByteArray toUtf16Bom(const QString &text)
{
  QByteArray result("\xff\xfe", 2);
  const ushort *units = text.utf16();
  for (qsizetype i = 0; i < text.size(); ++i) {
    result.append(char(units[i] & 0xFF));
    result.append(char((units[i] >> 8) & 0xFF));
  }
  return result;
}

/// Куда складываем мусор тестов
QTemporaryDir *g_tempDir = nullptr;

/// Строит синтетический WIM настоящей утилитой: без неё часть тестов пропускается
bool makeWim(const QString &relativePath, const QString &imageName, const QString &description)
{
  const QString root = g_tempDir->filePath(QStringLiteral("src"));
  QDir(root).removeRecursively();
  if (!QDir().mkpath(root + QStringLiteral("/Windows/Panther")) ||
      !QDir().mkpath(root + QStringLiteral("/Windows/System32"))) {
    return false;
  }
  QFile oldFile(root + QStringLiteral("/Windows/Panther/old.txt"));
  if (!oldFile.open(QIODevice::WriteOnly)) {
    return false;
  }
  oldFile.write("original");
  oldFile.close();

  QFile hive(root + QStringLiteral("/Windows/System32/config.stub"));
  if (!hive.open(QIODevice::WriteOnly)) {
    return false;
  }
  hive.write("HIVE");
  hive.close();

  QProcess capture;
  capture.start(WimTool::executablePath(),
                {QStringLiteral("capture"), root, g_tempDir->filePath(relativePath), imageName,
                 description});
  if (!capture.waitForFinished(60000)) {
    capture.kill();
    qWarning("wimlib-imagex capture не завершился за 60 с");
    return false;
  }
  if (capture.exitCode() != 0) {
    //--- Диагностика в вывод теста: без неё падение makeWim() совершенно opaque.
    //    wimlib пишет причину в stderr, но на всякий случай берём и stdout ---
    qWarning().noquote()
        << "capture" << relativePath << QString::fromLocal8Bit(capture.readAllStandardError()).trimmed()
        << QString::fromLocal8Bit(capture.readAllStandardOutput()).trimmed();
    return false;
  }
  return true;
}

/// Прописывает dwBootIndex в заголовке WIM (смещение 0x78, MS-WIM).
/// Через CLI wimlib загрузочный образ не настраивается, поэтому для теста
/// поля руками: без этого проверить «правим грузимый образ» невозможно.
/// Валиден только при image_count ≥ номера — иначе wimlib отбрасывает поле
/// с предупреждением «Ignoring invalid boot index».
bool setBootIndex(const QString &wimPath, quint32 value)
{
  QFile file(wimPath);
  if (!file.open(QIODevice::ReadWrite) || !file.seek(120)) {
    return false;
  }
  const char bytes[4] = {char(value & 0xFF), char((value >> 8) & 0xFF), char(0), char(0)};
  return file.write(bytes, 4) == 4;
}

/// Дописывает в WIM второй образ — чтобы Boot Index = 2 стал валидным
bool appendSecondImage(const QString &wimPath)
{
  const QString root = g_tempDir->filePath(QStringLiteral("src2"));
  QDir(root).removeRecursively();
  if (!QDir().mkpath(root)) {
    return false;
  }
  QFile file(root + QStringLiteral("/second.txt"));
  if (!file.open(QIODevice::WriteOnly)) {
    return false;
  }
  file.write("second");
  file.close();

  QProcess append;
  append.start(WimTool::executablePath(),
               {QStringLiteral("append"), root, wimPath, QStringLiteral("Second image"),
                QStringLiteral("Second image description")});
  if (!append.waitForFinished(60000)) {
    append.kill();
    return false;
  }
  if (append.exitCode() != 0) {
    qWarning().noquote() << "append" << QString::fromLocal8Bit(append.readAllStandardError()).trimmed();
    return false;
  }
  return true;
}

QByteArray wimXml(const QString &imageName, const QString &description)
{
  QString xml;
  QXmlStreamWriter writer(&xml);
  writer.writeStartDocument();
  writer.writeStartElement(QStringLiteral("WIM"));
  writer.writeStartElement(QStringLiteral("IMAGE"));
  writer.writeAttribute(QStringLiteral("INDEX"), QStringLiteral("1"));
  writer.writeTextElement(QStringLiteral("NAME"), imageName);
  writer.writeTextElement(QStringLiteral("DESCRIPTION"), description);
  writer.writeTextElement(QStringLiteral("DISPLAYNAME"), QStringLiteral("Windows 11 Pro"));
  writer.writeTextElement(QStringLiteral("DISPLAYDESCRIPTION"),
                          QStringLiteral("Windows 11 Pro (Russian)"));
  writer.writeTextElement(QStringLiteral("DIRCOUNT"), QStringLiteral("3"));
  writer.writeTextElement(QStringLiteral("FILECOUNT"), QStringLiteral("2"));
  writer.writeTextElement(QStringLiteral("TOTALBYTES"), QStringLiteral("14"));
  writer.writeStartElement(QStringLiteral("LANGUAGES"));
  writer.writeTextElement(QStringLiteral("LANGUAGE"), QStringLiteral("en-US"));
  writer.writeTextElement(QStringLiteral("LANGUAGE"), QStringLiteral("ru-RU"));
  writer.writeTextElement(QStringLiteral("DEFAULT_LANGUAGE"), QStringLiteral("en-US"));
  writer.writeEndElement();
  writer.writeStartElement(QStringLiteral("WINDOWS"));
  writer.writeStartElement(QStringLiteral("VERSION"));
  writer.writeTextElement(QStringLiteral("MAJOR"), QStringLiteral("10"));
  writer.writeTextElement(QStringLiteral("MINOR"), QStringLiteral("0"));
  writer.writeTextElement(QStringLiteral("BUILD"), QStringLiteral("22631"));
  writer.writeEndElement();
  writer.writeEndElement();
  writer.writeEndElement();
  writer.writeEndElement();
  writer.writeEndDocument();
  return toUtf16Bom(xml);
}

}  // namespace

class TestWimTool : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();

  //--- Разбор XML: работает без утилиты ---
  void parsesImageList();
  void parsesRealWorldImageList();
  void parsesEditionIdWithoutDisplayName();
  void parsesLanguagesWithoutDefault();
  void friendlyEditionNames();
  void rejectsMalformedXml();
  void rejectsForeignXml();

  //--- Формирование командного файла: работает без утилиты ---
  void buildsCommandFile();
  void rejectsUnsafePaths();

  //--- Нормализация путей ---
  void normalizesPaths();

  //--- Загрузочный индекс WIM: разбор без утилиты и реальная утилита ---
  void parsesBootIndex();
  void readsBootIndexFromWim();
  void applierTargetsBootImage();

  //--- Реальная работа утилиты ---
  void listsImagesAndFiles();
  void addsFileInPlace();
  void deletesFileInPlace();
  void preservesImageMetadata();
  void reportsMissingWim();
  void reportsCancellation();
};

void TestWimTool::initTestCase()
{
  g_tempDir = new QTemporaryDir();
  QVERIFY(g_tempDir->isValid());
}

void TestWimTool::parsesImageList()
{
  const QList<WimImageInfo> images = WimTool::parseImageList(wimXml("Win", "Desc"));
  QCOMPARE(images.size(), 1);

  const WimImageInfo &info = images.first();
  QCOMPARE(info.index, 1);
  QCOMPARE(info.name, QStringLiteral("Win"));
  QCOMPARE(info.description, QStringLiteral("Desc"));
  QCOMPARE(info.displayName, QStringLiteral("Windows 11 Pro"));
  QCOMPARE(info.displayDescription, QStringLiteral("Windows 11 Pro (Russian)"));
  QCOMPARE(info.dirCount, 3ull);
  QCOMPARE(info.fileCount, 2ull);
  QCOMPARE(info.totalBytes, 14ull);
  QCOMPARE(info.build, 22631);
  QCOMPARE(info.defaultLanguage, QStringLiteral("en-US"));
  QCOMPARE(info.languages, QStringList({QStringLiteral("en-US"), QStringLiteral("ru-RU")}));
  QVERIFY(!info.boot);
}

void TestWimTool::parsesLanguagesWithoutDefault()
{
  //--- DEFAULT_LANGUAGE нет: за язык по умолчанию берём первый из списка ---
  const QString xml = QStringLiteral(
      "<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
      "<WIM>"
      "<IMAGE INDEX=\"1\">"
      "<NAME>Windows 11 Pro</NAME>"
      "<LANGUAGES><LANGUAGE>ru-RU</LANGUAGE><LANGUAGE>en-US</LANGUAGE></LANGUAGES>"
      "<WINDOWS><VERSION><BUILD>26100</BUILD></VERSION></WINDOWS>"
      "</IMAGE>"
      "</WIM>");
  QString error;
  const QList<WimImageInfo> images = WimTool::parseImageList(toUtf16Bom(xml), &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(images.size(), 1);
  QCOMPARE(images.first().defaultLanguage, QStringLiteral("ru-RU"));
  QCOMPARE(images.first().languages.size(), 2);

  //--- Без блока <LANGUAGES> поля пустые, а не мусорные ---
  const QList<WimImageInfo> plain = WimTool::parseImageList(
      toUtf16Bom(QStringLiteral("<WIM><IMAGE INDEX=\"1\"><NAME>X</NAME></IMAGE></WIM>")));
  QCOMPARE(plain.size(), 1);
  QVERIFY(plain.first().defaultLanguage.isEmpty());
  QVERIFY(plain.first().languages.isEmpty());
}

void TestWimTool::parsesRealWorldImageList()
{
  //--- Настоящий install.wim: UTF-16 с BOM, два образа, boot-флаг, пустые поля ---
  const QString xml = QStringLiteral(
      "<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
      "<WIM>"
      "<IMAGE INDEX=\"1\">"
      "<NAME>Windows 11 Home</NAME>"
      "<DESCRIPTION>Install image</DESCRIPTION>"
      "<DISPLAYNAME>Windows 11 Home</DISPLAYNAME>"
      "<DISPLAYDESCRIPTION>Windows 11 Home</DISPLAYDESCRIPTION>"
      "<DIRCOUNT>1234</DIRCOUNT>"
      "<FILECOUNT>56789</FILECOUNT>"
      "<TOTALBYTES>9000000000</TOTALBYTES>"
      "<FLAGS></FLAGS>"
      "<WINDOWS><VERSION><MAJOR>10</MAJOR><MINOR>0</MINOR><BUILD>22631</BUILD>"
      "<SPBUILD>4169</SPBUILD></VERSION></WINDOWS>"
      "</IMAGE>"
      "<IMAGE INDEX=\"2\">"
      "<NAME>Windows 11 Pro</NAME>"
      "<FLAGS>WIMBOOT</FLAGS>"
      "<WINDOWS><VERSION><BUILD>26100</BUILD></VERSION></WINDOWS>"
      "</IMAGE>"
      "</WIM>");
  const QByteArray utf16 = toUtf16Bom(xml);
  QVERIFY(utf16.startsWith("\xff\xfe"));  //--- BOM, как отдаёт wimlib ---

  QString error;
  const QList<WimImageInfo> images = WimTool::parseImageList(utf16, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(images.size(), 2);

  QCOMPARE(images.at(0).index, 1);
  QCOMPARE(images.at(0).displayName, QStringLiteral("Windows 11 Home"));
  QCOMPARE(images.at(0).fileCount, 56789ull);
  QCOMPARE(images.at(0).totalBytes, 9000000000ull);
  QCOMPARE(images.at(0).build, 22631);

  QCOMPARE(images.at(1).index, 2);
  QCOMPARE(images.at(1).name, QStringLiteral("Windows 11 Pro"));
  QCOMPARE(images.at(1).build, 26100);
  QVERIFY(images.at(1).boot);
}

void TestWimTool::parsesEditionIdWithoutDisplayName()
{
  //--- Реальный install.wim 24H2: NAME/DISPLAYNAME пустые, есть только EDITIONID ---
  const QString xml = QStringLiteral(
      "<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
      "<WIM>"
      "<IMAGE INDEX=\"4\">"
      "<NAME></NAME>"
      "<DESCRIPTION></DESCRIPTION>"
      "<WINDOWS>"
      "<EDITIONID>Professional</EDITIONID>"
      "<VERSION><MAJOR>10</MAJOR><MINOR>0</MINOR><BUILD>26100</BUILD></VERSION>"
      "</WINDOWS>"
      "</IMAGE>"
      "</WIM>");
  QString error;
  const QList<WimImageInfo> images = WimTool::parseImageList(toUtf16Bom(xml), &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(images.size(), 1);
  QCOMPARE(images.first().editionId, QStringLiteral("Professional"));
  QCOMPARE(images.first().build, 26100);

  const QString friendly = WimTool::friendlyEditionName(images.first());
  QVERIFY2(friendly.contains(QStringLiteral("Pro")), qPrintable(friendly));
  QVERIFY2(!friendly.startsWith(QStringLiteral("Edition ")), qPrintable(friendly));
}

void TestWimTool::friendlyEditionNames()
{
  WimImageInfo info;
  info.index = 1;
  info.build = 26100;

  info.editionId = QStringLiteral("Core");
  QVERIFY(WimTool::friendlyEditionName(info).contains(QStringLiteral("Home")));
  info.editionId = QStringLiteral("CoreSingleLanguage");
  QVERIFY(WimTool::friendlyEditionName(info).contains(QStringLiteral("Single Language")));
  info.editionId = QStringLiteral("Professional");
  QVERIFY(WimTool::friendlyEditionName(info).contains(QStringLiteral("Pro")));
  info.editionId = QStringLiteral("Education");
  QVERIFY(WimTool::friendlyEditionName(info).contains(QStringLiteral("Education")));
  info.editionId = QStringLiteral("Enterprise");
  QVERIFY(WimTool::friendlyEditionName(info).contains(QStringLiteral("Enterprise")));

  //--- displayName приоритетнее EDITIONID ---
  info.displayName = QStringLiteral("Windows 11 Pro N");
  info.editionId = QStringLiteral("Core");
  QCOMPARE(WimTool::friendlyEditionName(info), QStringLiteral("Windows 11 Pro N"));

  //--- Совсем без метаданных — индекс ---
  WimImageInfo bare;
  bare.index = 7;
  const QString fallback = WimTool::friendlyEditionName(bare);
  QVERIFY2(fallback.contains(QStringLiteral("7")), qPrintable(fallback));
}

void TestWimTool::rejectsMalformedXml()
{
  QString error;
  QVERIFY(WimTool::parseImageList(QByteArray("<WIM><IMAGE"), &error).isEmpty());
  QVERIFY(!error.isEmpty());
}

void TestWimTool::rejectsForeignXml()
{
  QString error;
  QVERIFY(WimTool::parseImageList(QByteArray("<html><body>not a wim</body></html>"), &error).isEmpty());
  QVERIFY2(error.contains(QStringLiteral("WIM")), qPrintable(error));

  error.clear();
  QVERIFY(WimTool::parseImageList(QByteArray("<WIM></WIM>"), &error).isEmpty());
  QVERIFY(!error.isEmpty());
}

void TestWimTool::buildsCommandFile()
{
  const QList<WimUpdate> updates = {
      WimUpdate{WimUpdate::Kind::Add, QStringLiteral("Windows/Panther/autounattend.xml"),
                QStringLiteral("/tmp/new.xml")},
      WimUpdate{WimUpdate::Kind::Delete, QStringLiteral("sources/appraiserres.dll"), QString()},
  };

  QString text;
  QString error;
  QVERIFY2(WimTool::buildCommandFile(updates, &text, &error), qPrintable(error));
  QVERIFY2(error.isEmpty(), qPrintable(error));

  const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  QCOMPARE(lines.size(), 2);
  //--- Порядок аргументов в add: сначала источник на диске, потом путь в WIM ---
  QCOMPARE(lines.at(0), QStringLiteral("add \"/tmp/new.xml\" \"/Windows/Panther/autounattend.xml\""));
  QCOMPARE(lines.at(1), QStringLiteral("delete \"/sources/appraiserres.dll\""));
  QVERIFY(text.endsWith(QLatin1Char('\n')));
}

void TestWimTool::rejectsUnsafePaths()
{
  QString error;

  //--- Путь из недоверенного WIM не должен ломать построчный формат ---
  QVERIFY(!WimTool::buildCommandFile({WimUpdate{WimUpdate::Kind::Delete,
                                                QStringLiteral("/Windows/evil\nadd /a /b"),
                                                QString()}},
                                     nullptr, &error));
  QVERIFY(!error.isEmpty());

  //--- Выход за пределы образа ---
  error.clear();
  QVERIFY(!WimTool::buildCommandFile({WimUpdate{WimUpdate::Kind::Delete,
                                                QStringLiteral("/Windows/../../etc/passwd"),
                                                QString()}},
                                     nullptr, &error));
  QVERIFY(!error.isEmpty());

  //--- Add без источника ---
  error.clear();
  QVERIFY(!WimTool::buildCommandFile({WimUpdate{WimUpdate::Kind::Add, QStringLiteral("/a/b"), QString()}},
                                     nullptr, &error));
  QVERIFY(!error.isEmpty());

  //--- Пустой путь и нормальный путь, наоборот ---
  QVERIFY(!WimTool::isSafeWimPath(QString(), &error));
  error.clear();
  QVERIFY2(WimTool::isSafeWimPath(QStringLiteral("/ok/file.txt"), &error), qPrintable(error));
}

void TestWimTool::normalizesPaths()
{
  QCOMPARE(WimTool::normalizePath(QStringLiteral("Windows/Panther")), QStringLiteral("/Windows/Panther"));
  QCOMPARE(WimTool::normalizePath(QStringLiteral("/Windows/Panther")), QStringLiteral("/Windows/Panther"));
  QCOMPARE(WimTool::normalizePath(QStringLiteral("Windows\\Panther")), QStringLiteral("/Windows/Panther"));
  QCOMPARE(WimTool::normalizePath(QStringLiteral("./Windows//Panther/")), QStringLiteral("/Windows/Panther/"));
}

void TestWimTool::listsImagesAndFiles()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  QVERIFY(makeWim(QStringLiteral("list.wim"), QStringLiteral("Windows 11 Pro"),
                  QStringLiteral("Pro edition")));

  QString error;
  const QList<WimImageInfo> images = WimTool::listImages(g_tempDir->filePath(QStringLiteral("list.wim")),
                                                         &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(images.size(), 1);
  QCOMPARE(images.first().index, 1);
  QCOMPARE(images.first().name, QStringLiteral("Windows 11 Pro"));
  QCOMPARE(images.first().description, QStringLiteral("Pro edition"));
  QVERIFY(images.first().fileCount >= 2);

  const QStringList files = WimTool::listFiles(g_tempDir->filePath(QStringLiteral("list.wim")), 1, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(files.contains(QStringLiteral("/Windows/Panther/old.txt")));
  //--- Корневой элемент в список файлов не попадает ---
  QVERIFY(!files.contains(QStringLiteral("/")));
}

void TestWimTool::addsFileInPlace()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  const QString wim = g_tempDir->filePath(QStringLiteral("add.wim"));
  QVERIFY(makeWim(QStringLiteral("add.wim"), QStringLiteral("Windows 11 Pro"),
                  QStringLiteral("Pro edition")));
  const qint64 sizeBefore = QFileInfo(wim).size();

  const QString payload = g_tempDir->filePath(QStringLiteral("payload.xml"));
  QFile file(payload);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("<unattended/>");
  file.close();

  QString error;
  const QStringList before = WimTool::listFiles(wim, 1, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(!before.contains(QStringLiteral("/Windows/Panther/autounattend.xml")));

  QVERIFY2(WimTool::update(wim, 1,
                           {WimUpdate{WimUpdate::Kind::Add,
                                      QStringLiteral("Windows/Panther/autounattend.xml"), payload}},
                           {}, &error),
           qPrintable(error));

  const QStringList after = WimTool::listFiles(wim, 1, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(after.contains(QStringLiteral("/Windows/Panther/autounattend.xml")));
  QVERIFY(after.contains(QStringLiteral("/Windows/Panther/old.txt")));
  //--- Дописываются только новые блоки, а не переписывается весь образ ---
  QVERIFY(QFileInfo(wim).size() > sizeBefore);

  //--- Содержимое действительно записалось ---
  const QString destDir = g_tempDir->filePath(QStringLiteral("extract-add"));
  QVERIFY2(WimTool::extractPath(wim, 1, QStringLiteral("/Windows/Panther/autounattend.xml"), destDir,
                                &error),
           qPrintable(error));
  const QString extracted = QDir(destDir).absoluteFilePath(QStringLiteral("Windows/Panther/autounattend.xml"));
  QVERIFY2(QFileInfo::exists(extracted), qPrintable(QDir(destDir).entryList().join(QLatin1Char(','))));
  QFile restored(extracted);
  QVERIFY(restored.open(QIODevice::ReadOnly));
  QCOMPARE(restored.readAll(), QByteArray("<unattended/>"));
}

void TestWimTool::deletesFileInPlace()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  const QString wim = g_tempDir->filePath(QStringLiteral("del.wim"));
  QVERIFY(makeWim(QStringLiteral("del.wim"), QStringLiteral("Windows 11 Pro"), QStringLiteral("Pro edition")));

  QString error;
  QVERIFY(WimTool::listFiles(wim, 1, &error).contains(QStringLiteral("/Windows/Panther/old.txt")));

  QVERIFY2(WimTool::update(wim, 1,
                           {WimUpdate{WimUpdate::Kind::Delete, QStringLiteral("/Windows/Panther/old.txt"),
                                      QString()}},
                           {}, &error),
           qPrintable(error));

  const QStringList after = WimTool::listFiles(wim, 1, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(!after.contains(QStringLiteral("/Windows/Panther/old.txt")));
  QVERIFY(after.contains(QStringLiteral("/Windows/System32/config.stub")));
}

void TestWimTool::preservesImageMetadata()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  const QString wim = g_tempDir->filePath(QStringLiteral("meta.wim"));
  QVERIFY(makeWim(QStringLiteral("meta.wim"), QStringLiteral("Windows 11 Pro"),
                  QStringLiteral("Pro edition")));

  const QString payload = g_tempDir->filePath(QStringLiteral("payload-meta.xml"));
  QFile file(payload);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("<unattended/>");
  file.close();

  QString error;
  QVERIFY2(WimTool::update(wim, 1,
                           {WimUpdate{WimUpdate::Kind::Add, QStringLiteral("/Windows/Panther/a.xml"), payload}},
                           {}, &error),
           qPrintable(error));

  //--- Регрессия: правка на месте не должна терять название и описание редакции.
  //    Именно они показываются в Проводнике, поэтому это важнее, чем просто «файл записался». ---
  const QList<WimImageInfo> images = WimTool::listImages(wim, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(images.size(), 1);
  QCOMPARE(images.first().index, 1);
  QCOMPARE(images.first().name, QStringLiteral("Windows 11 Pro"));
  QCOMPARE(images.first().description, QStringLiteral("Pro edition"));
}

void TestWimTool::reportsMissingWim()
{
  QString error;
  QVERIFY(WimTool::listImages(QStringLiteral("/nonexistent/install.wim"), &error).isEmpty());
  QVERIFY(!error.isEmpty());

  error.clear();
  QVERIFY(WimTool::listFiles(QStringLiteral("/nonexistent/install.wim"), 1, &error).isEmpty());
  QVERIFY(!error.isEmpty());

  error.clear();
  QVERIFY(!WimTool::update(QStringLiteral("/nonexistent/install.wim"), 1,
                           {WimUpdate{WimUpdate::Kind::Delete, QStringLiteral("/a"), QString()}}, {}, &error));
  QVERIFY(!error.isEmpty());
}

void TestWimTool::reportsCancellation()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  const QString wim = g_tempDir->filePath(QStringLiteral("cancel.wim"));
  QVERIFY(makeWim(QStringLiteral("cancel.wim"), QStringLiteral("Windows 11 Pro"), QStringLiteral("")));

  const QString payload = g_tempDir->filePath(QStringLiteral("payload-cancel.xml"));
  QFile file(payload);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(QByteArray(4096, 'x'));
  file.close();

  QString error;
  bool cancelAnswer = true;
  const bool ok = WimTool::update(
      wim, 1, {WimUpdate{WimUpdate::Kind::Add, QStringLiteral("/Windows/Panther/big.xml"), payload}},
      [&cancelAnswer]() { return cancelAnswer; }, &error);
  cancelAnswer = false;

  QVERIFY2(!ok, "отменённая операция не должна считаться успешной");
  QVERIFY(!error.isEmpty());
}

void TestWimTool::parsesBootIndex()
{
  int index = -1;
  QString error;

  //--- Формат info --header ---
  QVERIFY(WimTool::parseBootIndex("Header Size                 = 208\n"
                                  "Image Count                 = 2\n"
                                  "Boot Index                  = 2\n"
                                  "Integrity Size              = 0\n",
                                  &index, &error));
  QCOMPARE(index, 2);
  QVERIFY(error.isEmpty());

  //--- Формат обычного info: два пробела после двоеточия, значение 0 ---
  QVERIFY(WimTool::parseBootIndex("WIM Information:\nBoot Index:     0\n", &index, &error));
  QCOMPARE(index, 0);

  //--- Поля нет вовсе — ошибка, а не угадывание ---
  error.clear();
  QVERIFY(!WimTool::parseBootIndex("Image Count = 2\n", &index, &error));
  QCOMPARE(index, 0);
  QVERIFY(!error.isEmpty());
}

void TestWimTool::readsBootIndexFromWim()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }
  QVERIFY(makeWim(QStringLiteral("bootidx.wim"), QStringLiteral("Windows 11 Pro"),
                  QStringLiteral("Pro edition")));
  const QString wim = g_tempDir->filePath(QStringLiteral("bootidx.wim"));

  QString error;
  //--- Свежий capture: загрузочный образ в заголовке не задан (0) ---
  int index = WimTool::bootIndex(wim, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(index, 0);

  //--- Прописываем Boot Index = 2 — ровно то, что в стандартном boot.wim.
  //    Перед этим в WIM нужен второй образ: поле с номером больше числа
  //    образов wimlib считает некорректным и игнорирует ---
  QVERIFY(appendSecondImage(wim));
  QVERIFY(setBootIndex(wim, 2));
  index = WimTool::bootIndex(wim, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(index, 2);

  //--- Несуществующий файл — внятная ошибка, а не угадывание ---
  error.clear();
  QCOMPARE(WimTool::bootIndex(g_tempDir->filePath(QStringLiteral("missing.wim")), &error), -1);
  QVERIFY(!error.isEmpty());
}

void TestWimTool::applierTargetsBootImage()
{
  if (!WimTool::isAvailable()) {
    QSKIP(qPrintable(WimTool::missingReason()));
  }

  //--- Носитель со стандартным состоянием: boot.wim с двумя образами,
  //    Boot Index = 2 (Windows Setup). Именно образ 2 грузит Setup ---
  const QString mountPoint = g_tempDir->filePath(QStringLiteral("media"));
  QVERIFY(QDir().mkpath(mountPoint + QStringLiteral("/sources")));
  QVERIFY(makeWim(QStringLiteral("applier.wim"), QStringLiteral("Windows 11 Pro"),
                  QStringLiteral("Pro edition")));
  const QString wim = mountPoint + QStringLiteral("/sources/boot.wim");
  QVERIFY(QFile::copy(g_tempDir->filePath(QStringLiteral("applier.wim")), wim));
  //--- Два образа + Boot Index = 2: стандартное состояние установочного boot.wim ---
  QVERIFY(appendSecondImage(wim));
  QVERIFY(setBootIndex(wim, 2));

  TransformAction action;
  action.type = TransformAction::Type::InjectUnattend;
  action.injectIntoBootWim = true;
  action.wimPath = QStringLiteral("sources/boot.wim");
  action.content = QByteArray("<unattended/>");

  QString logLines;
  const WindowsApplier::Result result = WindowsApplier::applyWimActions(
      {action}, mountPoint,
      [&logLines](const QString &line) { logLines += line + QLatin1Char('\n'); });
  QVERIFY2(result.ok, qPrintable(result.error));
  QCOMPARE(result.patchedWims, 1);

  //--- В журнале видно, какой образ выбран ---
  QVERIFY2(logLines.contains(QStringLiteral("Boot image index of sources/boot.wim: 2")),
           qPrintable(logLines));

  //--- unattend лежит именно в грузимом образе 2 ---
  QString error;
  const QString dest = g_tempDir->filePath(QStringLiteral("extract-boot"));
  QVERIFY2(WimTool::extractPath(wim, 2, QStringLiteral("/Autounattend.xml"), dest, &error),
           qPrintable(error));
  QFile extracted(dest + QStringLiteral("/Autounattend.xml"));
  QVERIFY(extracted.open(QIODevice::ReadOnly));
  QCOMPARE(extracted.readAll(), QByteArray("<unattended/>"));

  //--- ...и отсутствует в образе 1, который Setup не грузит ---
  error.clear();
  QVERIFY(!WimTool::extractPath(wim, 1, QStringLiteral("/Autounattend.xml"),
                                g_tempDir->filePath(QStringLiteral("extract-none")), &error));
  QVERIFY(!error.isEmpty());
}

QTEST_MAIN(TestWimTool)
#include "tst_wimtool.moc"
