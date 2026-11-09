//--- Точка входа: разбор аргументов, запуск окна или привилегированного воркера ---
#include "cli/CliOptions.h"
#include "cli/CliRunner.h"
#include "core/DeviceEnumerator.h"
#include "core/ErrorLog.h"
#include "core/Job.h"
#include "core/BlockChecker.h"
#include "core/MountInfo.h"
#include "core/RawWriter.h"
#include "core/SecureErase.h"
#include "core/SystemDiskFilter.h"
#include "core/TranslationManager.h"
#include "core/Types.h"
#include "core/IsoWriter.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WindowsToGoWriter.h"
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
#include <QStringList>
#include <QTextStream>

#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <memory>
#include <poll.h>
#include <string>
#include <thread>

namespace {

/// Грубый просмотр argv ДО создания объекта приложения.
///
/// Привилегированный воркер запускается через pkexec, который чистит окружение:
/// дисплея и XDG_RUNTIME_DIR нет, и QApplication упал бы ещё до разбора
/// аргументов («Could not load the Qt platform plugin»), даже не дойдя до
/// режима воркера. Поэтому форму приложения — QApplication или headless
/// QCoreApplication — выбираем по аргументам командной строки заранее.
///
/// Значения опций при просмотре пропускаются, чтобы не принять их за флаги,
/// а просмотр останавливается на «--»: всё после него — позиционные аргументы.
bool isHeadlessInvocation(int argc, char *argv[])
{
  //--- Полный CLI-режим записи тоже headless: окно и графическая платформа
  //    ему не нужны, а под pkexec дисплея вообще нет ---
  if (lufus::CliOptions::isInvocation(argc, argv)) {
    return true;
  }
  const QStringList headlessFlags = {
      QStringLiteral("--privileged-worker"), QStringLiteral("-w"),
      QStringLiteral("--list-devices"),
      QStringLiteral("--block-check"),       QStringLiteral("--block-check-write"),
      QStringLiteral("--help"),              QStringLiteral("-h"),
      QStringLiteral("--version"),           QStringLiteral("-v"),
  };
  const QStringList valueFlags = {QStringLiteral("--log-dir"),
                                  QStringLiteral("--worker-path"),
                                  QStringLiteral("--block-check")};

  for (int i = 1; i < argc; ++i) {
    const QString arg = QString::fromLocal8Bit(argv[i]);
    if (arg == QLatin1String("--")) {
      break;
    }
    //--- Сначала флаги: --block-check одновременно есть и в списках флагов,
    //     и в опциях со значением, и пропуск значения не должен мешать
    //     распознать режим (иначе --block-check без дисплея падал бы на
    //     создании QApplication) ---
    if (headlessFlags.contains(arg)) {
      return true;
    }
    if (valueFlags.contains(arg)) {
      ++i;   // значение опции — это не опция
      continue;
    }
  }
  return false;
}

/// Строка синтаксиса одной опции: «-d, --demo-devices», «--block-check <path>».
QString optionUsage(const QCommandLineOption &option)
{
  QStringList names;
  for (const QString &name : option.names()) {
    names << (name.size() == 1 ? QStringLiteral("-") + name : QStringLiteral("--") + name);
  }
  QString usage = names.join(QStringLiteral(", "));
  if (!option.valueName().isEmpty()) {
    usage += QStringLiteral(" <") + option.valueName() + QStringLiteral(">");
  }
  return usage;
}

/// Полная справка: синтаксис, все опции с описаниями, примеры.
///
/// Описания берутся из самих QCommandLineOption — справка не расходится
/// с опциями. Стандартный helpText QCommandLineParser не умеет секцию
/// примеров, поэтому текст собирается здесь.
QString buildHelpText(const QList<QCommandLineOption> &options)
{
  QString text;
  QTextStream out(&text);

  out << QStringLiteral("lufus ")
      << QStringLiteral(LUFUS_VERSION_STRING)
      << QStringLiteral(" — нативная утилита записи ISO/IMG-образов на USB-накопители\n\n");
  out << QStringLiteral("Синтаксис:\n  lufus [опции]\n\n");

  //--- Колонка опций выравнивается по самой длинной ---
  int width = 0;
  for (const QCommandLineOption &option : options) {
    width = qMax(width, optionUsage(option).size());
  }
  width = qMax(width, QStringLiteral("-w, --privileged-worker").size());

  out << QStringLiteral("Опции:\n");
  out << QStringLiteral("  ") << QString(QStringLiteral("-h, --help")).leftJustified(width)
      << QStringLiteral("  Показать эту справку и выйти\n");
  out << QStringLiteral("  ") << QString(QStringLiteral("-v, --version")).leftJustified(width)
      << QStringLiteral("  Показать версию и выйти\n");
  for (const QCommandLineOption &option : options) {
    out << QStringLiteral("  ") << optionUsage(option).leftJustified(width)
        << QStringLiteral("  ") << option.description() << QStringLiteral("\n");
  }

  out << QStringLiteral(R"(
Примеры:
  lufus
      Открыть графическое окно
  lufus --demo-devices
      Окно с демонстрационным списком накопителей (без опроса системы)
  lufus --list-devices
      Напечатать накопители и решение защиты, окно не запускать
  lufus --list-devices --all-devices
      То же и внутренние диски
  lufus --block-check /dev/sdX
      Проверить носитель на битые блоки (только чтение)
  lufus --block-check /dev/sdX --block-check-write
      Разрушающая проверка: содержимое носителя будет перезаписано
  echo '{"mode":"dd","imagePath":"/path/image.img","devicePath":"/dev/sdX"}' \
    | pkexec lufus --privileged-worker
      Запись извне без GUI (для автоматизации, формат описан в docs/usage.md)

Запись без GUI (полный CLI):
  lufus --device /dev/sdX --image /path/image.iso --mode iso \
        --fs fat32 --scheme gpt --target uefi --label LINUX --yes
      Распаковать ISO на носитель (GPT + UEFI + FAT32)
  lufus --device /dev/sdX --image /path/image.iso --mode dd --yes
      Побайтовая запись образа (DD), с обратной проверкой
  lufus --device /dev/sdX --mode format --fs ntfs --label DATA --yes
      Non bootable: разметка и NTFS без образа
  lufus --device /dev/sdX --mode erase --erase-random --yes
      Безопасное стирание носителя случайными данными
  lufus --device /dev/sdX --image win11.iso --mode wtg \
        --wim-index 2 --wtg-user User --yes
      Windows To Go: редакция 2 из install.wim, локальная учётка User
  lufus --image win11.iso --list-editions
      Показать редакции в Windows-образе и выйти
  lufus --device /dev/sdX --image image.iso --mode iso --dry-run
      Подготовить и напечатать задание, ничего не записывая
  lufus --device /dev/sdX --image image.iso --mode iso --json --quiet --yes
      Машиночитаемые JSON-события для сценариев и CI
  lufus --help
      Полная справка по всем опциям CLI

Коды выхода: 0 — успех, 1 — аргументы, 2 — образ/задание, 3 — лимиты,
4 — ошибка записи, 5 — защита носителя, 130 — отмена.

Файлы журнала: ~/.local/share/lufus/logs/
Документация:  man lufus, docs/usage.md в репозитории
)");

  out.flush();
  return text;
}

/// Читает одну строку из stdin напрямую, без буфера std::cin.
///
/// Воркер читает fd 0 дважды: сначала JSON-задание, потом — команду отмены в
/// отдельном потоке. Если строку задания брать через std::cin, его внутренний
/// буфер может заодно «съесть» короткий cancel, пришедший сразу за заданием,
/// и отмена молча потеряется. Чтение по одному байту ничего лишнего не берёт.
/// Возвращает false на EOF или ошибке; строка возвращается без '\n'.
bool readStdinLine(std::string *line)
{
  line->clear();
  char character = '\0';
  while (true) {
    const ssize_t got = ::read(STDIN_FILENO, &character, 1);
    if (got < 0) {
      if (errno == EINTR) {
        continue;
      }
      return false;
    }
    if (got == 0) {
      return !line->empty();   //--- EOF: незаконченная строка тоже пригодна ---
    }
    if (character == '\n') {
      return true;
    }
    line->push_back(character);
    if (line->size() > 1024 * 1024) {
      return false;            //--- защита от мусора вместо задания ---
    }
  }
}

/// Режим привилегированного процесса: задание приходит по stdin, отчёт — в stdout
///
/// Протокол: первой строкой приходит JSON-задание, дальше вход stdin остаётся
/// открытым — если придёт строка "cancel", запись прерывается. Отчёт идёт
/// в stdout построчно в виде JSON, поэтому важно, чтобы в stdout не писал
/// посторонний мусор (pkexec/polkit пишут в stderr).
int runPrivilegedWorker()
{
  //--- Вспомогательная: отправить JSON-ошибку и выйти с кодом ---
  auto sendErrorAndExit = [](const QString &msg, int code) -> int {
    lufus::ErrorLog::write(lufus::LogLevel::Error, msg);
    QJsonObject event;
    event.insert(QStringLiteral("event"), QStringLiteral("error"));
    event.insert(QStringLiteral("message"), msg);
    const QByteArray json = QJsonDocument(event).toJson(QJsonDocument::Compact);
    ::fwrite(json.constData(), 1, json.size(), stdout);
    ::fputc('\n', stdout);
    ::fflush(stdout);
    ::fwrite(msg.toUtf8().constData(), 1, msg.toUtf8().size(), stderr);
    ::fputc('\n', stderr);
    ::fflush(stderr);
    return code;
  };

  //--- Задание читаем только первой строкой: readAll() ждал бы закрытия stdin ---
  std::string payloadLine;
  if (!readStdinLine(&payloadLine)) {
    return sendErrorAndExit(QStringLiteral("Задание не получено: пустой stdin"), 2);
  }

  const QString payload = QString::fromStdString(payloadLine).trimmed();
  if (payload.isEmpty()) {
    return sendErrorAndExit(QStringLiteral("Задание не получено: пустой stdin"), 2);
  }

  QString error;
  lufus::WriteJob job = lufus::WriteJob::fromJson(payload, &error);
  if (!error.isEmpty()) {
    return sendErrorAndExit(error, 2);
  }

  //--- Наблюдатель отмены: ждём строку "cancel" на том же stdin.
  //    Читаем через poll с паузой и останавливаем по флагу: зависший read()
  //    не разблокируется закрытием дескриптора из другого потока — владение fd
  //    между потоками по POSIX неопределённо, а воркер после отчёта обязан
  //    дописать ошибку в журнал и завершиться, не дожидаясь закрытия stdin. ---
  std::atomic<bool> cancelRequested{false};
  std::atomic<bool> watcherStop{false};
  std::thread cancelWatcher([&cancelRequested, &watcherStop]() {
    std::string pending;
    while (!watcherStop.load()) {
      struct pollfd descriptor { STDIN_FILENO, POLLIN, 0 };
      const int ready = ::poll(&descriptor, 1, 200);
      if (ready < 0) {
        if (errno == EINTR) {
          continue;
        }
        break;
      }
      if (ready == 0) {
        continue;   //--- таймаут: просто проверяем флаг остановки ---
      }
      if ((descriptor.revents & (POLLHUP | POLLERR | POLLNVAL)) != 0) {
        break;      //--- родитель закрыл свой конец трубы ---
      }
      if ((descriptor.revents & POLLIN) == 0) {
        continue;
      }
      char buffer[256];
      const ssize_t got = ::read(STDIN_FILENO, buffer, sizeof(buffer));
      if (got <= 0) {
        break;      //--- EOF или ошибка чтения ---
      }
      pending.append(buffer, size_t(got));
      if (pending.find("cancel") != std::string::npos) {
        cancelRequested.store(true);
        return;
      }
      if (pending.size() > 4096) {
        pending.erase(0, pending.size() - 64);   //--- хвоста хватает для «cancel» ---
      }
    }
  });

  QTextStream output(stdout);
  QJsonObject event;

  //--- Ревалидация задания в привилегированном процессе (DD, ISO и форматирование).
  //    Политика жёсткая: всё, что не сошлось с перечислением блочных устройств
  //    или не является блочным узлом, — отказ. Молчаливой записи ниже по коду
  //    нет: раньше устройство вне enumeration просто пропускало assess и писалось ---
  QString revalError;
  const bool needsImage = job.mode != lufus::WriteMode::Format
                          && job.mode != lufus::WriteMode::Erase;
  if (needsImage && !QFileInfo::exists(job.imagePath)) {
    revalError = QCoreApplication::translate("main", "Image not found: %1").arg(job.imagePath);
  }

  //--- Канонический путь: симлинк (/dev/disk/by-id/…) резолвится заранее,
  //    чтобы имя из enumeration и реальный узел сравнивались наравне ---
  QString canonicalDevice;
  if (revalError.isEmpty()) {
    if (!job.devicePath.startsWith(QLatin1String("/dev/"))) {
      revalError = QCoreApplication::translate("main", "Invalid device path: %1").arg(job.devicePath);
    } else if (!QFileInfo::exists(job.devicePath)) {
      revalError = QCoreApplication::translate("main", "Device not found: %1").arg(job.devicePath);
    } else {
      canonicalDevice = QFileInfo(job.devicePath).canonicalFilePath();
      if (canonicalDevice.isEmpty()) {
        revalError = QCoreApplication::translate("main", "Cannot resolve device path: %1").arg(job.devicePath);
      } else if (!canonicalDevice.startsWith(QLatin1String("/dev/"))) {
        revalError = QCoreApplication::translate("main", "Device path escapes /dev: %1").arg(job.devicePath);
      }
    }
  }

  //--- Блочность: /dev/null, обычный файл или спецфайл с подходящим именем — отказ.
  //    Заодно запоминаем st_rdev: каждое дальнейшее открытие устройства сверяет
  //    свой st_rdev с этим значением — узел нельзя подменить между ревалидацией
  //    и записью (TOCTOU на уровне идентичности устройства) ---
  quint64 deviceRdev = 0;
  if (revalError.isEmpty()) {
    struct stat deviceStat {};
    if (::stat(QFile::encodeName(canonicalDevice).constData(), &deviceStat) != 0) {
      revalError = QCoreApplication::translate("main", "Device not found: %1").arg(job.devicePath);
    } else if (!S_ISBLK(deviceStat.st_mode)) {
      revalError = QCoreApplication::translate("main", "Not a block device: %1").arg(job.devicePath);
    } else {
      deviceRdev = quint64(deviceStat.st_rdev);
    }
  }

  //--- Проверка, что это не системный носитель. Внутренние диски перечисляем
  //    тоже (иначе системный NVMe просто отсутствует в списке и assess не
  //    вызывается): Forbidden остаётся жёстким отказом, RequiresConfirmation
  //    (запись на внутренний диск) GUI подтверждает до запуска воркера ---
  if (revalError.isEmpty()) {
    lufus::DeviceEnumerator::Options probeOptions;
    probeOptions.includeInternal = true;
    const lufus::DeviceEnumerator::Result devResult =
        lufus::DeviceEnumerator::probeDevices(probeOptions);
    if (!devResult.error.isEmpty()) {
      //--- lsblk упал: проверить носитель невозможно — отказ, а не запись вслепую ---
      revalError = QCoreApplication::translate("main", "Device probe failed: %1").arg(devResult.error);
    } else {
      const QList<lufus::MountEntry> mounts = lufus::MountInfo::read();
      const lufus::DeviceInfo *target = nullptr;
      for (const lufus::DeviceInfo &dev : devResult.devices) {
        if (dev.path == job.devicePath
            || QFileInfo(dev.path).canonicalFilePath() == canonicalDevice) {
          target = &dev;
          break;
        }
      }
      if (target == nullptr) {
        //--- Раздел, посторонний узел или устройство исчезло между выбором и
        //    записью — в обоих случаях отказ, а не «пишем и посмотрим» ---
        revalError = QCoreApplication::translate("main", "Device is not in the system disk list: %1")
                         .arg(job.devicePath);
      } else {
        const lufus::DeviceAssessment assessment =
            lufus::SystemDiskFilter::assess(*target, mounts);
        if (assessment.isForbidden()) {
          revalError = QCoreApplication::translate("main", "Write forbidden: %1").arg(assessment.reason);
        }
      }
    }
  }

  if (!revalError.isEmpty()) {
    lufus::ErrorLog::write(lufus::LogLevel::Error, revalError);
    event.insert(QStringLiteral("event"), QStringLiteral("error"));
    event.insert(QStringLiteral("message"), revalError);
    event.insert(QStringLiteral("device"), job.devicePath);
    output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
    watcherStop.store(true);
    cancelWatcher.join();
    return 5;
  }
  job.deviceRdev = deviceRdev;

  if (job.mode == lufus::WriteMode::DdRaw) {
    //--- Режим DD: копируем образ блоками, затем по требованию читаем носитель обратно ---
    lufus::RawWriter::Options options;
    options.imagePath = job.imagePath;
    options.devicePath = job.devicePath;
    options.expectedRdev = job.deviceRdev;
    options.verify = job.verifyAfterWrite;

    const lufus::RawWriter::Limits limits = lufus::RawWriter::checkLimits(options);
    if (!limits.error.isEmpty()) {
      lufus::ErrorLog::write(lufus::LogLevel::Error, limits.error);
      event.insert(QStringLiteral("event"), QStringLiteral("error"));
      event.insert(QStringLiteral("message"), limits.error);
      event.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
      output.flush();
      watcherStop.store(true);
      cancelWatcher.join();
      return 3;
    }

    QElapsedTimer timer;
    timer.start();

    const lufus::RawWriter::Result result = lufus::RawWriter::run(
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

    //--- Ошибку пишем в журнал сразу, до отчёта: если воркера в этот момент
    //    убьют (GUI закрылся, pkexec оборвал канал), причина всё равно останется ---
    if (!result.error.isEmpty()) {
      lufus::ErrorLog::write(lufus::LogLevel::Error, result.error);
    }

    //--- Отмена DD: образ записан частично. Размонтируем и обнуляем первые и
    //    последние 1 МиБ, чтобы носитель не выглядел загрузочным; строки
    //    чистки отдаём в журнал отдельными log-событиями ---
    if (result.cancelled && result.bytesWritten > 0) {
      QStringList cleanupLog;
      lufus::IsoWriter::cleanupCancelledWrite(job, &cleanupLog);
      for (const QString &line : cleanupLog) {
        QJsonObject logEvent;
        logEvent.insert(QStringLiteral("event"), QStringLiteral("log"));
        logEvent.insert(QStringLiteral("message"), line);
        logEvent.insert(QStringLiteral("device"), job.devicePath);
        output << QString::fromUtf8(QJsonDocument(logEvent).toJson(QJsonDocument::Compact)) << Qt::endl;
      }
      output.flush();
    }

    //--- Отмена DD раньше приходила как "done" (у RawWriter при отмене пустая
    //    ошибка), и GUI показывал «запись завершена успешно». Теперь — отдельное
    //    событие cancelled ---
    if (result.cancelled) {
      event.insert(QStringLiteral("event"), QStringLiteral("cancelled"));
    } else {
      event.insert(QStringLiteral("event"), result.error.isEmpty() ? QStringLiteral("done")
                                                                  : QStringLiteral("error"));
    }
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
    watcherStop.store(true);
    cancelWatcher.join();

    return result.cancelled || result.error.isEmpty() ? 0 : 4;
  }

  //--- Безопасное стирание: перезапись всего носителя нулями или random.
  //    Разметки и ФС после него не остаётся; разрушение подтверждает GUI
  //    до запуска воркера ---
  if (job.mode == lufus::WriteMode::Erase) {
    lufus::SecureErase::Options options;
    options.devicePath = job.devicePath;
    options.expectedRdev = job.deviceRdev;
    options.randomData = job.eraseRandom;

    QElapsedTimer timer;
    timer.start();

    const lufus::SecureErase::Result result = lufus::SecureErase::run(
        options,
        [&output, &job, &timer](quint64 done, quint64 total) {
          QJsonObject progress;
          progress.insert(QStringLiteral("event"), QStringLiteral("progress"));
          progress.insert(QStringLiteral("stage"),
                          lufus::writeStageKey(lufus::WriteStage::Erasing));
          progress.insert(QStringLiteral("done"), double(done));
          progress.insert(QStringLiteral("total"), double(total));
          progress.insert(QStringLiteral("speed"),
                          double(done * 1000 / quint64(qMax<qint64>(1, timer.elapsed()))));
          progress.insert(QStringLiteral("device"), job.devicePath);
          output << QString::fromUtf8(QJsonDocument(progress).toJson(QJsonDocument::Compact)) << Qt::endl;
          output.flush();
        },
        [&cancelRequested]() { return cancelRequested.load(); });

    //--- Ошибку пишем в журнал сразу, до отчёта (та же причина, что у DD) ---
    if (!result.error.isEmpty() && !result.cancelled) {
      lufus::ErrorLog::write(lufus::LogLevel::Error, result.error);
    }

    //--- Строки размонтирования отдаём в журнал отдельными событиями ---
    for (const QString &line : result.log) {
      QJsonObject logEvent;
      logEvent.insert(QStringLiteral("event"), QStringLiteral("log"));
      logEvent.insert(QStringLiteral("message"), line);
      logEvent.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(logEvent).toJson(QJsonDocument::Compact)) << Qt::endl;
    }
    output.flush();

    if (result.cancelled) {
      event.insert(QStringLiteral("event"), QStringLiteral("cancelled"));
    } else {
      event.insert(QStringLiteral("event"), result.error.isEmpty() ? QStringLiteral("done")
                                                                  : QStringLiteral("error"));
    }
    event.insert(QStringLiteral("written"), double(result.bytesWritten));
    event.insert(QStringLiteral("total"), double(result.bytesTotal));
    event.insert(QStringLiteral("verified"), false);
    event.insert(QStringLiteral("elapsed"), double(timer.elapsed()));
    event.insert(QStringLiteral("device"), job.devicePath);
    if (!result.error.isEmpty()) {
      event.insert(QStringLiteral("message"), result.error);
    }
    output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
    watcherStop.store(true);
    cancelWatcher.join();

    return result.cancelled || result.error.isEmpty() ? 0 : 4;
  }

  //--- Режим Windows To Go: GPT (ESP + NTFS), apply WIM на raw-раздел, BCD ---
  if (job.mode == lufus::WriteMode::WindowsToGo) {
    //--- Образ обязателен: по нему проверяются install.wim, размер содержимого
    //    и редакции. stagedWimPath — лишь кэш, который воркер перепроверяет. ---
    if (job.imagePath.isEmpty()) {
      const QString msg = QCoreApplication::translate("main",
          "Windows To Go requires a Windows installation image");
      lufus::ErrorLog::write(lufus::LogLevel::Error, msg);
      event.insert(QStringLiteral("event"), QStringLiteral("error"));
      event.insert(QStringLiteral("message"), msg);
      event.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
      output.flush();
      watcherStop.store(true);
      cancelWatcher.join();
      return 2;
    }

    //--- Разбор образа: нужен install.wim/esd + boot.wim, число сборки и т.д. ---
    lufus::WindowsImageInfo imageInfo;
    if (!job.imagePath.isEmpty()) {
      QString inspectError;
      imageInfo = lufus::WindowsImage::inspectIso(job.imagePath, &inspectError);
      if (!inspectError.isEmpty()) {
        event.insert(QStringLiteral("event"), QStringLiteral("error"));
        event.insert(QStringLiteral("message"), inspectError);
        event.insert(QStringLiteral("device"), job.devicePath);
        output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
        output.flush();
        watcherStop.store(true);
        cancelWatcher.join();
        return 2;
      }
    }

    //--- Прогресс-эмиттер: используем WriteStage из Progress.h ---
    const auto wtgProgress = [&output, &job](const lufus::Progress &progress) {
      QJsonObject event;
      event.insert(QStringLiteral("event"), QStringLiteral("progress"));
      event.insert(QStringLiteral("stage"), lufus::writeStageKey(progress.stage));
      event.insert(QStringLiteral("percent"), progress.percent);
      event.insert(QStringLiteral("done"), double(progress.bytesDone));
      event.insert(QStringLiteral("total"), double(progress.bytesTotal));
      event.insert(QStringLiteral("speed"), double(progress.speedBytesPerSecond));
      event.insert(QStringLiteral("message"), progress.message);
      event.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
      output.flush();
    };
    const auto wtgCancel = [&cancelRequested]() { return cancelRequested.load(); };
    const auto wtgLog = [&output, &job](const QString &line) {
      QJsonObject logEvent;
      logEvent.insert(QStringLiteral("event"), QStringLiteral("log"));
      logEvent.insert(QStringLiteral("message"), line);
      logEvent.insert(QStringLiteral("device"), job.devicePath);
      output << QString::fromUtf8(QJsonDocument(logEvent).toJson(QJsonDocument::Compact)) << Qt::endl;
      output.flush();
    };

    const lufus::WindowsToGoWriter::Result result =
        lufus::WindowsToGoWriter::run(job, imageInfo, wtgProgress, wtgCancel, wtgLog);

    if (!result.error.isEmpty() && !result.cancelled) {
      lufus::ErrorLog::write(lufus::LogLevel::Error, result.error);
    }

    //--- ok=false без текста ошибки — это внутренний сбой: молча считать
    //    запись успешной нельзя (так «проскакивала» ошибка форматирования). ---
    QString wtgError = result.error;
    if (!result.ok && !result.cancelled && wtgError.isEmpty()) {
      wtgError = QCoreApplication::translate("main", "Windows To Go failed for an unknown reason");
    }

    //--- Журнал уже транслировался по ходу работы ---
    if (result.cancelled) {
      event.insert(QStringLiteral("event"), QStringLiteral("cancelled"));
    } else {
      event.insert(QStringLiteral("event"), (result.ok && wtgError.isEmpty())
                                                ? QStringLiteral("done")
                                                : QStringLiteral("error"));
    }
    event.insert(QStringLiteral("written"), double(result.bytesWritten));
    event.insert(QStringLiteral("total"), double(result.layout.usedBytes()));
    event.insert(QStringLiteral("verified"), result.verified);
    event.insert(QStringLiteral("elapsed"), double(0));
    event.insert(QStringLiteral("device"), job.devicePath);
    if (!wtgError.isEmpty()) {
      event.insert(QStringLiteral("message"), wtgError);
    }
    output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
    watcherStop.store(true);
    cancelWatcher.join();

    return result.cancelled || (result.ok && wtgError.isEmpty()) ? 0 : 4;
  }

  //--- Режимы ISO и форматирование: используем IsoWriter. Прогресс-эмиттер общий:
  //    этап берётся из Stage.kind (настоящая фаза записи), а не выводится из
  //    процента: проценты в IsoWriter не монотонны между этапами ---
  const auto isoProgress = [&output, &job](const lufus::IsoWriter::Stage &stage) {
    QJsonObject progress;
    progress.insert(QStringLiteral("event"), QStringLiteral("progress"));
    progress.insert(QStringLiteral("stage"), lufus::writeStageKey(stage.kind));
    //--- Проценты — настоящие вехи IsoWriter; done/total не подмешиваем,
    //    иначе ProgressPanel показывал бы их как байты («50 B of 100 B») ---
    progress.insert(QStringLiteral("percent"), stage.percent);
    //--- Байтовый ход (полное форматирование): GUI считает скорость и ETA ---
    progress.insert(QStringLiteral("done"), double(stage.bytesDone));
    progress.insert(QStringLiteral("total"), double(stage.bytesTotal));
    progress.insert(QStringLiteral("speed"), double(0));
    progress.insert(QStringLiteral("message"), stage.message);
    progress.insert(QStringLiteral("device"), job.devicePath);
    output << QString::fromUtf8(QJsonDocument(progress).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
  };
  const auto isoCancel = [&cancelRequested]() { return cancelRequested.load(); };

  //--- Живая трансляция журнала: строки (распаковка, mount, «Files extracted: N»)
  //    уходят в GUI сразу, не дожидаясь конца записи ---
  const auto isoLog = [&output, &job](const QString &line) {
    QJsonObject logEvent;
    logEvent.insert(QStringLiteral("event"), QStringLiteral("log"));
    logEvent.insert(QStringLiteral("message"), line);
    logEvent.insert(QStringLiteral("device"), job.devicePath);
    output << QString::fromUtf8(QJsonDocument(logEvent).toJson(QJsonDocument::Compact)) << Qt::endl;
    output.flush();
  };

  const lufus::IsoWriter::Result result =
      job.mode == lufus::WriteMode::Format
          ? lufus::IsoWriter::runFormat(job, isoProgress, isoCancel, isoLog)
          : lufus::IsoWriter::run(job, isoProgress, isoCancel, isoLog);

  //--- Ошибку пишем в журнал сразу, до отчёта: если воркера в этот момент
  //    убьют (GUI закрылся, pkexec оборвал канал), причина всё равно останется.
  //    Отмена — не ошибка, поэтому в журнал уровня Error её не пишем ---
  if (!result.error.isEmpty() && !result.cancelled) {
    lufus::ErrorLog::write(lufus::LogLevel::Error, result.error);
  }

  //--- Журнал ISO уже транслировался потоком (isoLog) прямо по ходу записи:
  //    повторно result.log не отправляем, иначе GUI получит дубли строк ---

  //--- Отмена — отдельное событие: раньше GUI показывал её как ошибку
  //    «Write failed: Write cancelled» ---
  if (result.cancelled) {
    event.insert(QStringLiteral("event"), QStringLiteral("cancelled"));
  } else {
    event.insert(QStringLiteral("event"), result.error.isEmpty() ? QStringLiteral("done")
                                                                : QStringLiteral("error"));
  }
  event.insert(QStringLiteral("written"), double(result.bytesWritten));
  event.insert(QStringLiteral("total"), double(result.bytesWritten));
  event.insert(QStringLiteral("verified"), result.verified);
  event.insert(QStringLiteral("elapsed"), double(0));
  event.insert(QStringLiteral("device"), job.devicePath);
  if (!result.error.isEmpty()) {
    event.insert(QStringLiteral("message"), result.error);
  }
  output << QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)) << Qt::endl;
  output.flush();
  watcherStop.store(true);
  cancelWatcher.join();

