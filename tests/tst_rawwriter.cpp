//--- Побайтовая запись образа: объём, отмена, проверка и разрушающий режим ---
#include "core/BlockChecker.h"
#include "core/RawWriter.h"
#include "core/SecureErase.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

/// Образ заданного размера с узнаваемым содержимым: байт i равен (i * 7) & 0xFF
QByteArray makePattern(qint64 size)
{
  QByteArray data(int(size), Qt::Uninitialized);
  for (qint64 i = 0; i < size; ++i) {
    data[int(i)] = char((i * 7) & 0xFF);
  }
  return data;
}

bool writeFile(const QString &path, const QByteArray &data)
{
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  return file.write(data) == data.size();
}

QByteArray readFile(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    return {};
  }
  return file.readAll();
}

/// Носитель нужного размера, заполненный нулями
bool createDevice(const QString &path, qint64 size)
{
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  return file.resize(size);
}

} // namespace

class TestRawWriter : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void limitsCountImageSize();
  void limitsRejectImageBiggerThanDevice();
  void limitsRejectMissingImage();
  void limitsRejectSamePathForImageAndDevice();
  void writeCopiesImageAndVerifies();
  void writeRejectsOversizedImage();
  void writeStopsOnCancel();
  void writeLimitsVolumeByMaxBytes();
  void verifyReportsMismatchOffset();
  void verifyPassesAfterWrite();
  void writeRejectsShrunkDevice();
  void writeToMissingDeviceFails();

  void blockCheckPassesOnHealthyFile();
  void blockCheckFindsUnreadableTail();
  void blockCheckMapsBadBlocksToCells();
  void blockCheckStopsOnCancel();
  void blockCheckDestructiveRewritesFile();
  void eraseZeroesWholeDevice();
  void eraseRandomChangesData();
  void eraseStopsOnCancel();
  void eraseFailsOnMissingDevice();
};

void TestRawWriter::limitsCountImageSize()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, makePattern(3000)));
  QVERIFY(createDevice(device, 8192));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;

  const lufus::RawWriter::Limits limits = lufus::RawWriter::checkLimits(options);
  QVERIFY(limits.error.isEmpty());
  QVERIFY(limits.deviceSizeKnown);
  QCOMPARE(limits.imageSize, quint64(3000));
  QCOMPARE(limits.deviceSize, quint64(8192));
  QCOMPARE(limits.bytesToWrite, quint64(3000));
}

void TestRawWriter::limitsRejectImageBiggerThanDevice()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, makePattern(8192)));
  QVERIFY(createDevice(device, 4096));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;

  const lufus::RawWriter::Limits limits = lufus::RawWriter::checkLimits(options);
  QVERIFY(!limits.error.isEmpty());
  QVERIFY(limits.error.contains(QStringLiteral("larger")));
}

void TestRawWriter::limitsRejectMissingImage()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(createDevice(device, 4096));

  lufus::RawWriter::Options options;
  options.imagePath = dir.filePath(QStringLiteral("нет-такого.iso"));
  options.devicePath = device;

  QVERIFY(!lufus::RawWriter::checkLimits(options).error.isEmpty());
}

void TestRawWriter::limitsRejectSamePathForImageAndDevice()
{
  QTemporaryDir dir;
  const QString path = dir.filePath(QStringLiteral("same.img"));
  QVERIFY(writeFile(path, makePattern(512)));

  lufus::RawWriter::Options options;
  options.imagePath = path;
  options.devicePath = path;

  QVERIFY(!lufus::RawWriter::checkLimits(options).error.isEmpty());
}

void TestRawWriter::writeCopiesImageAndVerifies()
{
  QTemporaryDir dir;
  const QByteArray pattern = makePattern(40000);
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, pattern));
  QVERIFY(createDevice(device, 65536));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 8192;
  options.verify = true;

  quint64 lastReported = 0;
  const lufus::RawWriter::Result result = lufus::RawWriter::run(
      options, [&lastReported](quint64 done, quint64) { lastReported = done; });

  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QCOMPARE(result.bytesWritten, quint64(pattern.size()));
  QCOMPARE(lastReported, quint64(pattern.size()));
  QVERIFY(result.verified);
  QCOMPARE(result.bytesVerified, quint64(pattern.size()));
  QCOMPARE(readFile(device).left(pattern.size()), pattern);
}

void TestRawWriter::writeRejectsOversizedImage()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, makePattern(4096)));
  QVERIFY(createDevice(device, 1024));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;

  const lufus::RawWriter::Result result = lufus::RawWriter::run(options);
  QVERIFY(!result.error.isEmpty());
  QCOMPARE(result.bytesWritten, quint64(0));
}

