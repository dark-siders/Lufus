#include "core/SystemDiskFilter.h"

#include <QCoreApplication>
#include <QStringList>

namespace lufsus {
namespace {

/// ФС, из-за которых носитель нельзя перезаписывать без разрушения томов
bool isDestructiveFs(const QString &fsType)
{
  static const QStringList blocked = {
      QStringLiteral("lvm2"),    QStringLiteral("LVM2_member"), QStringLiteral("crypto_LUKS"),
      QStringLiteral("md"),      QStringLiteral("raid"),       QStringLiteral("mdraid"),
      QStringLiteral("isw_raid_member"), QStringLiteral("zfs_member"),
  };
  return blocked.contains(fsType, Qt::CaseInsensitive);
}

/// ФС носителя принадлежит источнику: /dev/sda + 1 или /dev/nvme0n1 + p3
bool sourceMatchesDevice(const QString &source, const DeviceInfo &device)
{
  if (source.isEmpty() || source == QLatin1String("none")) {
    return false;
  }
  if (source == device.path || device.partitionPaths.contains(source)) {
    return true;
  }

  const QString prefix = device.path;
  if (!prefix.startsWith(QLatin1String("/dev/")) || !source.startsWith(prefix)) {
    return false;
  }
  const int tail = source.size() - prefix.size();
  if (tail <= 0) {
    return false;
  }
  const QChar next = source.at(prefix.size());
  return next.isDigit()
         || (next == QLatin1Char('p') && tail > 1 && source.at(prefix.size() + 1).isDigit());
}

QString joinMountPoints(const QStringList &points)
{
  QStringList shown = points;
  shown.sort();
  if (shown.size() > 4) {
    shown = shown.mid(0, 4)
            << QCoreApplication::translate("SystemDiskFilter", "%1 и ещё").arg(shown.size() - 4);
  }
  return shown.join(QStringLiteral(", "));
}

} // namespace

bool SystemDiskFilter::isProtectedPath(const QString &mountPoint)
{
  return protectedMountPoints().contains(mountPoint);
}

bool SystemDiskFilter::isInsideProtectedPath(const QString &mountPoint)
{
  for (const QString &protectedPoint : protectedMountPoints()) {
    if (mountPoint.startsWith(protectedPoint + QLatin1Char('/'))) {
      return true;
    }
  }
  return false;
}

QList<MountEntry> SystemDiskFilter::mountsForDevice(const DeviceInfo &device,
                                                    const QList<MountEntry> &mounts)
{
  QList<MountEntry> result;

  for (const MountEntry &entry : mounts) {
    const bool byNumber = (!device.majorMinor.isEmpty() && entry.majorMinor == device.majorMinor)
                          || device.partitionMajorMinors.contains(entry.majorMinor);
    if (byNumber || sourceMatchesDevice(entry.blockDevice, device)) {
      result.append(entry);
    }
  }

  return result;
}

DeviceAssessment SystemDiskFilter::assess(const DeviceInfo &device, const QList<MountEntry> &mounts)
{
  DeviceAssessment assessment;

  if (device.path.isEmpty()) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Носитель не определён");
    return assessment;
  }
  if (device.size == 0) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Носитель отдаёт нулевой размер");
    return assessment;
  }
  if (device.readOnly) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Носитель защищён от записи системой");
    return assessment;
  }

  const QList<MountEntry> own = mountsForDevice(device, mounts);

  //--- Жёсткий запрет: системные каталоги на этом носителе ---
  QStringList systemPoints;
  QStringList swapPoints;
  QStringList volumeManagers;
  QStringList busyPoints;

  for (const MountEntry &entry : own) {
    if (isProtectedPath(entry.mountPoint) || isInsideProtectedPath(entry.mountPoint)) {
      systemPoints.append(entry.mountPoint);
    } else {
      busyPoints.append(entry.mountPoint);
    }
    if (entry.fsType.compare(QLatin1String("swap"), Qt::CaseInsensitive) == 0) {
      swapPoints.append(entry.mountPoint);
    }
    if (isDestructiveFs(entry.fsType)) {
      volumeManagers.append(entry.fsType);
    }
  }

  //--- ФС носителя проверяем и для ненабранных разделов (LVM/LUKS не монтируются) ---
  for (const QString &fsType : device.fileSystems) {
    if (isDestructiveFs(fsType) && !volumeManagers.contains(fsType)) {
      volumeManagers.append(fsType);
    }
  }

  if (!systemPoints.isEmpty()) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Системный носитель: смонтировано %1")
                            .arg(joinMountPoints(systemPoints));
    return assessment;
  }
  if (!swapPoints.isEmpty()) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Раздел подкачки %1 используется системой")
                            .arg(joinMountPoints(swapPoints));
    return assessment;
  }
  if (!volumeManagers.isEmpty()) {
    QStringList unique = volumeManagers;
    unique.sort();
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Носитель занят менеджером томов или шифрованием (%1)")
                            .arg(unique.join(QStringLiteral(", ")));
    return assessment;
  }
  if (device.systemDisk) {
    assessment.risk = DeviceRisk::Forbidden;
    assessment.reason = QStringLiteral("Системный носитель");
    return assessment;
  }

  //--- Дальше только предупреждения: Rufus спрашивает подтверждение ---
  QStringList warnings;

  if (!busyPoints.isEmpty()) {
    warnings.append(QStringLiteral("разделы заняты (%1) и будут размонтированы")
                        .arg(joinMountPoints(busyPoints)));
  }
  if (!device.removable && device.transport.compare(QLatin1String("usb"), Qt::CaseInsensitive) != 0) {
    warnings.append(QStringLiteral("внутренний диск, а не флешка"));
  }
  if (!device.partitionPaths.isEmpty()) {
    warnings.append(QStringLiteral("на носителе есть данные — они будут уничтожены"));
  }
  if (device.serial.isEmpty() && !device.removable) {
    warnings.append(QStringLiteral("серийный номер не читается — проверьте, что это нужный диск"));
  }

  if (!warnings.isEmpty()) {
    assessment.risk = DeviceRisk::RequiresConfirmation;
    assessment.reason = warnings.join(QStringLiteral("; "));
  }

  return assessment;
}

} // namespace lufsus