  return result.cancelled || result.error.isEmpty() ? 0 : 4;
}

/// Диагностика: печать реальных накопителей и решения защиты, без запуска окна
int runDeviceList(bool includeInternal)
{
  lufus::DeviceEnumerator::Options options;
  options.includeInternal = includeInternal;

  const lufus::DeviceEnumerator::Result result = lufus::DeviceEnumerator::probeDevices(options);
  const QList<lufus::MountEntry> mounts = lufus::MountInfo::read();

  QTextStream output(stdout);
  if (!result.error.isEmpty()) {
    output << QStringLiteral("Ошибка опроса: ") << result.error << Qt::endl;
  }
  if (result.devices.isEmpty()) {
    output << QStringLiteral("Накопители не найдены") << Qt::endl;
    return 1;
  }

  for (const lufus::DeviceInfo &device : result.devices) {
    const lufus::DeviceAssessment assessment = lufus::SystemDiskFilter::assess(device, mounts);

    output << device.path << Qt::endl;
    output << QStringLiteral("  название:     ") << device.displayName() << Qt::endl;
    output << QStringLiteral("  размер:       ") << lufus::formatSize(device.size) << Qt::endl;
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
           << (assessment.risk == lufus::DeviceRisk::Safe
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

  lufus::BlockChecker::Options options;
  options.devicePath = devicePath;
  options.destructive = destructive;

  QTextStream output(stdout);
  const lufus::BlockChecker::Result result = lufus::BlockChecker::run(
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
  output << QStringLiteral("Размер:     %1").arg(lufus::formatSize(result.deviceSize)) << Qt::endl;
  output << QStringLiteral("Блок:       %1").arg(lufus::formatSize(result.blockSize)) << Qt::endl;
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
    lufus::ErrorLog::write(lufus::LogLevel::Warning,
                            QCoreApplication::translate("main", "Найдено битых блоков: %1")
                                .arg(result.blocksBad));
  }

  return result.blocksBad == 0 ? 0 : 5;
}

} // namespace

int main(int argc, char *argv[])
{
  //--- Форму приложения выбираем до его создания: воркер под pkexec и
  //     консольные режимы не должны трогать графическую платформу Qt ---
  const bool headless = isHeadlessInvocation(argc, argv);

  std::unique_ptr<QCoreApplication> app;
  QApplication *gui = nullptr;
  if (headless) {
    app = std::make_unique<QCoreApplication>(argc, argv);
  } else {
    gui = new QApplication(argc, argv);
    gui->setWindowIcon(QIcon(QStringLiteral(":/icons/usb-drive.svg")));
    app.reset(gui);
  }

  QCoreApplication::setOrganizationName(QStringLiteral("lufus"));
  QCoreApplication::setApplicationName(QStringLiteral(LUFUS_APP_NAME));
  QCoreApplication::setApplicationVersion(QStringLiteral(LUFUS_VERSION_STRING));

  //--- Переводы для описаний CLI-опций: исходный язык английский, русские
  //    строки берутся из lufus_ru.ts. Менеджер создаётся до makeOptions(),
  //    потому что описания опций кэшируются при первом обращении ---
  std::unique_ptr<lufus::TranslationManager> headlessTranslations;
  if (headless) {
    headlessTranslations = std::make_unique<lufus::TranslationManager>();
  }

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("Нативная утилита записи ISO и IMG-образов на USB-накопители."));
  const QCommandLineOption helpOption = parser.addHelpOption();
  const QCommandLineOption versionOption = parser.addVersionOption();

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

  const QCommandLineOption workerPathOption(
      QStringLiteral("worker-path"),
      QStringLiteral("PATH привилегированного воркера: pkexec чистит окружение, "
                     "GUI передаёт его явно (утилиты обёртки: bsdtar, 7z, wimlib, reged)."),
      QStringLiteral("path"));

  parser.addOption(demoOption);
  parser.addOption(workerOption);
  parser.addOption(listOption);
  parser.addOption(allOption);
  parser.addOption(checkOption);
  parser.addOption(checkWriteOption);
  parser.addOption(styleOption);
  parser.addOption(logDirOption);
  parser.addOption(workerPathOption);

  //--- Опции полного CLI-режима записи: тот же бинарь, без окна ---
  const QList<QCommandLineOption> writeOptions = lufus::CliOptions::makeOptions();
  for (const QCommandLineOption &option : writeOptions) {
    parser.addOption(option);
  }

  //--- Собственная справка вместо стандартного helpText QCommandLineParser:
  //    нужна секция примеров. Описания берутся из самих опций, поэтому
  //    справка не расходится с parser.process()-стилем. parse() вместо
  //    process(), чтобы перехватить --help и ошибки разбора ---
  QList<QCommandLineOption> cliOptions{demoOption, workerOption, listOption,
                                      allOption,  checkOption, checkWriteOption,
                                      styleOption, logDirOption, workerPathOption};
  cliOptions.append(writeOptions);
  if (!parser.parse(app->arguments())) {
    QTextStream(stderr) << QStringLiteral("lufus: ") << parser.errorText()
                        << QStringLiteral("\n\n") << buildHelpText(cliOptions);
    return 1;
  }
  if (parser.isSet(helpOption)) {
    QTextStream(stdout) << buildHelpText(cliOptions);
    return 0;
  }
  if (parser.isSet(versionOption)) {
    QTextStream(stdout) << QStringLiteral("lufus ")
                        << QStringLiteral(LUFUS_VERSION_STRING) << QStringLiteral("\n");
    return 0;
  }

  //--- pkexec чистит окружение, поэтому PATH приклеиваем перед тем, что
  //     остался от pkexec: утилиты обёртки (bsdtar, 7z, wimlib-imagex, reged)
  //     находятся только там, а системные команды (umount, mkfs, lsblk)
  //     должны остаться доступны воркеру как есть ---
  if (parser.isSet(workerPathOption)) {
    const QByteArray injected = parser.value(workerPathOption).toLocal8Bit();
    QByteArray path = qgetenv("PATH");
    path = path.isEmpty() ? injected : injected + ":" + path;
    qputenv("PATH", path);
  }

  //--- Файловый журнал и обработчики аварий: до разветвления режимов, чтобы
  //     и воркер, и утилиты диагностики, и окно писали в файл. Каталог явно
  //     берём из --log-dir: pkexec чистит окружение, и под root стандартный
  //     путь превратился бы в /root/.local/share, недоступный пользователю ---
  lufus::ErrorLog::Options logOptions;
  logOptions.directoryOverride = parser.value(logDirOption);
  logOptions.privilegedProcess = parser.isSet(workerOption);
  lufus::ErrorLog::initialize(logOptions);

  if (parser.isSet(workerOption)) {
    return runPrivilegedWorker();
  }

  //--- Полный CLI-режим записи: задание собирается и выполняется без окна.
  //    Проверка по argv та же, что и при выборе headless-формы приложения ---
  if (lufus::CliOptions::isInvocation(argc, argv)) {
    const lufus::CliOptions options = lufus::CliOptions::fromParser(parser);
    lufus::CliRunner runner(options);
    return runner.run();
  }

  if (parser.isSet(listOption)) {
    return runDeviceList(parser.isSet(allOption));
  }

  if (parser.isSet(checkOption)) {
    return runBlockCheck(parser.value(checkOption), parser.isSet(checkWriteOption));
  }

  //--- Сюда попадают только режимы, которым нужно окно. Если приложение
  //     собрано как headless (см. isHeadlessInvocation), окна не будет ---
  if (gui == nullptr) {
    QTextStream(stderr)
        << QStringLiteral("lufus: без графического окружения доступны только режимы "
                          "--privileged-worker, --list-devices и --block-check\n");
    return 1;
  }

  if (!parser.isSet(styleOption)) {
    QFile styleSheet(QStringLiteral(":/styles/lufus.qss"));
    if (styleSheet.open(QIODevice::ReadOnly | QIODevice::Text)) {
      gui->setStyleSheet(QString::fromUtf8(styleSheet.readAll()));
    } else {
      const QString message =
          QStringLiteral("не удалось открыть :/styles/lufus.qss: ") + styleSheet.errorString();
      qWarning() << "lufus:" << message;
      lufus::ErrorLog::write(lufus::LogLevel::Warning, message);
    }
  }

  lufus::MainWindow window(parser.isSet(demoOption), nullptr, parser.isSet(allOption));
  window.show();

  return QCoreApplication::exec();
}
