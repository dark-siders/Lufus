#include "core/SecureErase.h"

#include "core/MountGuard.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>

#include <cerrno>
#include <cstdlib>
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
  //--- O_DIRECT только для настоящего блочного узла: стирание идёт мимо
  //    страничного кэша, поэтому отмена не ждёт сброса многогигабайтного
  //    грязного пакета (на USB 2.0 это минуты). Регулярные файлы (тесты)
  //    остаются в буферном режиме: O_DIRECT там капризен к выравниванию ---
  struct stat pathStat {};
  const bool isBlockDevice = ::stat(QFile::encodeName(options.devicePath).constData(), &pathStat) == 0
                             && S_ISBLK(pathStat.st_mode);
  int deviceFd = -1;
  bool direct = false;
  if (isBlockDevice) {
    deviceFd = openDevice(options.devicePath, O_WRONLY | O_DIRECT, options.expectedRdev, &identityMismatch);
    direct = deviceFd >= 0;
  }
  if (deviceFd < 0 && !identityMismatch) {
    deviceFd = openDevice(options.devicePath, O_WRONLY, options.expectedRdev, &identityMismatch);
    direct = false;
  }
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

  //--- O_DIRECT требует кратности логическому сектору у каждого write, включая
  //    хвост. BLKGETSIZE64 на реальном носителе кратен всегда, но на всякий
  //    случай при некратности размера отказываемся от прямого ввода-вывода
  //    целиком: весь прогон идёт буферно, хвост пишется корректно ---
  if (direct) {
    int logicalSector = 0;
    if (::ioctl(deviceFd, BLKSSZGET, &logicalSector) != 0 || logicalSector <= 0) {
      logicalSector = 512;
    }
    if ((result.bytesTotal % quint64(logicalSector)) != 0) {
      ::close(deviceFd);
      deviceFd = openDevice(options.devicePath, O_WRONLY, options.expectedRdev, &identityMismatch);
      direct = false;
      if (deviceFd < 0) {
        result.error = identityMismatch
                           ? QCoreApplication::translate("lufus", "Device identity mismatch: %1")
                                 .arg(options.devicePath)
                           : QCoreApplication::translate("lufus::SecureErase",
                                                         "Failed to open device for writing: %1")
                                 .arg(systemError(options.devicePath));
        return result;
      }
    }
  }

  int randomFd = -1;
  //--- Буфер выровнен на сектор (posix_memalign): нужен для O_DIRECT, а также
  //    безопасен в буферном режиме. Блок 1 МиБ — отмена проверяется чаще.
  //    В буферном режиме и в тестах используем заданный blockSize ---
  const quint64 blockBytes = direct ? quint64(1024 * 1024) : options.blockSize;
  void *raw = nullptr;
  if (::posix_memalign(&raw, 4096, size_t(blockBytes)) != 0 || raw == nullptr) {
    result.error = QCoreApplication::translate("lufus::SecureErase", "Failed to allocate the erase buffer");
    ::close(deviceFd);
    return result;
  }
  char *buffer = static_cast<char *>(raw);
  if (options.randomData) {
    randomFd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (randomFd < 0) {
      result.error = systemError(QCoreApplication::translate("lufus::SecureErase",
                                                             "Failed to open random data source"));
      ::free(raw);
      ::close(deviceFd);
      return result;
    }
  } else {
    std::memset(buffer, 0, size_t(blockBytes));
  }

  quint64 done = 0;
  while (done < result.bytesTotal) {
    if (cancelled()) {
      result.cancelled = true;
      break;
    }
    const quint64 remaining = result.bytesTotal - done;
    const quint64 chunk = qMin(blockBytes, remaining);
    if (options.randomData && !readAll(randomFd, buffer, qsizetype(chunk), &result.error)) {
      break;
    }
    if (!writeAll(deviceFd, buffer, qsizetype(chunk), &result.error)) {
      break;
    }
    done += chunk;
    if (progress) {
      progress(done, result.bytesTotal);
    }
  }

  if (randomFd >= 0) {
    ::close(randomFd);
  }

  result.bytesWritten = done;

  //--- При O_DIRECT сбрасывать нечего; при буферном режиме и отмене не ждём
  //    сброса многогигабайтного кэша — цель стирания лишь уничтожить данные.
  //    fsync только при нормальном завершении буферного варианта ---
  if (result.error.isEmpty() && !result.cancelled && !direct) {
    if (::fsync(deviceFd) != 0 && errno != EINVAL && errno != EROFS) {
      result.error = systemError(QCoreApplication::translate("lufus::SecureErase",
                                                             "Failed to flush data to device"));
    }
  }
  ::free(raw);
  ::close(deviceFd);

  result.ok = result.error.isEmpty() && !result.cancelled;
  return result;
}

} // namespace lufus
