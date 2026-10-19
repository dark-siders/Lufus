#include "core/RawWriter.h"

#include "core/Types.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>

#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace lufsus {

namespace {
QString systemError(const QString &what)
{
  return QStringLiteral("%1: %2").arg(what, QString::fromLocal8Bit(std::strerror(errno)));
}

/// Открываем носитель без O_CREAT: если путь не существует, это ошибка, а не новый файл.
/// O_NOFOLLOW — симлинк в конце пути не принимаем (TOCTOU-харденинг; жёсткая
/// проверка блочности живёт в ревалидации привилегированного воркера).
/// expectedRdev != 0 — сверяем st_rdev открытого дескриптора с ожидаемым:
/// узел, подменённый между ревалидацией и открытием, будет отвергнут.
int openDevice(const QString &path, int flags, quint64 expectedRdev = 0,
               bool *identityMismatch = nullptr)
{
  if (identityMismatch != nullptr) {
    *identityMismatch = false;
  }
  const int fd = ::open(QFile::encodeName(path).constData(), flags | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0 || expectedRdev == 0) {
    return fd;
  }
  struct stat deviceStat {};
  if (::fstat(fd, &deviceStat) != 0 || quint64(deviceStat.st_rdev) != expectedRdev) {
    ::close(fd);
    if (identityMismatch != nullptr) {
      *identityMismatch = true;
    }
    return -1;
  }
  return fd;
}

} // namespace

quint64 RawWriter::deviceSize(const QString &devicePath)
{
  const int fd = openDevice(devicePath, O_RDONLY);
  if (fd < 0) {
    return 0;
  }

  quint64 bytes = 0;

  //--- BLKGETSIZE64 работает для блочных устройств и USB-накопителей ---
  if (::ioctl(fd, BLKGETSIZE64, &bytes) != 0 || bytes == 0) {
    const off_t end = ::lseek(fd, 0, SEEK_END);
    bytes = end > 0 ? static_cast<quint64>(end) : 0;
  }

  ::close(fd);
  return bytes;
}

RawWriter::Limits RawWriter::checkLimits(const Options &options)
{
  Limits limits;

  if (options.imagePath.isEmpty()) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "No image selected for writing");
    return limits;
  }
  if (options.devicePath.isEmpty()) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "No target device selected for writing");
    return limits;
  }
  if (options.imagePath == options.devicePath) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "Image and target device are the same file");
    return limits;
  }

  const QFileInfo imageInfo(options.imagePath);
  if (!imageInfo.exists() || !imageInfo.isFile()) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "Image not found: %1").arg(options.imagePath);
    return limits;
  }

  limits.imageSize = imageInfo.size();
  if (limits.imageSize == 0) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "Image is empty: %1").arg(options.imagePath);
    return limits;
  }

  const quint64 requested = options.maxBytes > 0 ? qMin(options.maxBytes, limits.imageSize)
                                                  : limits.imageSize;
  limits.bytesToWrite = requested;

  limits.deviceSize = deviceSize(options.devicePath);
  limits.deviceSizeKnown = limits.deviceSize > 0;
  if (!limits.deviceSizeKnown) {
    return limits;
  }

  if (requested > limits.deviceSize) {
    limits.error = QCoreApplication::translate("lufsus::RawWriter", "Image is larger than device: %1 needed, device holds %2")
                       .arg(formatSize(requested), formatSize(limits.deviceSize));
    return limits;
  }

  return limits;
}

