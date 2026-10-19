#include "core/SecureErase.h"

#include "core/MountGuard.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>

#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace lufus {

namespace {

QString systemError(const QString &what)
{
  return QStringLiteral("%1: %2").arg(what, QString::fromLocal8Bit(std::strerror(errno)));
}

/// Открываем носитель без O_CREAT и без O_NOFOLLOW-перехода по симлинку в
/// конце пути; expectedRdev != 0 — сверяем st_rdev дескриптора с ожидаемым
/// (узел, подменённый между ревалидацией и открытием, отвергается) ---
int openDevice(const QString &path, int flags, quint64 expectedRdev, bool *identityMismatch)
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

/// BLKGETSIZE64 работает для блочных устройств; для обычного файла (тесты) —
/// размер файла
quint64 deviceSize(int fd)
{
  quint64 bytes = 0;
  if (::ioctl(fd, BLKGETSIZE64, &bytes) != 0 || bytes == 0) {
    const off_t end = ::lseek(fd, 0, SEEK_END);
    bytes = end > 0 ? quint64(end) : 0;
    if (::lseek(fd, 0, SEEK_SET) != 0) {
      return 0;
    }
  }
  return bytes;
}

bool writeAll(int fd, const char *data, qsizetype len, QString *error)
{
  qsizetype offset = 0;
  while (offset < len) {
    const ssize_t written = ::write(fd, data + offset, size_t(len - offset));
    if (written < 0) {
      if (errno == EINTR) {
        continue;
      }
      *error = systemError(QCoreApplication::translate("lufus::SecureErase", "Failed to write"));
      return false;
    }
    offset += written;
  }
  return true;
}

bool readAll(int fd, char *data, qsizetype len, QString *error)
{
  qsizetype offset = 0;
  while (offset < len) {
    const ssize_t got = ::read(fd, data + offset, size_t(len - offset));
    if (got < 0) {
      if (errno == EINTR) {
        continue;
      }
      *error = systemError(QCoreApplication::translate("lufus::SecureErase", "Failed to read random data"));
      return false;
    }
    if (got == 0) {
      *error = QCoreApplication::translate("lufus::SecureErase", "Random data source ended early");
      return false;
    }
    offset += got;
  }
  return true;
}

} // namespace

SecureErase::Result SecureErase::run(const Options &options, const ProgressFn &progress,
                                     const CancelFn &cancelled)
{
  Result result;

  if (options.blockSize == 0) {
    result.error = QCoreApplication::translate("lufus::SecureErase", "Erase chunk size cannot be zero");
    return result;
  }

  //--- Разделы носителя могут быть примонтированы: стирать поверх смонтированной
  //    ФС нельзя ни при каких условиях — сначала размонтируем всё ---
  const MountGuard::Result unmounted =
      MountGuard::unmountAll(options.devicePath, [&result](const QString &line) { result.log.append(line); });
  if (!unmounted.ok) {
    result.error = unmounted.error;
    return result;
  }

  bool identityMismatch = false;
  const int deviceFd = openDevice(options.devicePath, O_WRONLY, options.expectedRdev, &identityMismatch);
  if (deviceFd < 0) {
    result.error = identityMismatch
                       ? QCoreApplication::translate("lufus", "Device identity mismatch: %1")
                             .arg(options.devicePath)
                       : QCoreApplication::translate("lufus::SecureErase",
                                                     "Failed to open device for writing: %1")
                             .arg(systemError(options.devicePath));
    return result;
  }

  result.bytesTotal = deviceSize(deviceFd);
  if (result.bytesTotal == 0) {
    result.error = QCoreApplication::translate("lufus::SecureErase",
                                               "Cannot determine the device size: %1")
                       .arg(options.devicePath);
    ::close(deviceFd);
    return result;
  }

  int randomFd = -1;
  QByteArray buffer;
  buffer.resize(qsizetype(options.blockSize));
  if (options.randomData) {
    randomFd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (randomFd < 0) {
      result.error = systemError(QCoreApplication::translate("lufus::SecureErase",
                                                             "Failed to open random data source"));
      ::close(deviceFd);
      return result;
    }
  } else {
    buffer.fill('\0');
  }

  quint64 done = 0;
  while (done < result.bytesTotal) {
    if (cancelled()) {
      result.cancelled = true;
      break;
    }
    const quint64 remaining = result.bytesTotal - done;
    const qsizetype chunk = qsizetype(qMin(quint64(buffer.size()), remaining));
    if (options.randomData && !readAll(randomFd, buffer.data(), chunk, &result.error)) {
      break;
    }
    if (!writeAll(deviceFd, buffer.constData(), chunk, &result.error)) {
      break;
    }
    done += quint64(chunk);
    if (progress) {
      progress(done, result.bytesTotal);
    }
  }

  if (randomFd >= 0) {
    ::close(randomFd);
  }

  result.bytesWritten = done;

  if (result.error.isEmpty() && !result.cancelled) {
    if (::fsync(deviceFd) != 0 && errno != EINVAL && errno != EROFS) {
      result.error = systemError(QCoreApplication::translate("lufus::SecureErase",
                                                             "Failed to flush data to device"));
    }
  }
  ::close(deviceFd);

  result.ok = result.error.isEmpty() && !result.cancelled;
  return result;
}

} // namespace lufus
