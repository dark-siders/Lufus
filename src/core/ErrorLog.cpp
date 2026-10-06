#include "core/ErrorLog.h"

#include "lufus/LufusVersion.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>
#include <csignal>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(LUFUS_HAVE_EXECINFO)
#include <execinfo.h>
#endif

namespace lufsus {

QString ErrorLog::s_logFilePath;
QString ErrorLog::s_logDirectory;
bool ErrorLog::s_enabled = false;

namespace {

/// Мьютекс на обычный путь записи. В обработчике сигнала его брать нельзя,
/// поэтому там отдельный, асинхронно-сигналобезопасный канал.
QMutex g_logMutex;
QFile g_logFile;
qint64 g_maxFileBytes = 16 * 1024 * 1024;

/// Защита от повторного входа: SIGSEGV внутри обработчика SIGSEGV иначе даёт
/// бесконечную рекурсию, и процесс зависает вместо аварийного завершения.
volatile std::sig_atomic_t g_inCrashHandler = 0;

/// Дескриптор аварийного дампа. Файл создаётся заранее, в обработчике идёт
/// только write() — создавать файл и выделять память там уже нельзя.
int g_crashFd = -1;
QString g_crashPath;

const char *signalName(int number)
{
  switch (number) {
  case SIGSEGV:
    return "SIGSEGV";
  case SIGABRT:
    return "SIGABRT";
  case SIGBUS:
    return "SIGBUS";
  case SIGFPE:
    return "SIGFPE";
  case SIGILL:
    return "SIGILL";
  default:
    return "UNKNOWN";
  }
}

void rawWrite(int fd, const char *text)
{
  if (fd < 0 || text == nullptr) {
    return;
  }
  const ssize_t written = ::write(fd, text, std::strlen(text));
  (void)written;   // --- Ошибку записи в обработчике не проверить: сообщить
                   //     о ней уже нечем, а падать надо с исходным кодом ---
}

void rawWriteLine(int fd, const std::string &line)
{
  rawWrite(fd, line.c_str());
  rawWrite(fd, "\n");
}

/// Время для дампа. Здесь намеренно не QDateTime: обработчик сигнала не
/// имеет права выделять память, а fixed-формат strftime в glibc её не трогает.
std::string crashTimestamp()
{
  const std::time_t now = std::time(nullptr);
  std::tm parts {};
  char buffer[32] = {0};
  if (localtime_r(&now, &parts) != nullptr &&
      std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S%z", &parts) > 0) {
    return std::string(buffer);
  }
  return std::string("unknown-time");
}

void crashHandler(int number)
{
  if (g_inCrashHandler != 0) {
    // --- Повторный вход: возвращаем штатное поведение и падаем сразу ---
    std::signal(number, SIG_DFL);
    std::raise(number);
    return;
  }
  g_inCrashHandler = 1;

  if (g_crashFd >= 0) {
    rawWriteLine(g_crashFd, "=== lufus crash dump ===");
    rawWriteLine(g_crashFd, "time: " + crashTimestamp());
    rawWriteLine(g_crashFd, std::string("signal: ") + signalName(number) + " (" +
                                std::to_string(number) + ")");
    rawWriteLine(g_crashFd, std::string("version: ") + LUFUS_VERSION_STRING);
    rawWriteLine(g_crashFd, std::string("pid: ") + std::to_string(::getpid()));

#if defined(LUFUS_HAVE_EXECINFO)
    void *frames[64];
    const int count = ::backtrace(frames, 64);
    rawWriteLine(g_crashFd, "backtrace:");
    // --- backtrace_symbols_fd пишет прямо в дескриптор: без аллокаций в
    //     обработчике сигнала это безопаснее, чем backtrace_symbols ---
    ::backtrace_symbols_fd(frames, count, g_crashFd);
#else
    // --- Сборка без execinfo: дамп всё равно создаётся, но без трассировки.
    //     Молча пропускать это нельзя — в дампе прямо сказано, чего в нём нет ---
    rawWriteLine(g_crashFd, "backtrace: недоступно (собрано без поддержки execinfo)");
#endif
    rawWriteLine(g_crashFd, "=== end of crash dump ===");
  }

  // --- Перехват не должен превращать аварию в тихий успешный выход:
  //     процесс обязан умереть с кодом, который установил бы сам SIGSEGV ---
  std::signal(number, SIG_DFL);
  std::raise(number);
}

/// Пустой файл дампа после штатного завершения — мусор: вычищаем его.
void removeEmptyCrashFile()
{
  if (g_crashPath.isEmpty()) {
    return;
  }
  struct stat info {};
  if (::stat(QFile::encodeName(g_crashPath).constData(), &info) == 0 && info.st_size == 0) {
    ::unlink(QFile::encodeName(g_crashPath).constData());
  }
}

/// Запись строки без взятия мьютекса: вызывается из initialize(), который
/// мьютекс уже держит.
void appendUnlocked(LogLevel level, const QString &message)
{
  QTextStream stream(&g_logFile);
  stream.setEncoding(QStringConverter::Utf8);
  stream << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) << "  "
         << logLevelName(level) << ": " << message << "\n";
  g_logFile.flush();
}

}  // namespace

QString ErrorLog::initialize()
{
  return initialize(Options());
}

