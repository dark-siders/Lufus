//--- Описание блочного устройства, полученное из lsblk/sysfs ---
#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>

namespace lufsus {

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

  QString displayName() const;
  QString detailText() const;
};

} // namespace lufsus

Q_DECLARE_METATYPE(lufsus::DeviceInfo)