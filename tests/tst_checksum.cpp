//--- Тесты контрольных сумм образа (MD5, SHA-1, SHA-256 за один проход) ---
#include "core/ImageChecksum.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufsus;

namespace {
QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &content)
{
  const QString path = dir.filePath(name);
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    return path;
  }
  file.write(content);
  file.close();
  return path;
}
} // namespace

class TestChecksum : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void emptyFile();
  void abcFile();
  void missingFile();
  void cancellation();
  void progressReported();
  void algorithmHelpers();
};

void TestChecksum::emptyFile()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = writeFile(dir, QStringLiteral("empty.iso"), QByteArray());

  const ImageChecksum::Result result = ImageChecksum::compute(path);
  QVERIFY(result.ok);
  QCOMPARE(result.bytes, quint64(0));
  QCOMPARE(result.md5, QByteArray("d41d8cd98f00b204e9800998ecf8427e"));
  QCOMPARE(result.sha1, QByteArray("da39a3ee5e6b4b0d3255bfef95601890afd80709"));
  QCOMPARE(result.sha256, QByteArray("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
}

void TestChecksum::abcFile()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = writeFile(dir, QStringLiteral("abc.iso"), QByteArrayLiteral("abc"));

  const ImageChecksum::Result result = ImageChecksum::compute(path);
  QVERIFY(result.ok);
  QCOMPARE(result.bytes, quint64(3));
  QCOMPARE(result.md5, QByteArray("900150983cd24fb0d6963f7d28e17f72"));
  QCOMPARE(result.sha1, QByteArray("a9993e364706816aba3e25717850c26c9cd0d89d"));
  QCOMPARE(result.sha256, QByteArray("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
}

void TestChecksum::missingFile()
{
  const ImageChecksum::Result result = ImageChecksum::compute(QStringLiteral("/nonexistent/lufus.iso"));
  QVERIFY(!result.ok);
  QVERIFY(!result.error.isEmpty());
}

void TestChecksum::cancellation()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = writeFile(dir, QStringLiteral("data.iso"), QByteArray(1024, 'x'));

  const ImageChecksum::Result result = ImageChecksum::compute(path, {}, []() { return true; });
  QVERIFY(result.cancelled);
  QVERIFY(!result.ok);
}

void TestChecksum::progressReported()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QByteArray content(8 * 1024 * 1024 + 7, 'p');
  const QString path = writeFile(dir, QStringLiteral("big.iso"), content);

  quint64 lastDone = 0;
  quint64 lastTotal = 0;
  const ImageChecksum::Result result = ImageChecksum::compute(
      path, [&](quint64 done, quint64 total) { lastDone = done; lastTotal = total; });

  QVERIFY(result.ok);
  QCOMPARE(lastTotal, quint64(content.size()));
  QCOMPARE(lastDone, quint64(content.size()));
}

void TestChecksum::algorithmHelpers()
{
  ChecksumAlgorithm algorithm = ChecksumAlgorithm::Sha256;
  QVERIFY(ImageChecksum::algorithmForHexLength(32, &algorithm));
  QCOMPARE(algorithm, ChecksumAlgorithm::Md5);
  QVERIFY(ImageChecksum::algorithmForHexLength(40, &algorithm));
  QCOMPARE(algorithm, ChecksumAlgorithm::Sha1);
  QVERIFY(ImageChecksum::algorithmForHexLength(64, &algorithm));
  QCOMPARE(algorithm, ChecksumAlgorithm::Sha256);
  QVERIFY(!ImageChecksum::algorithmForHexLength(0, &algorithm));
  QVERIFY(!ImageChecksum::algorithmForHexLength(33, &algorithm));

  QCOMPARE(ImageChecksum::algorithmName(ChecksumAlgorithm::Md5), QStringLiteral("MD5"));
  QCOMPARE(ImageChecksum::algorithmName(ChecksumAlgorithm::Sha1), QStringLiteral("SHA-1"));
  QCOMPARE(ImageChecksum::algorithmName(ChecksumAlgorithm::Sha256), QStringLiteral("SHA-256"));
}

QTEST_MAIN(TestChecksum)
#include "tst_checksum.moc"
