#include "core/DeviceInfo.h"

#include "core/Types.h"

namespace lufsus {

QString DeviceInfo::displayName() const
{
  QString name = model.trimmed();
  if (name.isEmpty()) {
    name = vendor.trimmed();
  }
  if (name.isEmpty()) {
    name = QStringLiteral("Drive with no model");
  }
  if (!serial.trimmed().isEmpty()) {
    name += QStringLiteral(" (") + serial.trimmed() + QStringLiteral(")");
  }
  return QStringLiteral("%1: %2").arg(path, name);
}

QString DeviceInfo::detailText() const
{
  QStringList parts;
  parts << formatSize(size);
  parts << transport.toUpper();
  if (!bus.isEmpty() && bus != transport) {
    parts << bus.toUpper();
  }

  if (systemDisk) {
    parts << QStringLiteral("system disk - writing is forbidden");
  } else if (readOnly) {
    parts << QStringLiteral("read-only");
  } else if (hasMountedPartitions) {
    parts << QStringLiteral("partitions mounted: %1").arg(mountPoints.join(QStringLiteral(", ")));
  } else if (!partitionScheme.isEmpty()) {
    parts << partitionScheme.toUpper();
  }

  if (!fileSystems.isEmpty()) {
    parts << fileSystems.join(QStringLiteral(", "));
  }

  return parts.join(QStringLiteral("  "));
}

} // namespace lufsus