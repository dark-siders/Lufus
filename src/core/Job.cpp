#include "core/Job.h"

#include <QCoreApplication>

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace lufsus {

namespace {
QString writeModeKey(WriteMode mode)
{
  return mode == WriteMode::Iso ? QStringLiteral("iso") : QStringLiteral("dd");
}

WriteMode writeModeFromKey(const QString &key, bool *ok)
{
  if (key == QLatin1String("iso")) {
    return WriteMode::Iso;
  }
  if (key == QLatin1String("dd")) {
    return WriteMode::DdRaw;
  }
  *ok = false;
  return WriteMode::Iso;
}

QString schemeKey(PartitionScheme scheme)
{
  return scheme == PartitionScheme::Gpt ? QStringLiteral("gpt") : QStringLiteral("mbr");
}

PartitionScheme schemeFromKey(const QString &key, bool *ok)
{
  if (key == QLatin1String("gpt")) {
    return PartitionScheme::Gpt;
  }
  if (key == QLatin1String("mbr")) {
    return PartitionScheme::Mbr;
  }
  *ok = false;
  return PartitionScheme::Mbr;
}

QString targetKey(TargetSystem target)
{
  return target == TargetSystem::Uefi ? QStringLiteral("uefi") : QStringLiteral("bios");
}

TargetSystem targetFromKey(const QString &key, bool *ok)
{
  if (key == QLatin1String("uefi")) {
    return TargetSystem::Uefi;
  }
  if (key == QLatin1String("bios")) {
    return TargetSystem::Bios;
  }
  *ok = false;
  return TargetSystem::Bios;
}

QString fileSystemKey(FileSystemKind kind)
{
  return fileSystemOption(kind).id;
}

FileSystemKind fileSystemFromKey(const QString &key, bool *ok)
{
  const auto &options = fileSystemOptions();
  for (const FileSystemOption &option : options) {
    if (option.id == key) {
      return option.kind;
    }
  }
  *ok = false;
  return FileSystemKind::Fat32;
}

} // namespace

QString WriteJob::toJson() const
{
  QJsonObject object;
  object.insert(QStringLiteral("mode"), writeModeKey(mode));
  object.insert(QStringLiteral("imagePath"), imagePath);
  object.insert(QStringLiteral("devicePath"), devicePath);
  object.insert(QStringLiteral("deviceModel"), deviceModel);
  object.insert(QStringLiteral("imageSize"), static_cast<double>(imageSize));
  object.insert(QStringLiteral("scheme"), schemeKey(scheme));
  object.insert(QStringLiteral("target"), targetKey(target));
  object.insert(QStringLiteral("fileSystem"), fileSystemKey(fileSystem));
  object.insert(QStringLiteral("clusterSize"), static_cast<double>(clusterSize));
  object.insert(QStringLiteral("volumeLabel"), volumeLabel);
  object.insert(QStringLiteral("verifyAfterWrite"), verifyAfterWrite);
  object.insert(QStringLiteral("formatOnWrite"), formatOnWrite);

  return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

WriteJob WriteJob::fromJson(const QString &json, QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error) {
      *error = message;
    }
    return WriteJob{};
  };

  QJsonParseError parseError{};
  const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    return fail(QCoreApplication::translate("Job", "Malformed job JSON: %1").arg(parseError.errorString()));
  }

  const QJsonObject object = document.object();
  WriteJob job;
  bool ok = true;

  job.mode = writeModeFromKey(object.value(QStringLiteral("mode")).toString(), &ok);
  job.imagePath = object.value(QStringLiteral("imagePath")).toString();
  job.devicePath = object.value(QStringLiteral("devicePath")).toString();
  job.deviceModel = object.value(QStringLiteral("deviceModel")).toString();
  job.imageSize = static_cast<quint64>(object.value(QStringLiteral("imageSize")).toDouble());
  job.scheme = schemeFromKey(object.value(QStringLiteral("scheme")).toString(), &ok);
  job.target = targetFromKey(object.value(QStringLiteral("target")).toString(), &ok);
  job.fileSystem = fileSystemFromKey(object.value(QStringLiteral("fileSystem")).toString(), &ok);
  job.clusterSize = static_cast<quint32>(object.value(QStringLiteral("clusterSize")).toDouble());
  job.volumeLabel = object.value(QStringLiteral("volumeLabel")).toString();
  job.verifyAfterWrite = object.value(QStringLiteral("verifyAfterWrite")).toBool(true);
  job.formatOnWrite = object.value(QStringLiteral("formatOnWrite")).toBool(true);

  if (!ok) {
    return fail(QCoreApplication::translate("Job", "Job contains an unknown value"));
  }
  if (job.devicePath.isEmpty() || !job.devicePath.startsWith(QLatin1String("/dev/"))) {
    return fail(QCoreApplication::translate("Job", "Job contains an invalid device path"));
  }
  if (job.imagePath.isEmpty()) {
    return fail(QCoreApplication::translate("Job", "Job does not specify an image path"));
  }

  job.volumeLabel.truncate(fileSystemOption(job.fileSystem).maxLabelLength);
  return job;
}

} // namespace lufsus