//--- Панель «Image options»: схема разделов, целевая система, ФС, кластер, метка ---
#pragma once

#include "core/Types.h"
#include "core/IsoImage.h"

#include <QWidget>

class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QToolButton;
class QPushButton;

namespace lufus {

class ImageOptionsPanel : public QWidget {
  Q_OBJECT

public:
  explicit ImageOptionsPanel(QWidget *parent = nullptr);

  /// Включает или выключает элементы управления (серым, как в Rufus)
  void setActive(bool active);
  /// В режиме DD параметры разметки не применяются
  void setDdMode(bool ddMode);
  /// Режим «Non bootable»: target system выключен, ФС ограничен читаемыми
  /// Windows (FAT32/NTFS/exFAT, без ext4)
  void setFormatMode(bool formatMode);
  /// autorun.inf + иконка дописываются только в ISO/Non bootable: в DD и
  /// стирании файлы в корень не добавляются
  void setExtendedLabelAvailable(bool available);
  bool extendedLabel() const;

  void setVolumeLabel(const QString &label);
  QString volumeLabel() const;

  PartitionScheme scheme() const;
  TargetSystem target() const;
  FileSystemKind fileSystem() const;
  quint32 clusterSize() const;

  /// Предупреждение о совместимости текущей комбинации, пустая строка — всё в порядке
  QString compatibilityWarning() const;

  /// Установить информацию об образе ISO для показа предупреждений
  /// (squashfs > 4 ГБ и т.д.)
  void setIsoInfo(const IsoImageInfo &info);

  /// Обновить все надписи после смены языка интерфейса
  void retranslate();

Q_SIGNALS:
  void optionsChanged();
  /// Пользователь запросил переключение в DD-режим (для squashfs > 4 ГБ в BIOS)
  void switchToDdModeRequested();

private:
  void rebuildClusterSizes();
  void fillFileSystems();
  void updateLabelLimit();
  void showInfo(const QString &text);
  void updateLargeSquashfsWarning();

  QLabel *m_optionsCaption = nullptr;
  QLabel *m_schemeCaption = nullptr;
  QLabel *m_targetCaption = nullptr;
  QLabel *m_fileSystemCaption = nullptr;
  QLabel *m_clusterCaption = nullptr;
  QComboBox *m_schemeCombo = nullptr;
  QComboBox *m_targetCombo = nullptr;
  QComboBox *m_fileSystemCombo = nullptr;
  QComboBox *m_clusterCombo = nullptr;
  QToolButton *m_fileSystemInfo = nullptr;
  QLabel *m_labelCaption = nullptr;
  QToolButton *m_labelInfo = nullptr;
  QLineEdit *m_labelEdit = nullptr;
  QCheckBox *m_extendedLabelCheck = nullptr;
  QLabel *m_warningLabel = nullptr;           ///< Предупреждение о squashfs > 4 ГБ
  QPushButton *m_switchToDdButton = nullptr;  ///< Кнопка «Переключить в DD-режим»

  bool m_active = false;
  bool m_ddMode = false;
  bool m_formatMode = false;
  bool m_extendedLabelAvailable = true;
  IsoImageInfo m_isoInfo;  ///< Информация об образе для предупреждений
};

} // namespace lufus