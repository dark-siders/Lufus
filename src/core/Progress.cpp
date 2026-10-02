#include "core/Progress.h"

namespace lufsus {

QString writeStageName(WriteStage stage)
{
  switch (stage) {
  case WriteStage::Idle:
    return QStringLiteral("Готов");
  case WriteStage::Analysing:
    return QStringLiteral("Анализ образа");
  case WriteStage::Unmounting:
    return QStringLiteral("Размонтирование разделов");
  case WriteStage::WritingPartitionTable:
    return QStringLiteral("Запись таблицы разделов");
  case WriteStage::WritingFilesystem:
    return QStringLiteral("Создание файловой системы");
  case WriteStage::Mounting:
    return QStringLiteral("Монтирование раздела");
  case WriteStage::CopyingFiles:
    return QStringLiteral("Копирование файлов");
  case WriteStage::Writing:
    return QStringLiteral("Запись данных");
  case WriteStage::Verifying:
    return QStringLiteral("Проверка записи");
  case WriteStage::Finalising:
    return QStringLiteral("Завершение");
  case WriteStage::Done:
    return QStringLiteral("Готово");
  case WriteStage::Cancelled:
    return QStringLiteral("Отменено");
  case WriteStage::Failed:
    return QStringLiteral("Ошибка");
  }
  return QString();
}

QString logLevelName(LogLevel level)
{
  switch (level) {
  case LogLevel::Info:
    return QStringLiteral("INFO");
  case LogLevel::Command:
    return QStringLiteral("CMD");
  case LogLevel::Success:
    return QStringLiteral("OK");
  case LogLevel::Warning:
    return QStringLiteral("WARN");
  case LogLevel::Error:
    return QStringLiteral("ERROR");
  }
  return QString();
}

} // namespace lufsus