#include "core/Progress.h"

#include <QCoreApplication>

namespace lufus {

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
  case WriteStage::Wiping:
    return stageText("Wiping partition");
  case WriteStage::Erasing:
    return stageText("Erasing device");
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

QString writeStageKey(WriteStage stage)
{
  switch (stage) {
  case WriteStage::Idle:
    return QStringLiteral("idle");
  case WriteStage::Analysing:
    return QStringLiteral("analysing");
  case WriteStage::Unmounting:
    return QStringLiteral("unmounting");
  case WriteStage::WritingPartitionTable:
    return QStringLiteral("partition_table");
  case WriteStage::WritingFilesystem:
    return QStringLiteral("filesystem");
  case WriteStage::Mounting:
    return QStringLiteral("mounting");
  case WriteStage::CopyingFiles:
    return QStringLiteral("copying");
  case WriteStage::Writing:
    return QStringLiteral("writing");
  case WriteStage::Wiping:
    return QStringLiteral("wiping");
  case WriteStage::Erasing:
    return QStringLiteral("erasing");
  case WriteStage::Verifying:
    return QStringLiteral("verifying");
  case WriteStage::Finalising:
    return QStringLiteral("finalising");
  case WriteStage::Done:
    return QStringLiteral("done");
  case WriteStage::Cancelled:
    return QStringLiteral("cancelled");
  case WriteStage::Failed:
    return QStringLiteral("failed");
  }
  return QStringLiteral("idle");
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

} // namespace lufus