void TestRawWriter::writeStopsOnCancel()
{
  QTemporaryDir dir;
  const QByteArray pattern = makePattern(200000);
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, pattern));
  QVERIFY(createDevice(device, 262144));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 8192;

  int calls = 0;
  const lufus::RawWriter::Result result = lufus::RawWriter::run(
      options, {},
      [&calls]() {
        ++calls;
        return calls > 5;   //--- отмена на середине ---
      });

  QVERIFY(result.cancelled);
  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QVERIFY(result.bytesWritten > 0);
  QVERIFY(result.bytesWritten < quint64(pattern.size()));
  QVERIFY(!result.verified);
}

void TestRawWriter::writeLimitsVolumeByMaxBytes()
{
  QTemporaryDir dir;
  const QByteArray pattern = makePattern(50000);
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, pattern));
  QVERIFY(createDevice(device, 65536));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 4096;
  options.maxBytes = 20000;

  const lufus::RawWriter::Result result = lufus::RawWriter::run(options);
  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QCOMPARE(result.bytesWritten, quint64(20000));
  QCOMPARE(readFile(device).left(20000), pattern.left(20000));
}

void TestRawWriter::verifyReportsMismatchOffset()
{
  QTemporaryDir dir;
  const QByteArray pattern = makePattern(30000);
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, pattern));
  QVERIFY(createDevice(device, 65536));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 8192;
  QVERIFY(lufus::RawWriter::run(options).error.isEmpty());

  //--- Портим байт в середине образа: проверка обязана указать смещение ---
  QFile file(device);
  QVERIFY(file.open(QIODevice::ReadWrite));
  QVERIFY(file.seek(12288));
  QVERIFY(file.write(QByteArray(1, char(0xEE))) == 1);
  file.close();

  const lufus::RawWriter::Result result = lufus::RawWriter::verify(options);
  QVERIFY(!result.error.isEmpty());
  QVERIFY2(result.error.contains(QStringLiteral("12.3 KB")), qPrintable(result.error));
  QVERIFY(!result.verified);
  QCOMPARE(result.bytesVerified, quint64(12288));
}

void TestRawWriter::verifyPassesAfterWrite()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, makePattern(65536)));
  QVERIFY(createDevice(device, 65536));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 4096;
  options.verify = true;

  const lufus::RawWriter::Result result = lufus::RawWriter::run(options);
  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QVERIFY(result.verified);
  QCOMPARE(result.bytesWritten, result.bytesVerified);
}

void TestRawWriter::writeRejectsShrunkDevice()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(writeFile(image, makePattern(20000)));
  QVERIFY(createDevice(device, 65536));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = device;
  options.blockSize = 4096;
  QVERIFY(lufus::RawWriter::run(options).error.isEmpty());

  //--- Носитель урезали: образ в него больше не помещается ---
  QFile file(device);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QVERIFY(file.resize(10000));
  file.close();

  const lufus::RawWriter::Result result = lufus::RawWriter::run(options);
  QVERIFY(!result.error.isEmpty());
  QVERIFY2(result.error.contains(QStringLiteral("larger")), qPrintable(result.error));
}

void TestRawWriter::writeToMissingDeviceFails()
{
  QTemporaryDir dir;
  const QString image = dir.filePath(QStringLiteral("image.iso"));
  QVERIFY(writeFile(image, makePattern(1024)));

  lufus::RawWriter::Options options;
  options.imagePath = image;
  options.devicePath = dir.filePath(QStringLiteral("нет-такого-устройства"));

  const lufus::RawWriter::Result result = lufus::RawWriter::run(options);
  QVERIFY(!result.error.isEmpty());
  QCOMPARE(result.bytesWritten, quint64(0));
}

void TestRawWriter::blockCheckPassesOnHealthyFile()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(createDevice(device, 64 * 1024));

  lufus::BlockChecker::Options options;
  options.devicePath = device;
  options.blockSize = 4096;
  options.threads = 4;
  options.columns = 8;
  options.rows = 8;

  quint64 lastChecked = 0;
  const lufus::BlockChecker::Result result =
      lufus::BlockChecker::run(options, [&lastChecked](quint64 checked, quint64, quint64) {
        lastChecked = checked;
      });

  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QCOMPARE(result.blocksTotal, quint64(16));
  QCOMPARE(result.blocksChecked, quint64(16));
  QCOMPARE(result.blocksBad, quint64(0));
  QCOMPARE(lastChecked, quint64(16));
  QVERIFY(result.badBlocks.isEmpty());
  QCOMPARE(result.cellBad.size(), 64);
}

void TestRawWriter::blockCheckFindsUnreadableTail()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(createDevice(device, 32 * 1024));

  lufus::BlockChecker::Options options;
  options.devicePath = device;
  options.blockSize = 4096;
  options.threads = 2;

  //--- Размер носителя задан больше файла: последние блоки нечитаемы ---
  options.deviceSize = 64 * 1024;
  const lufus::BlockChecker::Result result = lufus::BlockChecker::run(options);

  QCOMPARE(result.blocksTotal, quint64(16));
  QCOMPARE(result.blocksChecked, quint64(16));
  QCOMPARE(result.blocksBad, quint64(8));
  QCOMPARE(result.badBlocks.size(), 8);
  QCOMPARE(result.badBlocks.first(), quint64(8));
}

