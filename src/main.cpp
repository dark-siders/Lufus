//--- Точка входа: разбор аргументов, запуск окна или привилегированного воркера ---
#include "core/DeviceEnumerator.h"
#include "core/ErrorLog.h"
#include "core/Job.h"
#include "core/BlockChecker.h"
#include "core/MountInfo.h"
#include "core/RawWriter.h"
#include "core/SystemDiskFilter.h"
#include "core/Types.h"
#include "core/IsoWriter.h"
#include "lufus/LufusVersion.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include <unistd.h>

#include <atomic>
#include <iostream>
#include <string>
#include <thread>

namespace {

/// Закрывает дескриптор stdin, чтобы поток-наблюдатель отмены вышел из
/// std::getline по EOF. У std::cin нет close(), поэтому закрываем fd напрямую.
void closeStdinOnce()
{
  static bool closed = false;
  if (closed) {
    return;
  }
  closed = true;
  ::close(STDIN_FILENO);
}

/// Режим привилегированного процесса: задание приходит по stdin, отчёт — в stdout
///
/// Протокол: первой строкой приходит JSON-задание, дальше вход stdin остаётся
/// открытым — если придёт строка "cancel", запись прерывается. Отчёт идёт
/// в stdout построчно в виде JSON, поэтому важно, чтобы в stdout не писал
/// посторонний мусор (pkexec/polkit пишут в stderr).
int runPrivilegedWorker()
{
  std::ios::sync_with_stdio(false);

  //--- Задание читаем только первой строкой: readAll() ждал бы закрытия stdin ---
  std::string payloadLine;
  if (!std::getline(std::cin, payloadLine)) {
    QTextStream(stderr) << QStringLiteral("Задание не получено: пустой stdin");
    lufsus::ErrorLog::write(lufsus::LogLevel::Error,
                            QStringLiteral("Задание не получено: пустой stdin"));
    return 2;
  }

  const QString payload = QString::fromStdString(payloadLine).trimmed();
  if (payload.isEmpty()) {
    QTextStream(stderr) << QStringLiteral("Задание не получено: пустой stdin");
    lufsus::ErrorLog::write(lufsus::LogLevel::Error,
                            QStringLiteral("Задание не получено: пустой stdin"));
    return 2;
  }

  QString error;
  const lufsus::WriteJob job = lufsus::WriteJob::fromJson(payload, &error);
  if (!error.isEmpty()) {
    QTextStream(stderr) << error;
    lufsus::ErrorLog::write(lufsus::LogLevel::Error, error);
    return 2;
  }

  //--- Наблюдатель отмены: ждём строку "cancel" на том же stdin ---
  std::atomic<bool> cancelRequested{false};
  std::thread cancelWatcher([&cancelRequested]() {
    std::string line;
    while (std::getline(std::cin, line)) {
      if (line.find("cancel") != std::string::npos) {
        cancelRequested.store(true);
        return;
      }
    }
  });

  QTextStream output(stdout);
  QJsonObject event;

  if (job.mode == lufsus::WriteMode::DdRaw) {
    //--- Режим DD: копируем образ блоками, затем по требованию читаем носитель обратно ---
    lufsus::RawWriter::Options options;
    options.imagePath = job.imagePath;
    options.devicePath = job.devicePath;
    options.verify = job.verifyAfterWrite;

    const lufsus::RawWriter::Limits limits = lufsus::RawWriter::checkLimits(options);
    if (!limits.error.isEmpty()) {
      lufsus::ErrorLog::write(lufsus::LogLevel::Error, limits.error);
      event.insert(QStringLiteral("event"), QStringLiteral("error"));
      event.insert(QStringLiteral("message"), limits.error);
      event.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
      output.flush();
      closeStdinOnce();
      cancelWatcher.join();
      return 3;
    }

    QElapsedTimer timer;
    timer.start();

    const lufsus::RawWriter::Result result = lufsus::RawWriter::run(
        options, [&output, &job, &timer](quint64 done, quint64 total) {
          QJsonObject progress;
          progress.insert(QStringLiteral("event"), QStringLiteral("progress"));
          progress.insert(QStringLiteral("stage"), QStringLiteral("writing"));
          progress.insert(QStringLiteral("done"), double(done));
          progress.insert(QStringLiteral("total"), double(total));
          progress.insert(QStringLiteral("speed"), double(done * 1000 / quint64(qMax<qint64>(1, timer.elapsed()))));
          progress.insert(QStringLiteral("device"), job.devicePath);
          output << QString::fromUtf8(QJsonDocument(progress).toJson(QJsonDocument::Compact)) << Qt::endl;
          output.flush();
        },
        [&cancelRequested]() { return cancelRequested.load(); });

    event.insert(QStringLiteral("event"), result.error.isEmpty() ? QStringLiteral("done")
                                                                : QStringLiteral("error"));
    event.insert(QStringLiteral("written"), double(result.bytesWritten));
    event.insert(QStringLiteral("total"), double(result.bytesTotal));
    event.insert(QStringLiteral("verified"), result.verified);
    event.insert(QStringLiteral("elapsed"), double(timer.elapsed()));
    event.insert(QStringLiteral("device"), job.devicePath);
    if (!result.error.isEmpty()) {
      event.insert(QStringLiteral("message"), result.error);
    }
    output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
    closeStdinOnce();
    cancelWatcher.join();

    if (!result.error.isEmpty()) {
      lufsus::ErrorLog::write(lufsus::LogLevel::Error, result.error);
    }
    return result.error.isEmpty() ? 0 : 4;
  }

  //--- Ревалидация задания в привилегированном процессе ---
  QString revalError;
  if (!QFileInfo::exists(job.imagePath)) {
    revalError = QCoreApplication::translate("main", "Image not found: %1").arg(job.imagePath);
  } else if (!QFileInfo::exists(job.devicePath)) {
    revalError = QCoreApplication::translate("main", "Device not found: %1").arg(job.devicePath);
  } else if (!job.devicePath.startsWith(QLatin1String("/dev/"))) {
    revalError = QCoreApplication::translate("main", "Invalid device path: %1").arg(job.devicePath);
  }

  // Проверка, что это не системный носитель
  const lufsus::DeviceEnumerator::Result devResult =
      lufsus::DeviceEnumerator::probeDevices({});
  const QList<lufsus::MountEntry> mounts = lufsus::MountInfo::read();
  for (const lufsus::DeviceInfo &dev : devResult.devices) {
    if (dev.path == job.devicePath) {
      const lufsus::DeviceAssessment assessment =
          lufsus::SystemDiskFilter::assess(dev, mounts);
      if (assessment.isForbidden()) {
        revalError = QCoreApplication::translate("main", "Write forbidden: %1").arg(assessment.reason);
        break;
      }
    }
  }

  if (!revalError.isEmpty()) {
    lufsus::ErrorLog::write(lufsus::LogLevel::Error, revalError);
    event.insert(QStringLiteral("event"), QStringLiteral("error"));
    event.insert(QStringLiteral("message"), revalError);
    event.insert(QStringLiteral("device"), job.devicePath);
    output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
    closeStdinOnce();
    cancelWatcher.join();
    return 5;
  }

  //--- Режим ISO: используем IsoWriter ---
  const lufsus::IsoWriter::Result result = lufsus::IsoWriter::run(
      job,
      [&output, &job](const lufsus::IsoWriter::Stage &stage) {
        QJsonObject progress;
        progress.insert(QStringLiteral("event"), QStringLiteral("progress"));
        progress.insert(QStringLiteral("stage"), [stage]() {
          if (stage.percent < 10) return QStringLiteral("analysing");
          if (stage.percent < 20) return QStringLiteral("unmounting");
          if (stage.percent < 30) return QStringLiteral("partition_table");
          if (stage.percent < 50) return QStringLiteral("filesystem");
          if (stage.percent < 70) return QStringLiteral("copying");
          if (stage.percent < 90) return QStringLiteral("mounting");
          if (stage.percent < 95) return QStringLiteral("finalising");
          return QStringLiteral("done");
        }());
        progress.insert(QStringLiteral("done"), double(stage.percent));
        progress.insert(QStringLiteral("total"), double(100));
        progress.insert(QStringLiteral("speed"), double(0));
        progress.insert(QStringLiteral("message"), stage.message);
        progress.insert(QStringLiteral("device"), job.devicePath);
        output << QString::fromUtf8(QJsonDocument(progress).toJson(QJsonDocument::Compact)) << Qt::endl;
        output.flush();
      },
      [&cancelRequested]() { return cancelRequested.load(); }
  );

  event.insert(QStringLiteral("event"), result.error.isEmpty() ? QStringLiteral("done")
                                                              : QStringLiteral("error"));
  event.insert(QStringLiteral("written"), double(result.bytesWritten));
  event.insert(QStringLiteral("total"), double(result.bytesWritten));
  event.insert(QStringLiteral("verified"), false);
  event.insert(QStringLiteral("elapsed"), double(0));
  event.insert(QStringLiteral("device"), job.devicePath);
  if (!result.error.isEmpty()) {
    event.insert(QStringLiteral("message"), result.error);
  }
  output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
  output.flush();
  closeStdinOnce();
  cancelWatcher.join();

  if (!result.error.isEmpty()) {
    lufsus::ErrorLog::write(lufsus::LogLevel::Error, result.error);
  }
  return result.error.isEmpty() ? 0 : 4;
}

/// Диагностика: печать реальных накопителей и решения защиты, без запуска окна
int runDeviceList(bool includeInternal)
{
  lufsus::DeviceEnumerator::Options options;
  options.includeInternal = includeInternal;

  const lufsus::DeviceEnumerator::Result result = lufsus::DeviceEnumerator::probeDevices(options);
  const QList<lufsus::MountEntry> mounts = lufsus::MountInfo::read();

  QTextStream output(stdout);
  if (!result.error.isEmpty()) {
    output << QStringLiteral("Ошибка опроса: ") << result.error << Qt::endl;
  }
  if (result.devices.isEmpty()) {
    output << QStringLiteral("Накопители не найдены") << Qt::endl;
    return 1;
  }

  for (const lufsus::DeviceInfo &device : result.devices) {
    const lufsus::DeviceAssessment assessment = lufsus::SystemDiskFilter::assess(device, mounts);

    output << device.path << Qt::endl;
    output << QStringLiteral("  название:     ") << device.displayName() << Qt::endl;
    output << QStringLiteral("  размер:       ") << lufsus::formatSize(device.size) << Qt::endl;
    output << QStringLiteral("  интерфейс:    ")
           << (device.bus.isEmpty() ? device.transport
                                    : QStringLiteral("%1/%2").arg(device.transport, device.bus))
           << QStringLiteral("  maj:min ") << device.majorMinor << Qt::endl;
    output << QStringLiteral("  разметка:     ")
           << (device.partitionScheme.isEmpty() ? QStringLiteral("нет") : device.partitionScheme)
           << Qt::endl;
    output << QStringLiteral("  разделы:      ")
           << (device.partitionPaths.isEmpty() ? QStringLiteral("нет")
                                               : device.partitionPaths.join(QStringLiteral(", ")))
           << Qt::endl;
    output << QStringLiteral("  точки монтир.: ")
           << (device.mountPoints.isEmpty() ? QStringLiteral("нет")
                                             : device.mountPoints.join(QStringLiteral(", ")))
           << Qt::endl;
    output << QStringLiteral("  решение:      ")
           << (assessment.risk == lufsus::DeviceRisk::Safe
                   ? QStringLiteral("можно писать")
                   : (assessment.isForbidden() ? QStringLiteral("ЗАПРЕЩЕНО — ") : QStringLiteral("спросить — "))
                         + assessment.reason)
           << Qt::endl;
  }

  return 0;
}

/// Диагностика проверки носителя: карта блоков в текстовом виде, без запуска окна
int runBlockCheck(const QString &devicePath, bool destructive)
{
  if (devicePath.isEmpty()) {
    QTextStream(stderr) << QStringLiteral("Не указан носитель для проверки");
    return 2;
  }

  lufsus::BlockChecker::Options options;
  options.devicePath = devicePath;
  options.destructive = destructive;

  QTextStream output(stdout);
  const lufsus::BlockChecker::Result result = lufsus::BlockChecker::run(
      options, [&output](quint64 checked, quint64 total, quint64 bad) {
        output << QStringLiteral("  проверено %1 из %2, битых %3")
                      .arg(checked)
                      .arg(total)
                      .arg(bad)
               << QStringLiteral("\r")
               << Qt::flush;
      });

  output << Qt::endl;
  if (!result.error.isEmpty()) {
    QTextStream(stderr) << result.error << Qt::endl;
    return 1;
  }

  output << QStringLiteral("Носитель:   %1").arg(devicePath) << Qt::endl;
  output << QStringLiteral("Размер:     %1").arg(lufsus::formatSize(result.deviceSize)) << Qt::endl;
  output << QStringLiteral("Блок:       %1").arg(lufsus::formatSize(result.blockSize)) << Qt::endl;
  output << QStringLiteral("Блоков:     %1, проверено %2, битых %3")
                .arg(result.blocksTotal)
                .arg(result.blocksChecked)
                .arg(result.blocksBad)
         << Qt::endl;
  output << QStringLiteral("Режим:      %1")
                .arg(result.destructive ? QStringLiteral("разрушающий") : QStringLiteral("только чтение"))
         << Qt::endl;
  if (!result.badBlocks.isEmpty()) {
    QStringList offsets;
    for (int i = 0; i < qMin(16, result.badBlocks.size()); ++i) {
      offsets << QString::number(result.badBlocks.at(i) * result.blockSize);
    }
    output << QStringLiteral("Смещения:   %1%2")
                  .arg(offsets.join(QStringLiteral(", ")),
                       result.badBlocks.size() > 16 ? QStringLiteral(", …") : QString())
           << Qt::endl;
  }

  if (result.blocksBad > 0) {
    //--- Явный контекст через QCoreApplication::translate, как во всём ядре:
    //     локальный tr() lupdate не связывает с контекстом и пропускает ---
    lufsus::ErrorLog::write(lufsus::LogLevel::Warning,
                            QCoreApplication::translate("main", "Найдено битых блоков: %1")
                                .arg(result.blocksBad));
  }

  return result.blocksBad == 0 ? 0 : 5;
}

} // namespace

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  QCoreApplication::setOrganizationName(QStringLiteral("lufsus"));
  QCoreApplication::setApplicationName(QStringLiteral(LUFUS_APP_NAME));
  QCoreApplication::setApplicationVersion(QStringLiteral(LUFUS_VERSION_STRING));
  QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/usb-drive.svg")));

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("Нативная утилита записи ISO и IMG-образов на USB-накопители."));
  parser.addHelpOption();
  parser.addVersionOption();

  const QCommandLineOption demoOption(
      {QStringLiteral("d"), QStringLiteral("demo-devices")},
      QStringLiteral("Демонстрационный список накопителей вместо реального опроса."));
  const QCommandLineOption workerOption(
      {QStringLiteral("w"), QStringLiteral("privileged-worker")},
      QStringLiteral("Привилегированный режим: читает задание из stdin, выполняет запись."));
  const QCommandLineOption listOption(
      QStringLiteral("list-devices"),
      QStringLiteral("Напечатать найденные накопители и решение защиты, окно не запускать."));
  const QCommandLineOption allOption(
      QStringLiteral("all-devices"),
      QStringLiteral("В списке накопителей показывать и внутренние диски."));
  const QCommandLineOption checkOption(
      QStringLiteral("block-check"),
      QStringLiteral("Проверить носитель на битые блоки и напечатать карту, окно не запускать."),
      QStringLiteral("path"));
  const QCommandLineOption checkWriteOption(
      QStringLiteral("block-check-write"),
      QStringLiteral("Проверка с перезаписью блоков: содержимое носителя будет стёрто."));

  const QCommandLineOption styleOption(
      QStringLiteral("no-stylesheet"),
      QStringLiteral("Не применять собственный стиль оформления."));

  const QCommandLineOption logDirOption(
      QStringLiteral("log-dir"),
      QStringLiteral("Каталог для файлов журнала (GUI передаёт его воркеру под root)."),
      QStringLiteral("dir"));

  parser.addOption(demoOption);
  parser.addOption(workerOption);
  parser.addOption(listOption);
  parser.addOption(allOption);
  parser.addOption(checkOption);
  parser.addOption(checkWriteOption);
  parser.addOption(styleOption);
  parser.addOption(logDirOption);
  parser.process(app);

  //--- Файловый журнал и обработчики аварий: до разветвления режимов, чтобы
  //     и воркер, и утилиты диагностики, и окно писали в файл. Каталог явно
  //     берём из --log-dir: pkexec чистит окружение, и под root стандартный
  //     путь превратился бы в /root/.local/share, недоступный пользователю ---
  lufsus::ErrorLog::Options logOptions;
  logOptions.directoryOverride = parser.value(logDirOption);
  logOptions.privilegedProcess = parser.isSet(workerOption);
  lufsus::ErrorLog::initialize(logOptions);

  if (parser.isSet(workerOption)) {
    return runPrivilegedWorker();
  }

  if (parser.isSet(listOption)) {
    return runDeviceList(parser.isSet(allOption));
  }

  if (parser.isSet(checkOption)) {
    return runBlockCheck(parser.value(checkOption), parser.isSet(checkWriteOption));
  }

  if (!parser.isSet(styleOption)) {
    QFile styleSheet(QStringLiteral(":/styles/lufus.qss"));
    if (styleSheet.open(QIODevice::ReadOnly | QIODevice::Text)) {
      app.setStyleSheet(QString::fromUtf8(styleSheet.readAll()));
    } else {
      const QString message =
          QStringLiteral("не удалось открыть :/styles/lufus.qss: ") + styleSheet.errorString();
      qWarning() << "lufus:" << message;
      lufsus::ErrorLog::write(lufsus::LogLevel::Warning, message);
    }
  }

  lufsus::MainWindow window(parser.isSet(demoOption), nullptr, parser.isSet(allOption));
  window.show();

  return app.exec();
}