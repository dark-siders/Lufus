#include "core/ImageChecksum.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>

namespace lufsus {

namespace {
constexpr qint64 kBlockSize = 4 * 1024 * 1024;

//--- tr() недоступен: класс без QObject, поэтому перевод через
//    QCoreApplication::translate с явным контекстом (как в остальном ядре) ---
QString tr(const char *text)
{
  return QCoreApplication::translate("lufsus::ImageChecksum", text);
}
} // namespace

ImageChecksum::Result ImageChecksum::compute(const QString &path, const ProgressFn &progress,
                                             const CancelFn &cancelled)
{
  Result result;

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    result.error = tr("Cannot open the image: %1").arg(path);
    return result;
  }

  //--- Размер берём из файла: у блочного устройства тоже работает ---
  const quint64 total = quint64(file.size());

  QCryptographicHash md5(QCryptographicHash::Md5);
  QCryptographicHash sha1(QCryptographicHash::Sha1);
  QCryptographicHash sha256(QCryptographicHash::Sha256);

  quint64 done = 0;
  while (true) {
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.error = tr("Checksum calculation cancelled");
      return result;
    }
    const QByteArray block = file.read(kBlockSize);
    if (block.isEmpty()) {
      break;
    }
    md5.addData(block);
    sha1.addData(block);
    sha256.addData(block);
    done += quint64(block.size());
    if (progress) {
      progress(done, total);
    }
  }

  if (file.error() != QFileDevice::NoError) {
    result.error = tr("Error reading the image: %1").arg(file.errorString());
    return result;
  }

  result.md5 = md5.result().toHex();
  result.sha1 = sha1.result().toHex();
  result.sha256 = sha256.result().toHex();
  result.bytes = done;
  result.ok = true;
  return result;
}

QByteArray ImageChecksum::digest(const Result &result, ChecksumAlgorithm algorithm)
{
  switch (algorithm) {
  case ChecksumAlgorithm::Md5:
    return result.md5;
  case ChecksumAlgorithm::Sha1:
    return result.sha1;
  case ChecksumAlgorithm::Sha256:
    return result.sha256;
  }
  return QByteArray();
}

QString ImageChecksum::algorithmName(ChecksumAlgorithm algorithm)
{
  switch (algorithm) {
  case ChecksumAlgorithm::Md5:
    return QStringLiteral("MD5");
  case ChecksumAlgorithm::Sha1:
    return QStringLiteral("SHA-1");
  case ChecksumAlgorithm::Sha256:
    return QStringLiteral("SHA-256");
  }
  return QString();
}

bool ImageChecksum::algorithmForHexLength(int length, ChecksumAlgorithm *algorithm)
{
  if (length == 32) {
    if (algorithm) {
      *algorithm = ChecksumAlgorithm::Md5;
    }
    return true;
  }
  if (length == 40) {
    if (algorithm) {
      *algorithm = ChecksumAlgorithm::Sha1;
    }
    return true;
  }
  if (length == 64) {
    if (algorithm) {
      *algorithm = ChecksumAlgorithm::Sha256;
    }
    return true;
  }
  return false;
}

} // namespace lufsus
