#include "core/Progress.h"

#include <QCoreApplication>

namespace lufsus {

namespace {
/// Названия этапов переводимые, но функция статическая и вне QObject,
/// поэтому перевод берём через QCoreApplication::translate.
QString stageText(const char *text)
{
  return QCoreApplication::translate("WriteStage", text);
}

} // namespace

QString writeStageName(WriteStage stage)
{
  switch (stage) {
  case WriteStage::Idle:
    return stageText("Ready");
  case WriteStage::Analysing:
    return stageText("Analysing image");
  case WriteStage::Unmounting:
    return stageText("Unmounting partitions");
  case WriteStage::WritingPartitionTable:
    return stageText("Writing partition table");
  case WriteStage::WritingFilesystem:
    return stageText("Creating filesystem");
  case WriteStage::Mounting:
    return stageText("Mounting partition");
  case WriteStage::CopyingFiles:
    return stageText("Copying files");
  case WriteStage::Writing:
    return stageText("Writing data");
  case WriteStage::Verifying:
    return stageText("Verifying write");
  case WriteStage::Finalising:
    return stageText("Finalising");
  case WriteStage::Done:
    return stageText("Done");
  case WriteStage::Cancelled:
    return stageText("Cancelled");
  case WriteStage::Failed:
    return stageText("Failed");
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