RawWriter::Result RawWriter::writeBlocks(int deviceFd, const QString &imagePath, quint64 total,
                                         const Options &options, const ProgressFn &progress,
                                         const CancelFn &cancelled)
{
  Result result;
  result.bytesTotal = total;

  QFile image(imagePath);
  if (!image.open(QIODevice::ReadOnly)) {
    result.error = QCoreApplication::translate("lufsus::RawWriter", "Failed to open image: %1").arg(image.errorString());
    return result;
  }

  const quint64 blockSize = options.blockSize > 0 ? options.blockSize : (1ull << 20);
  QByteArray buffer(qint64(blockSize), Qt::Uninitialized);

  quint64 done = 0;
  while (done < total) {
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.bytesWritten = done;
      return result;
    }

    const quint64 want = qMin(blockSize, total - done);
    const qint64 read = image.read(buffer.data(), qint64(want));
    if (read < 0) {
      result.error = QCoreApplication::translate("lufsus::RawWriter", "Error reading image at offset %1: %2")
                         .arg(formatSize(done), image.errorString());
      result.bytesWritten = done;
      return result;
    }
    if (read == 0) {
      result.error = QCoreApplication::translate("lufsus::RawWriter", "Image ended earlier than expected at offset %1")
                         .arg(formatSize(done));
      result.bytesWritten = done;
      return result;
    }

    //--- Короткая последняя порция дополняется нулями: Rufus так же закрывает хвост образа ---
    if (static_cast<quint64>(read) < want) {
      std::memset(buffer.data() + read, 0, size_t(want - quint64(read)));
    }

    quint64 written = 0;
    while (written < want) {
      const ssize_t chunk = ::write(deviceFd, buffer.constData() + written, size_t(want - written));
      if (chunk < 0) {
        if (errno == EINTR) {
          continue;
        }
        result.error = QCoreApplication::translate("lufsus::RawWriter", "Error writing to device at offset %1: %2")
                           .arg(formatSize(done + written), systemError(QCoreApplication::translate("lufsus::RawWriter", "write")));
        result.bytesWritten = done + written;
        return result;
      }
      if (chunk == 0) {
        result.error = QCoreApplication::translate("lufsus::RawWriter", "Device stopped accepting data at offset %1")
                           .arg(formatSize(done + written));
        result.bytesWritten = done + written;
        return result;
      }
      written += quint64(chunk);
    }

    done += want;
    result.bytesWritten = done;
    if (progress) {
      progress(done, total);
    }
  }

  return result;
}

RawWriter::Result RawWriter::verifyBlocks(int deviceFd, const QString &imagePath, quint64 total,
                                         quint64 blockSize, const ProgressFn &progress,
                                         const CancelFn &cancelled)
{
  Result result;
  result.bytesTotal = total;

  QFile image(imagePath);
  if (!image.open(QIODevice::ReadOnly)) {
    result.error = QCoreApplication::translate("lufsus::RawWriter", "Failed to open image for verification: %1").arg(image.errorString());
    return result;
  }

  const quint64 chunk = blockSize > 0 ? blockSize : (4ull * 1024 * 1024);
  QByteArray imageBuffer(qint64(chunk), Qt::Uninitialized);
  QByteArray diskBuffer(qint64(chunk), Qt::Uninitialized);

  quint64 done = 0;
  while (done < total) {
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.bytesVerified = done;
      return result;
    }

    const quint64 want = qMin(chunk, total - done);
    const qint64 read = image.read(imageBuffer.data(), qint64(want));
    if (read <= 0) {
      result.error = QCoreApplication::translate("lufsus::RawWriter", "Verification aborted: image is unreadable at offset %1").arg(formatSize(done));
      result.bytesVerified = done;
      return result;
    }
    if (static_cast<quint64>(read) < want) {
      std::memset(imageBuffer.data() + read, 0, size_t(want - quint64(read)));
    }

    quint64 fetched = 0;
    while (fetched < want) {
      const ssize_t chunk = ::pread(deviceFd, diskBuffer.data() + fetched, size_t(want - fetched),
                                    off_t(done + fetched));
      if (chunk < 0) {
        if (errno == EINTR) {
          continue;
        }
        result.error = QCoreApplication::translate("lufsus::RawWriter", "Device is unreadable at offset %1: %2")
                           .arg(formatSize(done + fetched), systemError(QCoreApplication::translate("lufsus::RawWriter", "read")));
        result.bytesVerified = done + fetched;
        return result;
      }
      if (chunk == 0) {
        result.error = QCoreApplication::translate("lufsus::RawWriter", "Device returned less data than written: truncated at offset %1")
                           .arg(formatSize(done + fetched));
        result.bytesVerified = done + fetched;
        return result;
      }
      fetched += quint64(chunk);
    }

    if (std::memcmp(imageBuffer.constData(), diskBuffer.constData(), size_t(want)) != 0) {
      //--- Ищем первый различающийся байт: он указывает на проблемный участок ---
      const auto *left = reinterpret_cast<const unsigned char *>(imageBuffer.constData());
      const auto *right = reinterpret_cast<const unsigned char *>(diskBuffer.constData());
      quint64 offset = 0;
      while (offset < want && left[offset] == right[offset]) {
        ++offset;
      }
      result.error = QCoreApplication::translate("lufsus::RawWriter", "Data on device does not match image at offset %1")
                         .arg(formatSize(done + offset));
      result.bytesVerified = done + offset;
      return result;
    }

    done += want;
    result.bytesVerified = done;
    if (progress) {
      progress(done, total);
    }
  }

  result.verified = true;
  return result;
}

