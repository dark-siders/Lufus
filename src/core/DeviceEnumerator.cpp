#include "core/DeviceEnumerator.h"

#include "core/SystemDiskFilter.h"

#include <QtConcurrent/QtConcurrentRun>

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QProcess>

#include <unistd.h>

namespace lufus {
namespace {
/// Значение lsblk может быть null, строкой или списком (несколько точек монтирования)
QStringList stringListField(const QJsonValue &value)
{
  QStringList result;
  if (value.isString()) {
    const QString text = value.toString().trimmed();
    if (!text.isEmpty()) {
      result.append(text);
    }
  } else if (value.isArray()) {
    for (const QJsonValue &item : value.toArray()) {
      const QString text = item.toString().trimmed();
      if (!text.isEmpty()) {
        result.append(text);
      }
    }
  }
  return result;
}

/// Модель и вендор в lsblk часто идут с хвостовыми пробелами
QString tidy(const QString &value)
{
  return value.simplified();
}

bool readSysfsFlag(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return false;
  }
  return file.readAll().trimmed() == QByteArrayLiteral("1");
}

quint64 readSysfsNumber(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return 0;
  }
  bool ok = false;
  const quint64 value = file.readAll().trimmed().toULongLong(&ok);
  return ok ? value : 0;
}

QString readSysfsText(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return QString();
  }
  return tidy(QString::fromUtf8(file.readAll()));
}

/// Виртуальные и непишущие устройства в список не попадают
bool isUsableDiskName(const QString &kernelName)
{
  static const QStringList skipped = {
      QStringLiteral("loop"), QStringLiteral("ram"),  QStringLiteral("zram"),
      QStringLiteral("fd"),   QStringLiteral("sr"),   QStringLiteral("dm-"),
      QStringLiteral("md"),   QStringLiteral("nbd"),
  };
  for (const QString &prefix : skipped) {
    if (kernelName.startsWith(prefix)) {
      return false;
    }
  }
  return !kernelName.isEmpty();
}

} // namespace

QList<DeviceInfo> DeviceEnumerator::demoDevices()
{
  DeviceInfo usb1;
  usb1.path = QStringLiteral("/dev/sdb");
  usb1.vendor = QStringLiteral("Samsung");
  usb1.model = QStringLiteral("Flash Drive FIT");
  usb1.serial = QStringLiteral("0A1B2C3D4E5F6071");
  usb1.transport = QStringLiteral("usb");
  usb1.bus = QStringLiteral("usb");
  usb1.size = 15631539456ULL;
  usb1.removable = true;
  usb1.writable = true;
  usb1.logicalSectorSize = 512;
  usb1.physicalSectorSize = 4096;

  DeviceInfo usb2;
  usb2.path = QStringLiteral("/dev/sdc");
  usb2.vendor = QStringLiteral("Kingston");
  usb2.model = QStringLiteral("DataTraveler 3.0");
  usb2.serial = QStringLiteral("60A44C4128AF");
  usb2.transport = QStringLiteral("usb");
  usb2.bus = QStringLiteral("usb");
  usb2.size = 29065487104ULL;
  usb2.removable = true;
  usb2.writable = true;
  usb2.hasMountedPartitions = true;
  usb2.mountPoints << QStringLiteral("/media/usb-stick");
  usb2.fileSystems << QStringLiteral("vfat");
  usb2.partitionScheme = QStringLiteral("dos");
  usb2.partitionPaths << QStringLiteral("/dev/sdc1");
  usb2.logicalSectorSize = 512;
  usb2.physicalSectorSize = 512;

  DeviceInfo system;
  system.path = QStringLiteral("/dev/nvme0n1");
  system.model = QStringLiteral("Solid State Disk");
  system.serial = QStringLiteral("S5GXNX0T512345");
  system.transport = QStringLiteral("nvme");
  system.bus = QStringLiteral("nvme");
  system.size = 488385624576ULL;
  system.writable = true;
  system.systemDisk = true;
  system.hasMountedPartitions = true;
  system.mountPoints << QStringLiteral("/") << QStringLiteral("/nix");
  system.fileSystems << QStringLiteral("btrfs");
  system.partitionScheme = QStringLiteral("gpt");
  system.partitionPaths << QStringLiteral("/dev/nvme0n1p1") << QStringLiteral("/dev/nvme0n1p2");
  system.logicalSectorSize = 512;
  system.physicalSectorSize = 4096;

  return {usb1, usb2, system};
}

