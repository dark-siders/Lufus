//--- Перечисление блочных устройств для выпадающего списка ---
//--- Источники: lsblk --json (разметка и серийники), sysfs (свойства), mountinfo (монтирования) ---
#pragma once

#include "core/DeviceInfo.h"
#include "core/MountInfo.h"

#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QString>

namespace lufus {

/// Поля sysfs, нужные для оценки носителя; путь к sysfs задаётся параметром,
/// чтобы разбор можно было тестировать на фикстурах
struct SysfsProbe {
  bool removable = false;
  bool readOnly = false;
  quint64 sizeBytes = 0;   ///< размер из size в секторах по 512 байт
  QString vendor;
  QString model;
  QString subsystem;        ///< шина: usb, scsi, nvme
  quint32 logicalSectorSize = 0;   ///< queue/logical_block_size
  quint32 physicalSectorSize = 0;  ///< queue/physical_block_size
};

class DeviceEnumerator {
public:
  struct Options {
    bool includeInternal = false; ///< Показывать внутренние диски (с предупреждением)
    bool demo = false;            ///< Демонстрационные устройства вместо реальных
    QString sysfsRoot = QStringLiteral("/sys");
  };

  struct Result {
    QList<DeviceInfo> devices;
    QString error;
  };

  /// Опрос выполняется в отдельном потоке, чтобы не блокировать интерфейс
  static QFuture<Result> enumerateAsync(const Options &options);

  /// Синхронный опрос; используется внутри enumerateAsync
  static Result probeDevices(const Options &options);

  static QList<DeviceInfo> demoDevices();

  /// Разбор вывода `lsblk --json`: собирает диски и их разделы в DeviceInfo
  static QList<DeviceInfo> parseLsblk(const QByteArray &json, const QList<MountEntry> &mounts,
                                      const QString &sysfsRoot = QStringLiteral("/sys"));

  /// Свойства одного диска из sysfs
  static SysfsProbe readSysfs(const QString &sysfsRoot, const QString &kernelName);

  /// Сопоставление с таблицей монтирований: systemDisk, занятые разделы, ротация
  static void applyMounts(DeviceInfo *device, const QList<MountEntry> &mounts);

private:
  /// Выполняет внешнюю команду и отдаёт stdout; stderr — в error
  static QByteArray runCommand(const QString &program, const QStringList &arguments,
                               QString *error);
};

} // namespace lufus