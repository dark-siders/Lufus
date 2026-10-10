#include "core/BlockChecker.h"

#include "core/RawWriter.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

namespace lufsus {

namespace {
QString systemError(const QString &what)
{
  return QStringLiteral("%1: %2").arg(what, QString::fromLocal8Bit(std::strerror(errno)));
}

constexpr quint64 kDefaultBlockSize = 1ull << 20;

} // namespace

int BlockChecker::cellForBlock(quint64 blockIndex, quint64 blocksTotal, int cells)
{
  if (blocksTotal == 0 || cells <= 0) {
    return 0;
  }
  const quint64 cell = blockIndex * quint64(cells) / blocksTotal;
  return int(qBound<quint64>(cell, 0, quint64(cells - 1)));
}

quint64 BlockChecker::detectDeviceSize(const QString &devicePath)
{
  return RawWriter::deviceSize(devicePath);
}

BlockChecker::Result BlockChecker::run(const Options &options,
                                       const ProgressFn &progress,
                                       const CancelFn &cancelled)
{
  Result result;
  result.blockSize = options.blockSize > 0 ? options.blockSize : kDefaultBlockSize;
  result.columns = qMax(1, options.columns);
  result.rows = qMax(1, options.rows);
  result.destructive = options.destructive;

  if (options.devicePath.isEmpty()) {
    result.error = QCoreApplication::translate("lufsus::BlockChecker", "No device selected");
    return result;
  }

  result.deviceSize = options.deviceSize > 0 ? options.deviceSize : detectDeviceSize(options.devicePath);
  if (result.deviceSize == 0) {
    result.error = QCoreApplication::translate("lufsus::BlockChecker", "Failed to determine device size: %1").arg(options.devicePath);
    return result;
  }

  result.blocksTotal = result.deviceSize / result.blockSize;
  if (result.blocksTotal == 0) {
    result.error = QCoreApplication::translate("lufsus::BlockChecker", "Device is smaller than a single block to check");
    return result;
  }
  result.cellBad = QVector<bool>(result.columns * result.rows, false);

  const int threadCount =
      qBound(1, options.threads > 0 ? options.threads : 4, int(qMin<quint64>(result.blocksTotal, 32)));

  QElapsedTimer timer;
  timer.start();

  std::atomic<quint64> nextBlock{0};
  std::atomic<quint64> checked{0};
  std::atomic<quint64> bad{0};
  std::atomic<bool> stop{false};
  std::mutex mutex;
  std::vector<QVector<quint64>> threadBad(threadCount);

  //--- Образец для разрушающего режима: заметный, но не забивающий кэш носителя ---
  std::vector<unsigned char> pattern(4096, 0xA5);
  for (size_t i = 0; i < pattern.size(); i += 512) {
    pattern[i] = unsigned(char(0x5A ^ (i & 0xFF)));
  }

  auto worker = [&](int slot) {
    const int fd = ::open(QFile::encodeName(options.devicePath).constData(),
                          options.destructive ? O_RDWR : O_RDONLY);
    if (fd < 0) {
      stop.store(true);
      std::lock_guard<std::mutex> guard(mutex);
      if (result.error.isEmpty()) {
        result.error = QCoreApplication::translate("lufsus::BlockChecker", "Failed to open device: %1").arg(systemError(options.devicePath));
      }
      return;
    }

    std::vector<unsigned char> buffer(size_t(result.blockSize));

    for (;;) {
      if (stop.load() || (cancelled && cancelled())) {
        break;
      }

      const quint64 index = nextBlock.fetch_add(1);
      if (index >= result.blocksTotal) {
        break;
      }

      const off_t offset = off_t(index * result.blockSize);
      bool failed = false;

      if (options.destructive) {
        //--- Записываем образец блоками по 4 МиБ, затем читаем обратно ---
        for (quint64 written = 0; written < result.blockSize && !failed;) {
          const size_t chunk = size_t(qMin<quint64>(result.blockSize - written, pattern.size()));
          const ssize_t writtenBytes =
              ::pwrite(fd, pattern.data(), chunk, offset + off_t(written));
          if (writtenBytes < 0) {
            if (errno == EINTR) {
              continue;
            }
            failed = true;
            break;
          }
          written += quint64(writtenBytes);
        }

        if (!failed) {
          for (quint64 read = 0; read < result.blockSize && !failed;) {
            const size_t chunk = size_t(qMin<quint64>(result.blockSize - read, pattern.size()));
            const ssize_t readBytes = ::pread(fd, buffer.data() + read, chunk, offset + off_t(read));
            if (readBytes < 0) {
              if (errno == EINTR) {
                continue;
              }
              failed = true;
              break;
            }
            if (readBytes == 0 || std::memcmp(buffer.data() + read, pattern.data(), size_t(readBytes)) != 0) {
              failed = true;
              break;
            }
            read += quint64(readBytes);
          }
        }
      } else {
        quint64 done = 0;
        while (done < result.blockSize) {
          const ssize_t readBytes =
              ::pread(fd, buffer.data() + done, size_t(result.blockSize - done), offset + off_t(done));
          if (readBytes < 0) {
            if (errno == EINTR) {
              continue;
            }
            failed = true;
            break;
          }
          if (readBytes == 0) {
            failed = true;
            break;
          }
          done += quint64(readBytes);
        }
      }

      checked.fetch_add(1);
      if (failed) {
        bad.fetch_add(1);
        threadBad[size_t(slot)].append(index);
      }
    }

    ::close(fd);
  };

  std::vector<std::thread> workers;
  workers.reserve(size_t(threadCount));
  for (int i = 0; i < threadCount; ++i) {
    workers.emplace_back(worker, i);
  }

  //--- Отдельный поток следит за прогрессом и отменой: он не трогает носитель ---
  std::atomic<bool> watching{true};
  std::thread watcher([&]() {
    while (watching.load()) {
      if (progress) {
        progress(checked.load(), result.blocksTotal, bad.load());
      }
      if (cancelled && cancelled()) {
        stop.store(true);
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
    }
  });

  for (std::thread &thread : workers) {
    thread.join();
  }
  watching.store(false);
  watcher.join();

  if (progress) {
    progress(checked.load(), result.blocksTotal, bad.load());
  }

  result.blocksChecked = checked.load();
  result.blocksBad = bad.load();
  result.cancelled = cancelled && cancelled();
  const qint64 elapsed = timer.elapsed();
  result.bytesPerSecond = elapsed > 0 ? result.blocksChecked * result.blockSize * 1000 / quint64(elapsed) : 0;

  for (const QVector<quint64> &blocks : threadBad) {
    result.badBlocks += blocks;
  }
  std::sort(result.badBlocks.begin(), result.badBlocks.end());

  for (const quint64 index : result.badBlocks) {
    result.cellBad[cellForBlock(index, result.blocksTotal, result.columns * result.rows)] = true;
  }

  //--- Хвост носителя короче блока намеренно не проверяется: blocksTotal считается целыми блоками ---
  return result;
}

} // namespace lufsus
