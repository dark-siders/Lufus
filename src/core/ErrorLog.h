//--- Файловый журнал ошибок и аварийных дампов.
//
// Зачем он нужен: панель журнала живёт в окне, а сбой может случиться до её
// создания (разбор аргументов, опрос устройств), внутри привилегированного
// воркера или в виде аварии GUI. Всё это не попадает в окно, и без файла
// ошибка исчезает бесследно. Поэтому критические строки дублируются в файл,
// а падение process'а оставляет после себя дамп с обратным трассированием.
#pragma once

#include "core/Progress.h"

#include <QString>

namespace lufsus {

class ErrorLog
{
public:
  struct Options {
    /// Каталог для журналов. Пусто — берётся стандартный
    /// ($XDG_DATA_HOME/lufus/logs). Воркеру его передаёт GUI-процесс через
    /// --log-dir: pkexec чистит окружение, и под root каталог определялся бы
    /// как /root/.local/share — пользователь к нему не имел бы доступа.
    QString directoryOverride;

    /// Привилегированный воркер пишет в отдельный файл: он работает под root,
    /// и общий файл с правами root потом не открылся бы обычному пользователю.
    bool privilegedProcess = false;

    /// Обработчики аварийных сигналов ставятся и в GUI, и в воркере: дамп от
    /// воркера как раз нужнее всего, а файл создаётся с правами 0644, чтобы
    /// пользователь мог его прочитать.
    bool installCrashHandlers = true;

    /// Сколько дней хранить старые журналы и дампы
    int retentionDays = 14;

    /// Максимальный размер одного файла журнала. Дальше запись прекращается:
    /// бесконечный лог набивает диск, а терять надо не ошибки, а болтовню.
    qint64 maxFileBytes = 16 * 1024 * 1024;
  };

  /// Вызывается один раз в начале main(). Возвращает путь к файлу журнала;
  /// пустая строка — журнал недоступен, и работа продолжается без него.
  static QString initialize();
  static QString initialize(const Options &options);

  static bool isEnabled();
  static QString logFilePath();
  static QString logDirectory();

  /// Записать строку в файловый журнал. Потокобезопасно; вызывать можно из
  /// любого потока, в том числе из обработчика прогресса воркера.
  static void write(LogLevel level, const QString &message);

  /// Дописать строку в открытый файл аварийного дампа. Только async-signal-safe
  /// вызовы внутри — это требование обработчика сигнала, а не украшение.
  static void writeCrashLine(const char *text);

private:
  static QString s_logFilePath;
  static QString s_logDirectory;
  static bool s_enabled;
};

}  // namespace lufsus
