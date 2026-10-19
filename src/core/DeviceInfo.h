//--- Описание блочного устройства, полученное из lsblk/sysfs ---
#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>

namespace lufus {

struct DeviceInfo {
  QString path;            ///< /dev/sdb
  QString model;           ///< «Samsung Flash Drive»
  QString vendor;
  QString serial;
  QString transport;       ///< usb, sata, nvme…
  QString bus;             ///< usb, scsi, nvme
  QString majorMinor;      ///< «8:16» — точное сопоставление с mountinfo
  quint64 size = 0;

  bool removable = false;
  bool readOnly = false;
  bool hasMountedPartitions = false;
  bool systemDisk = false; ///< На нём смонтированы системные каталоги
  bool writable = false;

  QStringList mountPoints;
  QStringList fileSystems;
  QStringList partitionPaths;
  QStringList partitionMajorMinors;
  QString partitionScheme;  ///< «gpt», «dos» — текущая разметка носителя

  /// Логический размер сектора (512 у 512e/512n, 4096 у 4Kn). Именно в этих
  /// единицах ядро и таблица разделов адресуют блоки. 0 — не определено.
  quint32 logicalSectorSize = 0;
  /// Физический размер сектора (обычно 4096 у 512e/4Kn). Только для выбора
  /// выравнивания и предупреждений. 0 — не определено.
  quint32 physicalSectorSize = 0;

  QString displayName() const;
  QString detailText() const;
};

} // namespace lufus

Q_DECLARE_METATYPE(lufus::DeviceInfo)