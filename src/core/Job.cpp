#include "core/Job.h"

#include "core/IsoExtractor.h"
#include "core/windows/WindowsUnattend.h"

#include <QCoreApplication>

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <QStringList>

namespace lufus {

namespace {
QString writeModeKey(WriteMode mode)
{
  switch (mode) {
  case WriteMode::Iso:
    return QStringLiteral("iso");
  case WriteMode::DdRaw:
    return QStringLiteral("dd");
  case WriteMode::Format:
    return QStringLiteral("format");
  case WriteMode::Erase:
    return QStringLiteral("erase");
  case WriteMode::WindowsToGo:
    return QStringLiteral("wtg");
  }
  return QStringLiteral("iso");
}

WriteMode writeModeFromKey(const QString &key, bool *ok)
{
  if (key == QLatin1String("iso")) {
    return WriteMode::Iso;
  }
  if (key == QLatin1String("dd")) {
    return WriteMode::DdRaw;
  }
  if (key == QLatin1String("format")) {
    return WriteMode::Format;
  }
  if (key == QLatin1String("erase")) {
    return WriteMode::Erase;
  }
  if (key == QLatin1String("wtg")) {
    return WriteMode::WindowsToGo;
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

//--- Преобразования образа: ключи и разбор. Неизвестный тип считаем ошибкой,
//    иначе в привилегированном процессе молча пропал бы целый пункт OOBE ---

QString transformTypeKey(TransformAction::Type type)
{
  switch (type) {
  case TransformAction::Type::InjectFile:
    return QStringLiteral("inject");
  case TransformAction::Type::ReplaceFile:
    return QStringLiteral("replace");
  case TransformAction::Type::DeleteFile:
    return QStringLiteral("delete");
  case TransformAction::Type::RenameFile:
    return QStringLiteral("rename");
  case TransformAction::Type::InjectUnattend:
    return QStringLiteral("unattend");
  case TransformAction::Type::PatchRegistry:
    return QStringLiteral("registry");
  }
  return QString();
}

TransformAction::Type transformTypeFromKey(const QString &key, bool *ok)
{
  if (key == QLatin1String("inject")) {
    return TransformAction::Type::InjectFile;
  }
  if (key == QLatin1String("replace")) {
    return TransformAction::Type::ReplaceFile;
  }
  if (key == QLatin1String("delete")) {
    return TransformAction::Type::DeleteFile;
  }
  if (key == QLatin1String("rename")) {
    return TransformAction::Type::RenameFile;
  }
  if (key == QLatin1String("unattend")) {
    return TransformAction::Type::InjectUnattend;
  }
  if (key == QLatin1String("registry")) {
    return TransformAction::Type::PatchRegistry;
  }
  *ok = false;
  return TransformAction::Type::InjectFile;
}

QJsonObject transformToJson(const TransformAction &action)
{
  QJsonObject object;
  object.insert(QStringLiteral("type"), transformTypeKey(action.type));
  object.insert(QStringLiteral("targetPath"), action.targetPath);
  if (!action.newName.isEmpty()) {
    object.insert(QStringLiteral("newName"), action.newName);
  }
  //--- Содержимое unattend и appraiserres едет base64: в JSON нельзя raw-байты,
  //    а перекодирование в UTF-8 испортило бы XML с декларацией в UTF-16 ---
  if (!action.content.isEmpty()) {
    object.insert(QStringLiteral("content"),
                  QString::fromLatin1(action.content.toBase64()));
  }
  if (!action.wimPath.isEmpty()) {
    object.insert(QStringLiteral("wimPath"), action.wimPath);
  }
  if (!action.hivePath.isEmpty()) {
    object.insert(QStringLiteral("hivePath"), action.hivePath);
  }
  if (!action.hivePrefix.isEmpty()) {
    object.insert(QStringLiteral("hivePrefix"), action.hivePrefix);
  }
  if (!action.hiveKeyPath.isEmpty()) {
    object.insert(QStringLiteral("hiveKeyPath"), action.hiveKeyPath);
  }
  if (action.injectIntoBootWim) {
    object.insert(QStringLiteral("injectIntoBootWim"), true);
  }
  if (!action.values.isEmpty()) {
    QJsonArray values;
    for (const RegistryDword &value : action.values) {
      QJsonObject item;
      item.insert(QStringLiteral("name"), value.name);
      item.insert(QStringLiteral("value"), static_cast<double>(value.value));
      values.append(item);
    }
    object.insert(QStringLiteral("values"), values);
  }
  return object;
}

bool transformFromJson(const QJsonObject &object, TransformAction *action, QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };

  bool ok = true;
  action->type = transformTypeFromKey(object.value(QStringLiteral("type")).toString(), &ok);
  if (!ok) {
    return fail(QCoreApplication::translate("Job", "Job contains an unknown transformation type"));
  }

  action->targetPath = object.value(QStringLiteral("targetPath")).toString();
  action->newName = object.value(QStringLiteral("newName")).toString();
  action->wimPath = object.value(QStringLiteral("wimPath")).toString();
  action->hivePath = object.value(QStringLiteral("hivePath")).toString();
  action->hivePrefix = object.value(QStringLiteral("hivePrefix")).toString();
  action->hiveKeyPath = object.value(QStringLiteral("hiveKeyPath")).toString();
  action->injectIntoBootWim = object.value(QStringLiteral("injectIntoBootWim")).toBool(false);

  const QString encoded = object.value(QStringLiteral("content")).toString();
  if (!encoded.isEmpty()) {
    //--- base64 не декодируем «по частям»: частичная декодировка дала бы
    //    обрезанный unattend, который выглядел бы как успешная запись ---
    const QByteArray::FromBase64Result decoded =
        QByteArray::fromBase64Encoding(encoded.toLatin1());
    if (!decoded) {
      return fail(QCoreApplication::translate("Job", "Job contains malformed transformation content"));
    }
    action->content = *decoded;
  }

  const QJsonArray values = object.value(QStringLiteral("values")).toArray();
  for (const QJsonValue &value : values) {
    const QJsonObject item = value.toObject();
    RegistryDword dword;
    dword.name = item.value(QStringLiteral("name")).toString();
    dword.value = static_cast<quint32>(item.value(QStringLiteral("value")).toDouble());
    if (dword.name.isEmpty()) {
      return fail(QCoreApplication::translate("Job", "Job contains a registry value without a name"));
    }
    action->values.append(dword);
  }

  //--- Пути разрешаются на смонтированном разделе, поэтому «..» и абсолютные
  //    пути здесь недопустимы: план приходит по каналу, доступный пользователю ---
  const QStringList paths{action->targetPath, action->newName, action->wimPath, action->hivePath};
  for (const QString &path : paths) {
    if (path.isEmpty()) {
      continue;
    }
    if (!IsoExtractor::isSafeEntryPath(path)) {
      return fail(QCoreApplication::translate("Job", "Job contains an unsafe transformation path"));
    }
  }

  return true;
}

//--- Белый список корней для трансформов: файлы можно трогать только в
//    известных местах Windows-образа. isSafeEntryPath выше отсекает «..» и
//    абсолютные пути, здесь — «куда вообще разрешено писать» ---
bool isAllowedTransformRoot(const QString &path)
{
  const QString lower = path.toLower();
  if (lower == QLatin1String("autounattend.xml")) {
    return true;  //--- корень boot.wim либо корень тома ---
  }
  return lower.startsWith(QLatin1String("sources/"))
         || lower.startsWith(QLatin1String("efi/"))
         || lower.startsWith(QLatin1String("boot/"));
}

//--- Компонент пути «..» — признак выхода за пределы каталога ---
bool hasParentDirComponent(const QString &path)
{
  const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    if (part == QLatin1String("..")) {
      return true;
    }
  }
  return false;
}

//--- Режим записи берём из канонического ключа "writeMode"; старый "mode"
//    читается, если "writeMode" в задании нет (задания от прежних версий) ---
QString modeKeyOf(const QJsonObject &object)
{
  if (object.contains(QStringLiteral("writeMode"))) {
    return object.value(QStringLiteral("writeMode")).toString();
  }
  return object.value(QStringLiteral("mode")).toString();
}

} // namespace

QString WriteJob::toJson() const
{
  QJsonObject object;
  object.insert(QStringLiteral("mode"), writeModeKey(mode));
  //--- Каноническое имя ключа режима — "writeMode" (по контракту Windows To Go),
  //    "mode" остаётся рядом для совместимости с прежним разбором задания ---
  object.insert(QStringLiteral("writeMode"), writeModeKey(mode));
  object.insert(QStringLiteral("imagePath"), imagePath);
  object.insert(QStringLiteral("devicePath"), devicePath);
  object.insert(QStringLiteral("deviceModel"), deviceModel);
  object.insert(QStringLiteral("imageSize"), static_cast<double>(imageSize));
  object.insert(QStringLiteral("scheme"), schemeKey(scheme));
  object.insert(QStringLiteral("target"), targetKey(target));
  object.insert(QStringLiteral("fileSystem"), fileSystemKey(fileSystem));
  object.insert(QStringLiteral("clusterSize"), static_cast<double>(clusterSize));
  object.insert(QStringLiteral("sectorSize"), static_cast<double>(sectorSize));
  object.insert(QStringLiteral("volumeLabel"), volumeLabel);
  object.insert(QStringLiteral("verifyAfterWrite"), verifyAfterWrite);
  object.insert(QStringLiteral("formatOnWrite"), formatOnWrite);
  object.insert(QStringLiteral("isWindows"), isWindows);
  object.insert(QStringLiteral("windowsInstallExceeds4GiB"), windowsInstallExceeds4GiB);
  if (extendedLabel) {
    object.insert(QStringLiteral("extendedLabel"), true);
  }
  if (fullFormat) {
    object.insert(QStringLiteral("fullFormat"), true);
  }
  if (eraseRandom) {
    object.insert(QStringLiteral("eraseRandom"), true);
  }

  if (!transforms.isEmpty()) {
    QJsonArray items;
    for (const TransformAction &action : transforms) {
      items.append(transformToJson(action));
    }
    object.insert(QStringLiteral("transforms"), items);
    object.insert(QStringLiteral("transformReserveBytes"), static_cast<double>(transformReserveBytes));
  }

  if (persistenceBytes > 0) {
    object.insert(QStringLiteral("persistenceBytes"), static_cast<double>(persistenceBytes));
  }

  //--- Windows To Go: выбранная редакция и, возможно, уже извлечённый WIM ---
  if (wimIndex > 0) {
    object.insert(QStringLiteral("wimIndex"), wimIndex);
  }
  if (!stagedWimPath.isEmpty()) {
    object.insert(QStringLiteral("stagedWimPath"), stagedWimPath);
  }
  //--- Опции первого запуска: только WTG. Пароль едет по stdin вместе с
  //    заданием (как содержимое autounattend.xml в ISO), в журнал задание
  //    целиком не попадает. ---
  if (mode == WriteMode::WindowsToGo) {
    QJsonObject unattend;
    unattend.insert(QStringLiteral("bypassOnlineAccount"), unattendOptions.bypassOnlineAccount);
    unattend.insert(QStringLiteral("localUsername"), unattendOptions.localUsername);
    unattend.insert(QStringLiteral("localPassword"), unattendOptions.localPassword);
    unattend.insert(QStringLiteral("disableTelemetry"), unattendOptions.disableTelemetry);
    object.insert(QStringLiteral("unattend"), unattend);
  }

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

  job.mode = writeModeFromKey(modeKeyOf(object), &ok);
  job.imagePath = object.value(QStringLiteral("imagePath")).toString();
  job.devicePath = object.value(QStringLiteral("devicePath")).toString();
  job.deviceModel = object.value(QStringLiteral("deviceModel")).toString();
  job.imageSize = static_cast<quint64>(object.value(QStringLiteral("imageSize")).toDouble());
  job.scheme = schemeFromKey(object.value(QStringLiteral("scheme")).toString(), &ok);
  job.target = targetFromKey(object.value(QStringLiteral("target")).toString(), &ok);
  job.fileSystem = fileSystemFromKey(object.value(QStringLiteral("fileSystem")).toString(), &ok);
  job.clusterSize = static_cast<quint32>(object.value(QStringLiteral("clusterSize")).toDouble());
  //--- Advanced format: допускаем только реальные логические секторы ---
  {
    const quint32 parsedSector =
        static_cast<quint32>(object.value(QStringLiteral("sectorSize")).toDouble());
    job.sectorSize = parsedSector == 0 ? 512 : parsedSector;
  }
  job.volumeLabel = object.value(QStringLiteral("volumeLabel")).toString();
  job.verifyAfterWrite = object.value(QStringLiteral("verifyAfterWrite")).toBool(true);
  job.extendedLabel = object.value(QStringLiteral("extendedLabel")).toBool(false);
  job.fullFormat = object.value(QStringLiteral("fullFormat")).toBool(false);
  job.eraseRandom = object.value(QStringLiteral("eraseRandom")).toBool(false);
  job.formatOnWrite = object.value(QStringLiteral("formatOnWrite")).toBool(true);
  job.isWindows = object.value(QStringLiteral("isWindows")).toBool(false);
  job.windowsInstallExceeds4GiB = object.value(QStringLiteral("windowsInstallExceeds4GiB")).toBool(false);

  const QJsonArray transforms = object.value(QStringLiteral("transforms")).toArray();
  for (const QJsonValue &value : transforms) {
    if (!value.isObject()) {
      return fail(QCoreApplication::translate("Job", "Job contains a malformed transformation"));
    }
    TransformAction action;
    if (!transformFromJson(value.toObject(), &action, error)) {
      return WriteJob{};
    }
    job.transforms.append(action);
  }
  job.transformReserveBytes =
      static_cast<quint64>(object.value(QStringLiteral("transformReserveBytes")).toDouble());
  job.persistenceBytes =
      static_cast<quint64>(object.value(QStringLiteral("persistenceBytes")).toDouble());
  job.wimIndex = object.value(QStringLiteral("wimIndex")).toInt(0);
  job.stagedWimPath = object.value(QStringLiteral("stagedWimPath")).toString();

  //--- Windows To Go: опции первого запуска. В других режимах это был бы
  //    тихий no-op, поэтому задание отвергается. ---
  const QJsonValue unattendValue = object.value(QStringLiteral("unattend"));
  if (!unattendValue.isUndefined()) {
    if (job.mode != WriteMode::WindowsToGo) {
      return fail(QCoreApplication::translate("Job",
                     "Windows unattend options are only supported in Windows To Go mode"));
    }
    if (!unattendValue.isObject()) {
      return fail(QCoreApplication::translate(
          "Job", "Job contains malformed Windows unattend options"));
    }
    const QJsonObject unattend = unattendValue.toObject();
    job.unattendOptions.bypassOnlineAccount =
        unattend.value(QStringLiteral("bypassOnlineAccount")).toBool(false);
    job.unattendOptions.localUsername =
        unattend.value(QStringLiteral("localUsername")).toString();
    job.unattendOptions.localPassword =
        unattend.value(QStringLiteral("localPassword")).toString();
    job.unattendOptions.disableTelemetry =
        unattend.value(QStringLiteral("disableTelemetry")).toBool(false);
  }

  if (!ok) {
    return fail(QCoreApplication::translate("Job", "Job contains an unknown value"));
  }
  if (job.devicePath.isEmpty() || !job.devicePath.startsWith(QLatin1String("/dev/"))) {
    return fail(QCoreApplication::translate("Job", "Job contains an invalid device path"));
  }
  if (job.imagePath.isEmpty() && job.mode != WriteMode::Format && job.mode != WriteMode::Erase) {
    return fail(QCoreApplication::translate("Job", "Job does not specify an image path"));
  }
  if (job.mode != WriteMode::Iso && !job.transforms.isEmpty()) {
    //--- В режиме DD образ копируется побайтово, а в режиме форматирования
    //    образа нет вовсе: модификации были бы не выполненной работой, а тихим no-op ---
    return fail(QCoreApplication::translate("Job",
                   "Image transformations are only supported in ISO mode"));
  }
  if (job.mode != WriteMode::Iso && job.persistenceBytes > 0) {
    //--- Persistence требует разметки и распаковки образа: в DD/форматировании no-op ---
    return fail(QCoreApplication::translate("Job",
                   "Persistence is only supported in ISO mode"));
  }
  if (job.extendedLabel && job.mode != WriteMode::Iso && job.mode != WriteMode::Format) {
    //--- В DD корень носителя — это байты образа, файлы дописать нельзя ---
    return fail(QCoreApplication::translate("Job",
                   "Extended label is only supported in ISO and Non bootable modes"));
  }
  if (job.eraseRandom && job.mode != WriteMode::Erase) {
    //--- Случайные данные — только у стирания: иначе это тихий no-op ---
    return fail(QCoreApplication::translate("Job",
                   "Random data option is only supported in erase mode"));
  }
  if (job.fullFormat && job.mode != WriteMode::Iso && job.mode != WriteMode::Format) {
    //--- В DD раздела нет: затирать нечего, а весь носитель затирает режим Erase ---
    return fail(QCoreApplication::translate("Job",
                   "Full format is only supported in ISO and Non bootable modes"));
  }
  if (job.mode == WriteMode::WindowsToGo) {
    //--- Windows To Go: только GPT + UEFI, редакция выбрана, путь к извлечённому
    //    WIM (если он задан) — абсолютный и без «..»: иначе привилегированный
    //    воркер писал бы туда, куда указал отправитель задания ---
    if (job.scheme != PartitionScheme::Gpt) {
      return fail(QCoreApplication::translate("Job",
                     "Windows To Go requires GPT partitioning"));
    }
    if (job.target != TargetSystem::Uefi) {
      return fail(QCoreApplication::translate("Job",
                     "Windows To Go requires UEFI target"));
    }
    if (job.wimIndex < 1) {
      return fail(QCoreApplication::translate("Job",
                     "Windows To Go requires a selected Windows edition"));
    }
    //--- Ответный файл пишется в образ и читается Windows: имя учётной записи
    //    проверяем теми же правилами, что и для ISO-режима (запрещённые
    //    символы Windows), иначе root-воркер запишет нерабочий ответный файл ---
    if (job.unattendOptions.bypassOnlineAccount) {
      QString unattendError;
      if (!WindowsUnattend::validate(job.unattendOptions, &unattendError)) {
        return fail(unattendError);
      }
    }
    if (!job.stagedWimPath.isEmpty()) {
      if (!QDir::isAbsolutePath(job.stagedWimPath)) {
        return fail(QCoreApplication::translate("Job",
                       "Windows To Go requires an absolute path to the staged Windows image"));
      }
      if (hasParentDirComponent(job.stagedWimPath)) {
        return fail(QCoreApplication::translate("Job",
                       "Windows To Go staged image path must not contain '..'"));
      }
    }
  }
  if (job.sectorSize != 512 && job.sectorSize != 4096) {
    //--- Логический сектор бывает 512 (512n/512e) или 4096 (4Kn): прочие
    //    значения — ошибка отправителя, а не «попробуем» ---
    return fail(QCoreApplication::translate("Job", "Unsupported logical sector size: %1")
                    .arg(job.sectorSize));
  }
  if (job.transforms.isEmpty() && job.transformReserveBytes > 0) {
    return fail(QCoreApplication::translate("Job",
                   "Job reserves space for transformations but has none"));
  }
  if (!job.transforms.isEmpty() && job.transformReserveBytes == 0) {
    //--- Резерв считает отправитель: без него разметка не узнает о модификациях
    //    и носитель может оказаться теснее, чем нужно содержимому ---
    job.transformReserveBytes = WindowsCustomizer::reserveBytesFor(job.transforms);
  }

  job.volumeLabel.truncate(fileSystemOption(job.fileSystem).maxLabelLength);
  if (!job.validateTransforms(error)) {
    return WriteJob{};
  }
  return job;
}

bool WriteJob::validateTransforms(QString *error) const
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };
  if (transforms.isEmpty()) {
    return true;
  }
  //--- Модификации — только для Windows-образов: для Linux ISO белый список
  //    путей (sources/efi/boot) всё равно недостаточен, а нужен он не был ---
  if (!isWindows) {
    return fail(QCoreApplication::translate("Job", "Transformations are only supported for Windows images"));
  }

  for (const TransformAction &action : transforms) {
    const bool usesFile = action.type == TransformAction::Type::InjectFile
                          || action.type == TransformAction::Type::ReplaceFile
                          || action.type == TransformAction::Type::DeleteFile
                          || action.type == TransformAction::Type::RenameFile
                          || action.type == TransformAction::Type::InjectUnattend;
    if (usesFile) {
      if (!isAllowedTransformRoot(action.targetPath)) {
        return fail(QCoreApplication::translate("Job", "Transformation path is outside the allowed locations: %1")
                        .arg(action.targetPath));
      }
      if (action.type == TransformAction::Type::RenameFile
          && !isAllowedTransformRoot(action.newName)) {
        return fail(QCoreApplication::translate("Job", "Transformation path is outside the allowed locations: %1")
                        .arg(action.newName));
      }
    }

    if (action.type == TransformAction::Type::PatchRegistry) {
      //--- Правится только SYSTEM-hive единственного загрузочного WIM и
      //    только ключ LabConfig — всё остальное в офлайн-правке не нужно ---
      if (action.wimPath.toLower() != QLatin1String("sources/boot.wim")) {
        return fail(QCoreApplication::translate("Job", "Registry transformation must target sources/boot.wim: %1")
                        .arg(action.wimPath));
      }
      if (action.hivePath.toLower() != QLatin1String("windows/system32/config/system")) {
        return fail(QCoreApplication::translate("Job", "Unsupported registry hive path: %1").arg(action.hivePath));
      }
      if (action.hivePrefix != RegistryHive::defaultPrefix()) {
        return fail(QCoreApplication::translate("Job", "Unsupported registry key prefix: %1").arg(action.hivePrefix));
      }
      if (action.hiveKeyPath.toLower() != QLatin1String("\\setup\\labconfig")) {
        return fail(QCoreApplication::translate("Job", "Unsupported registry key: %1").arg(action.hiveKeyPath));
      }
      if (action.injectIntoBootWim) {
        return fail(QCoreApplication::translate("Job", "Transformation has fields that do not match its type: %1")
                        .arg(action.targetPath));
      }
      for (const RegistryDword &value : action.values) {
        if (value.name.isEmpty() || value.name.size() > 255) {
          return fail(QCoreApplication::translate("Job", "Transformation has an invalid registry value name"));
        }
      }
      continue;
    }

    //--- Поля hive/registry не должны прилетать на файловые типы; wimPath
    //    разрешён только unattend, уходящему внутрь boot.wim ---
    const bool wimAllowed = action.type == TransformAction::Type::InjectUnattend
                            && action.injectIntoBootWim;
    if ((!wimAllowed && !action.wimPath.isEmpty())
        || !action.hivePath.isEmpty() || !action.hivePrefix.isEmpty()
        || !action.hiveKeyPath.isEmpty() || !action.values.isEmpty()
        || (action.injectIntoBootWim && !wimAllowed)) {
      return fail(QCoreApplication::translate("Job", "Transformation has fields that do not match its type: %1")
                      .arg(action.targetPath));
    }
  }
  return true;
}

} // namespace lufus