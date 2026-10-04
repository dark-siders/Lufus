#include <QtTest>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QXmlStreamWriter>

#include "core/windows/WimTool.h"

using namespace lufsus;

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
  void rejectsMalformedXml();
  void rejectsForeignXml();

  //--- Формирование командного файла: работает без утилиты ---
  void buildsCommandFile();
  void rejectsUnsafePaths();

  //--- Нормализация путей ---
  void normalizesPaths();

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
  QVERIFY(!info.boot);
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

QTEST_MAIN(TestWimTool)
#include "tst_wimtool.moc"
