//--- Ход выполнения операции: этап, объём, скорость и уровни журнала ---
#pragma once

#include <QString>

namespace lufus {

enum class WriteStage {
  Idle,
  Analysing,           ///< Разбор образа: объём содержимого, метка, загрузочность
  Unmounting,          ///< Размонтирование разделов носителя
  WritingPartitionTable,///< MBR/GPT и служебные разделы
  WritingFilesystem,   ///< Создание файловой системы
  Mounting,            ///< Монтирование целевого раздела
  CopyingFiles,        ///< Перенос содержимого образа
  Writing,             ///< Побайтовая запись (режим DD)
  Wiping,              ///< Полное форматирование: затирание области раздела нулями
  Erasing,             ///< Перезапись всего носителя (безопасное стирание)
  Verifying,           ///< Обратное чтение
  Finalising,          ///< Размонтирование, синхронизация, итоговый отчёт
  Done,
  Cancelled,
  Failed
};

enum class LogLevel { Info, Command, Success, Warning, Error };

struct Progress {
  WriteStage stage = WriteStage::Idle;
  quint64 bytesDone = 0;
  quint64 bytesTotal = 0;
  quint64 speedBytesPerSecond = 0;
  QString message;
  /// Процент 0..100 из IsoWriter; -1 — неизвестен, полоса считается по байтам.
  /// Отдельное поле нужно, чтобы ISO-этапы не показывались как «50 B of 100 B»
  int percent = -1;
};

QString writeStageName(WriteStage stage);
/// JSON-ключ этапа для канала прогресса воркера (читает RootAuthority)
QString writeStageKey(WriteStage stage);
QString logLevelName(LogLevel level);

} // namespace lufus