SysfsProbe DeviceEnumerator::readSysfs(const QString &sysfsRoot, const QString &kernelName)
{
  SysfsProbe probe;
  if (kernelName.isEmpty()) {
    return probe;
  }

  const QString base = sysfsRoot + QStringLiteral("/block/") + kernelName;
  probe.removable = readSysfsFlag(base + QStringLiteral("/removable"));
  probe.readOnly = readSysfsFlag(base + QStringLiteral("/ro"));
  probe.sizeBytes = readSysfsNumber(base + QStringLiteral("/size")) * 512ULL;
  probe.vendor = readSysfsText(base + QStringLiteral("/device/vendor"));
  probe.model = readSysfsText(base + QStringLiteral("/device/model"));
  probe.subsystem = QFileInfo(QFileInfo(base + QStringLiteral("/subsystem")).symLinkTarget())
                        .fileName();
  //--- Advanced format: логический сектор задаёт адресацию LBA (512 у 512e,
  //    4096 у 4Kn), физический — фактический размер стирания. Отсутствие файла
  //    означает 0 (неизвестно) ---
  probe.logicalSectorSize =
      quint32(readSysfsNumber(base + QStringLiteral("/queue/logical_block_size")));
  probe.physicalSectorSize =
      quint32(readSysfsNumber(base + QStringLiteral("/queue/physical_block_size")));
  return probe;
}

void DeviceEnumerator::applyMounts(DeviceInfo *device, const QList<MountEntry> &mounts)
{
  if (device == nullptr) {
    return;
  }

  const QList<MountEntry> own = SystemDiskFilter::mountsForDevice(*device, mounts);
  for (const MountEntry &entry : own) {
    if (!entry.mountPoint.isEmpty() && !device->mountPoints.contains(entry.mountPoint)) {
      device->mountPoints.append(entry.mountPoint);
    }
    if (!entry.fsType.isEmpty() && !device->fileSystems.contains(entry.fsType)) {
      device->fileSystems.append(entry.fsType);
    }
    if (SystemDiskFilter::isProtectedPath(entry.mountPoint)
        || SystemDiskFilter::isInsideProtectedPath(entry.mountPoint)) {
      device->systemDisk = true;
    }
  }

  device->mountPoints.removeDuplicates();
  device->fileSystems.removeDuplicates();
  device->hasMountedPartitions = !own.isEmpty();
}

QList<DeviceInfo> DeviceEnumerator::parseLsblk(const QByteArray &json, const QList<MountEntry> &mounts,
                                               const QString &sysfsRoot)
{
  QList<DeviceInfo> devices;

  QJsonParseError parseError{};
  const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
  if (parseError.error != QJsonParseError::NoError) {
    return devices;
  }

  const QJsonArray blockDevices = document.object().value(QStringLiteral("blockdevices")).toArray();
  for (const QJsonValue &diskValue : blockDevices) {
    const QJsonObject disk = diskValue.toObject();
    if (disk.value(QStringLiteral("type")).toString() != QLatin1String("disk")) {
      continue;
    }

    const QString path = disk.value(QStringLiteral("name")).toString();
    const QString kernelName = QFileInfo(path).fileName();
    if (!isUsableDiskName(kernelName)) {
      continue;
    }

    DeviceInfo info;
    info.path = path;
    info.majorMinor = disk.value(QStringLiteral("maj:min")).toString();
    info.model = tidy(disk.value(QStringLiteral("model")).toString());
    info.vendor = tidy(disk.value(QStringLiteral("vendor")).toString());
    info.serial = tidy(disk.value(QStringLiteral("serial")).toString());
    info.transport = disk.value(QStringLiteral("tran")).toString();
    info.size = static_cast<quint64>(disk.value(QStringLiteral("size")).toDouble());
    info.removable = disk.value(QStringLiteral("rm")).toBool();
    info.readOnly = disk.value(QStringLiteral("ro")).toBool();
    info.partitionScheme = disk.value(QStringLiteral("pttype")).toString();

    const SysfsProbe probe = readSysfs(sysfsRoot, kernelName);
    //--- У обычных дисков symlink subsystem ведёт в bus/block: это не шина, а класс устройства ---
    if (info.transport.isEmpty() && !probe.subsystem.isEmpty()
        && probe.subsystem != QLatin1String("block")) {
      info.bus = probe.subsystem;
    } else if (info.transport == QLatin1String("usb")) {
      info.bus = QStringLiteral("usb");
    }
    if (info.vendor.isEmpty()) {
      info.vendor = probe.vendor;
    }
    if (info.model.isEmpty()) {
      info.model = probe.model;
    }
    info.removable = info.removable || probe.removable;
    info.readOnly = info.readOnly || probe.readOnly;
    if (info.size == 0 && probe.sizeBytes > 0) {
      info.size = probe.sizeBytes;
    }
    //--- lsblk отдаёт LOG-SEC/PHY-SEC; sysfs — резерв, если поля пустые ---
    info.logicalSectorSize =
        quint32(disk.value(QStringLiteral("log-sec")).toDouble());
    info.physicalSectorSize =
        quint32(disk.value(QStringLiteral("phy-sec")).toDouble());
    if (info.logicalSectorSize == 0) {
      info.logicalSectorSize = probe.logicalSectorSize;
    }
    if (info.physicalSectorSize == 0) {
      info.physicalSectorSize = probe.physicalSectorSize;
    }

    const QJsonArray children = disk.value(QStringLiteral("children")).toArray();
    for (const QJsonValue &partValue : children) {
      const QJsonObject part = partValue.toObject();
      if (part.value(QStringLiteral("type")).toString() != QLatin1String("part")) {
        continue;
      }
      info.partitionPaths.append(part.value(QStringLiteral("name")).toString());
      const QString partNumber = part.value(QStringLiteral("maj:min")).toString();
      if (!partNumber.isEmpty()) {
        info.partitionMajorMinors.append(partNumber);
      }
      info.fileSystems += stringListField(part.value(QStringLiteral("fstype")));
      info.mountPoints += stringListField(part.value(QStringLiteral("mountpoint")));
    }

    applyMounts(&info, mounts);
    devices.append(info);
  }

  return devices;
}