void TestRawWriter::blockCheckMapsBadBlocksToCells()
{
  lufus::BlockChecker::Options options;
  options.devicePath = QStringLiteral("/dev/null");
  options.blockSize = 4096;
  options.columns = 4;
  options.rows = 2;

  //--- Первый блок попадает в первую ячейку, последний — в последнюю ---
  QCOMPARE(lufus::BlockChecker::cellForBlock(0, 100, 8), 0);
  QCOMPARE(lufus::BlockChecker::cellForBlock(99, 100, 8), 7);
  QCOMPARE(lufus::BlockChecker::cellForBlock(50, 100, 8), 4);
  QCOMPARE(lufus::BlockChecker::cellForBlock(0, 0, 8), 0);
}

void TestRawWriter::blockCheckStopsOnCancel()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(createDevice(device, 8 * 1024 * 1024));

  lufus::BlockChecker::Options options;
  options.devicePath = device;
  options.blockSize = 4096;
  options.threads = 2;

  const lufus::BlockChecker::Result result =
      lufus::BlockChecker::run(options, {}, []() { return true; });

  QVERIFY(result.cancelled);
  QVERIFY(result.blocksChecked < result.blocksTotal);
}

void TestRawWriter::blockCheckDestructiveRewritesFile()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("device.img"));
  QVERIFY(createDevice(device, 128 * 1024));

  lufus::BlockChecker::Options options;
  options.devicePath = device;
  options.blockSize = 8192;
  options.threads = 4;
  options.destructive = true;

  const lufus::BlockChecker::Result result = lufus::BlockChecker::run(options);

  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QCOMPARE(result.blocksTotal, quint64(16));
  QCOMPARE(result.blocksBad, quint64(0));

  //--- После разрушающей проверки носитель не пустой: блоки заполнены образцом ---
  const QByteArray content = readFile(device);
  QCOMPARE(content.size(), 128 * 1024);
  QCOMPARE(char(content.at(0)), char(0x5A));
}

void TestRawWriter::eraseZeroesWholeDevice()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("erase.img"));
  QVERIFY(writeFile(device, makePattern(256 * 1024)));

  lufus::SecureErase::Options options;
  options.devicePath = device;
  options.blockSize = 64 * 1024;

  QList<quint64> progress;
  const lufus::SecureErase::Result result = lufus::SecureErase::run(
      options, [&progress](quint64 done, quint64) { progress.append(done); },
      []() { return false; });

  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QVERIFY(result.ok);
  QCOMPARE(result.bytesTotal, quint64(256 * 1024));
  QCOMPARE(result.bytesWritten, quint64(256 * 1024));
  QCOMPARE(progress.last(), quint64(256 * 1024));

  //--- Размер сохранён, содержимое — нули ---
  const QByteArray content = readFile(device);
  QCOMPARE(content.size(), 256 * 1024);
  QCOMPARE(content.count('\0'), content.size());
}

void TestRawWriter::eraseRandomChangesData()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("erase.img"));
  const QByteArray pattern = makePattern(256 * 1024);
  QVERIFY(writeFile(device, pattern));

  lufus::SecureErase::Options options;
  options.devicePath = device;
  options.blockSize = 64 * 1024;
  options.randomData = true;

  const lufus::SecureErase::Result result =
      lufus::SecureErase::run(options, {}, []() { return false; });

  QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
  QVERIFY(result.ok);

  //--- Случайные данные: не шаблон и не сплошные нули ---
  const QByteArray content = readFile(device);
  QCOMPARE(content.size(), pattern.size());
  QVERIFY(content != pattern);
  QVERIFY(content.count('\0') < content.size());
}

void TestRawWriter::eraseStopsOnCancel()
{
  QTemporaryDir dir;
  const QString device = dir.filePath(QStringLiteral("erase.img"));
  QVERIFY(writeFile(device, makePattern(256 * 1024)));

  lufus::SecureErase::Options options;
  options.devicePath = device;
  options.blockSize = 64 * 1024;

  const lufus::SecureErase::Result result =
      lufus::SecureErase::run(options, {}, []() { return true; });

  QVERIFY(result.cancelled);
  QVERIFY(!result.ok);
  QCOMPARE(result.bytesWritten, quint64(0));
  //--- Отмена — не ошибка ---
  QVERIFY(result.error.isEmpty());
}

void TestRawWriter::eraseFailsOnMissingDevice()
{
  QTemporaryDir dir;
  lufus::SecureErase::Options options;
  options.devicePath = dir.filePath(QStringLiteral("nope.img"));

  const lufus::SecureErase::Result result =
      lufus::SecureErase::run(options, {}, []() { return false; });

  QVERIFY(!result.ok);
  QVERIFY(!result.cancelled);
  QVERIFY(!result.error.isEmpty());
}

QTEST_MAIN(TestRawWriter)
#include "tst_rawwriter.moc"