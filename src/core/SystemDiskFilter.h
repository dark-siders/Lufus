//--- Оценка безопасности носителя перед записью ---
//--- Жёсткий запрет на системные носители обязателен: цена ошибки — рабочая система ---
#pragma once

#include "core/DeviceInfo.h"
#include "core/MountInfo.h"

#include <QList>
#include <QString>

namespace lufsus {

enum class DeviceRisk {
  Safe,                  ///< можно писать без дополнительных вопросов
  RequiresConfirmation,  ///< внутренний диск или занятые разделы: нужен явный ответ
  Forbidden              ///< запись запрещена, кнопка старта недоступна
};

struct DeviceAssessment {
  DeviceRisk risk = DeviceRisk::Safe;
  QString reason;   ///< причина в понятных словах; пусто при DeviceRisk::Safe

  bool isForbidden() const { return risk == DeviceRisk::Forbidden; }
  bool requiresConfirmation() const { return risk == DeviceRisk::RequiresConfirmation; }
};

class SystemDiskFilter {
public:
  /// Оценка носителя по смонтированным разделам и составу устройства
  static DeviceAssessment assess(const DeviceInfo &device, const QList<MountEntry> &mounts);

  /// Записи монтирований, относящихся к устройству или его разделам
  static QList<MountEntry> mountsForDevice(const DeviceInfo &device,
                                           const QList<MountEntry> &mounts);

  /// Путь входит в число защищённых («/», «/boot/efi», «/nix/store»…)
  static bool isProtectedPath(const QString &mountPoint);

  /// Точка монтирования лежит внутри защищённой (например /boot/efi для /boot)
  static bool isInsideProtectedPath(const QString &mountPoint);
};

} // namespace lufsus