QString ErrorLog::initialize(const Options &options)
{
  QMutexLocker locker(&g_logMutex);

  // --- Каталог: либо переданный явно (так приходит каталог от GUI-процесса
  //     для воркера под root), либо стандартный XDG_DATA_HOME/lufus/logs,
  //     иначе ~/.local/share/lufus/logs. Путь задан вручную, а не через
  //     QStandardPaths::AppLocalDataLocation: тот подставляет имя приложения
  //     и даёт лишний уровень вложенности ---
  const QString directory = !options.directoryOverride.isEmpty()
                                ? options.directoryOverride
                                : [&]() {
                                    QString base = QStandardPaths::writableLocation(
                                        QStandardPaths::GenericDataLocation);
                                    if (base.isEmpty()) {
                                      base = QDir::homePath() + QStringLiteral("/.local/share");
                                    }
                                    return base + QStringLiteral("/lufus/logs");
                                  }();

  if (!QDir().mkpath(directory)) {
    return QString();   // --- Нет доступа: работаем без файлового журнала ---
  }
  s_logDirectory = directory;

  const QString prefix =
      options.privilegedProcess ? QStringLiteral("lufus-worker-") : QStringLiteral("lufus-");
  s_logFilePath = QDir(directory).filePath(
      prefix + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd")) +
      QStringLiteral(".log"));

  // --- Ротация: старые журналы и дампы удаляются по времени изменения.
  //     Трогаем только файлы нашего префикса. Файлы, которые писал воркер
  //     под root, обычный процесс удалить не сможет — их вычистит воркер
  //     при своём следующем запуске, root может удалить любой файл в каталоге ---
  if (options.retentionDays > 0) {
    const QDateTime limit = QDateTime::currentDateTime().addDays(-options.retentionDays);
    const QStringList entries =
        QDir(directory).entryList({QStringLiteral("lufus-*.log")}, QDir::Files);
    for (const QString &entry : entries) {
      const QFileInfo info(QDir(directory).filePath(entry));
      if (info.lastModified() < limit) {
        QFile::remove(info.absoluteFilePath());
      }
    }
  }

  g_maxFileBytes = options.maxFileBytes;
  g_logFile.setFileName(s_logFilePath);
  if (!g_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
    s_logFilePath.clear();
    return QString();
  }
  s_enabled = true;

  if (options.installCrashHandlers) {
    // --- Файл дампа создаётся на старте, иначе обработчик сигнала не смог бы
    //     его создать: это не async-signal-safe ---
    g_crashPath = QDir(directory).filePath(
        QStringLiteral("lufus-crash-%1.log")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    // --- Права 0644 намеренно: дамп воркера создаётся под root, но пользователь
    //     должен иметь возможность его прочитать. O_EXCL не даёт перехватить
    //     путь через заранее подложенную ссылку: такой open() просто откажется ---
    g_crashFd = ::open(QFile::encodeName(g_crashPath).constData(),
                       O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (g_crashFd < 0) {
      // --- Файл дампа уже существует (две копии в одну секунду) или каталог
      //     недоступен. Аварию всё равно надо ловить, поэтому идём без дампа
      //     и говорим об этом прямо в журнале ---
      appendUnlocked(LogLevel::Warning,
                     QCoreApplication::translate("lufsus::ErrorLog",
                         "Crash dump file is not available: %1")
                         .arg(QFile::encodeName(g_crashPath).constData()));
    } else {
      std::atexit(removeEmptyCrashFile);
    }

    struct sigaction action;
    std::memset(&action, 0, sizeof(action));
    action.sa_handler = crashHandler;
    sigemptyset(&action.sa_mask);
    // --- SA_RESETHAND: если обработчик вдруг вернётся, второй сигнал приведёт
    //     к штатному аварийному завершению, а не к зависанию ---
    action.sa_flags = SA_RESETHAND;

    for (const int number : {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL}) {
      sigaction(number, &action, nullptr);
    }
  }

  appendUnlocked(LogLevel::Info,
                 QCoreApplication::translate("lufsus::ErrorLog", "File log started: %1")
                     .arg(s_logFilePath));

  return s_logFilePath;
}

bool ErrorLog::isEnabled()
{
  return s_enabled;
}

QString ErrorLog::logFilePath()
{
  return s_logFilePath;
}

QString ErrorLog::logDirectory()
{
  return s_logDirectory;
}

void ErrorLog::write(LogLevel level, const QString &message)
{
  if (!s_enabled) {
    return;
  }

  QMutexLocker locker(&g_logMutex);
  if (!g_logFile.isOpen()) {
    return;
  }
  if (g_logFile.size() >= g_maxFileBytes) {
    // --- Файл дорос до предела. Молча замолчать нельзя: пишем в stderr и
    //     отключаем файл, чтобы не пытаться писать в него снова и снова ---
    s_enabled = false;
    g_logFile.close();
    std::fprintf(stderr, "lufus: файл журнала вырос до %lld байт, запись прекращена\n",
                 static_cast<long long>(g_maxFileBytes));
    return;
  }

  appendUnlocked(level, message);
}

void ErrorLog::writeCrashLine(const char *text)
{
  rawWrite(g_crashFd, text);
}

}  // namespace lufsus