RawWriter::Result RawWriter::run(const Options &options,
                                 const ProgressFn &progress,
                                 const CancelFn &cancelled)
{
  Result result;

  if (options.blockSize == 0) {
    result.error = QCoreApplication::translate("lufsus::RawWriter", "Write chunk size cannot be zero");
    return result;
  }

  const Limits limits = checkLimits(options);
  if (!limits.error.isEmpty()) {
    result.error = limits.error;
    return result;
  }

  bool identityMismatch = false;
  const int deviceFd = openDevice(options.devicePath, O_WRONLY, options.expectedRdev, &identityMismatch);
  if (deviceFd < 0) {
    result.error = identityMismatch
                       ? QCoreApplication::translate("lufsus", "Device identity mismatch: %1")
                             .arg(options.devicePath)
                       : QCoreApplication::translate("lufsus::RawWriter", "Failed to open device for writing: %1")
                             .arg(systemError(options.devicePath));
    return result;
  }

  result = writeBlocks(deviceFd, options.imagePath, limits.bytesToWrite, options, progress, cancelled);

  if (result.error.isEmpty() && options.sync) {
    if (::fsync(deviceFd) != 0 && errno != EINVAL && errno != EROFS) {
      result.error = QCoreApplication::translate("lufsus::RawWriter", "Failed to flush data to device: %1").arg(systemError(QStringLiteral("fsync")));
    }
  }

  if (result.error.isEmpty() && options.verify && !result.cancelled) {
    //--- Проверяем уже сброшенные данные, поэтому повторно открываем носитель на чтение ---
    ::close(deviceFd);
    const Result verified = verify(options, progress, cancelled);
    result.verified = verified.verified;
    result.bytesVerified = verified.bytesVerified;
    result.cancelled = verified.cancelled;
    result.error = verified.error;
  } else {
    ::close(deviceFd);
  }

  return result;
}

RawWriter::Result RawWriter::verify(const Options &options,
                                    const ProgressFn &progress,
                                    const CancelFn &cancelled)
{
  Result result;

  const Limits limits = checkLimits(options);
  if (!limits.error.isEmpty()) {
    result.error = limits.error;
    return result;
  }

  bool identityMismatch = false;
  const int fd = openDevice(options.devicePath, O_RDONLY, options.expectedRdev, &identityMismatch);
  if (fd < 0) {
    result.error = identityMismatch
                       ? QCoreApplication::translate("lufsus", "Device identity mismatch: %1")
                             .arg(options.devicePath)
                       : QCoreApplication::translate("lufsus::RawWriter", "Failed to open device for verification: %1")
                             .arg(systemError(options.devicePath));
    return result;
  }

  const Result checked = verifyBlocks(fd, options.imagePath, limits.bytesToWrite, options.blockSize,
                                      progress, cancelled);
  ::close(fd);

  result.verified = checked.verified;
  result.bytesVerified = checked.bytesVerified;
  result.bytesTotal = checked.bytesTotal;
  result.cancelled = checked.cancelled;
  result.error = checked.error;
  return result;
}

} // namespace lufsus