QByteArray DeviceEnumerator::runCommand(const QString &program, const QStringList &arguments,
                                        QString *error)
{
  QProcess process;
  process.start(program, arguments);

  if (!process.waitForStarted(5000)) {
    if (error != nullptr) {
      *error = QStringLiteral("Failed to launch %1: %2").arg(program, process.errorString());
    }
    return {};
  }
  if (!process.waitForFinished(20000)) {
    process.kill();
    process.waitForFinished(1000);
    if (error != nullptr) {
      *error = QStringLiteral("%1 не ответил вовремя").arg(program);
    }
    return {};
  }

  const QByteArray output = process.readAllStandardOutput();
  const QString errors = QString::fromUtf8(process.readAllStandardError()).trimmed();

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    if (error != nullptr) {
      *error = errors.isEmpty()
                   ? QStringLiteral("%1 завершился с кодом %2").arg(program).arg(process.exitCode())
                   : errors;
    }
    return {};
  }

  return output;
}

DeviceEnumerator::Result DeviceEnumerator::probeDevices(const Options &options)
{
  Result result;

  if (options.demo) {
    const QList<DeviceInfo> devices = demoDevices();
    for (const DeviceInfo &device : devices) {
      if (options.includeInternal || !device.systemDisk) {
        result.devices.append(device);
      }
    }
    return result;
  }

  const QList<MountEntry> mounts = MountInfo::read();

  QString error;
  const QByteArray output = runCommand(
      QStringLiteral("lsblk"),
      {QStringLiteral("--json"), QStringLiteral("--bytes"), QStringLiteral("--paths"),
       QStringLiteral("--output"),
       QStringLiteral("NAME,MAJ:MIN,TYPE,PTTYPE,MODEL,VENDOR,SERIAL,SIZE,TRAN,RM,RO,MOUNTPOINT,FSTYPE,PARTTYPE,PKNAME,LOG-SEC,PHY-SEC")},
      &error);
  if (output.isEmpty()) {
    result.error = error.isEmpty() ? QStringLiteral("lsblk не вернул данных") : error;
    return result;
  }

  const QList<DeviceInfo> parsed = parseLsblk(output, mounts, options.sysfsRoot);
  for (DeviceInfo device : parsed) {
    device.writable = ::access(QFile::encodeName(device.path).constData(), W_OK) == 0;
    if (!options.includeInternal && !device.removable
        && device.transport.compare(QLatin1String("usb"), Qt::CaseInsensitive) != 0) {
      continue;
    }
    result.devices.append(device);
  }

  //--- Пустой список — это не ошибка: значит, USB-накопителей не подключено ---
  return result;
}

QFuture<DeviceEnumerator::Result> DeviceEnumerator::enumerateAsync(const Options &options)
{
  return QtConcurrent::run([options]() { return probeDevices(options); });
}

} // namespace lufus