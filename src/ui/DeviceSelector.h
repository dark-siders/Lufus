//--- Выбор носителя: список USB-накопителей и обновление списка ---
#pragma once

#include "core/DeviceInfo.h"
#include "core/MountInfo.h"
#include "core/SystemDiskFilter.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QLabel;
class QToolButton;

namespace lufsus {

class DeviceSelector : public QWidget {
  Q_OBJECT

public:
  explicit DeviceSelector(QWidget *parent = nullptr);

  /// Переносит новый список устройств; в комбинацию попадают только доступные
  void setDevices(const QList<DeviceInfo> &devices);

  bool hasSelection() const;
  /// Выбранный носитель можно писать (не системный, не подкачка, не LVM/LUKS)
  bool isSelectionWritable() const;
  DeviceInfo selectedDevice() const;
  DeviceAssessment selectedAssessment() const;
  void clearSelection();

  /// Состояние переключателя «показать системные диски» (без сигнала)
  bool includeInternal() const;
  void setIncludeInternal(bool on);

  /// Обновить подписи после смены языка интерфейса
  void retranslate();

Q_SIGNALS:
  void selectionChanged(bool valid);
  void refreshRequested();
  void badBlocksRequested(const lufsus::DeviceInfo &device);
  void includeInternalToggled(bool checked);

private:
  void rebuildCombo();
  void selectFirstWritable();

  QLabel *m_caption = nullptr;
  QComboBox *m_combo = nullptr;
  QToolButton *m_refreshButton = nullptr;
  QToolButton *m_badBlocksButton = nullptr;
  QToolButton *m_internalButton = nullptr;
  QList<DeviceInfo> m_devices;
  QList<MountEntry> m_mounts;
};

} // namespace lufsus