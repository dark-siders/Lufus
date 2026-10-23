//--- Панель «Image options»: схема разделов, целевая система, ФС, кластер, метка ---
#pragma once

#include "core/Types.h"
#include "core/IsoImage.h"
#include "core/windows/WimTool.h"

#include <QList>
#include <QTemporaryDir>
#include <QWidget>
#include <atomic>
#include <memory>

class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QToolButton;
class QPushButton;
class QTimer;
template <class T>
class QFutureWatcher;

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

  /// Режим Windows To Go: схема/цель/ФС/кластер/метка и extended label отключаются,
  /// показывается выбор редакции Windows
  void setWtgMode(bool wtgMode);
  bool wtgMode() const { return m_wtgMode; }

  /// Запустить фоновое чтение списка редакций из установочного образа Windows
  void scanWindowsEditions(const QString &imagePath);
  /// Отменить текущее сканирование
  void cancelWindowsEditionScan();
  /// Готов ли список редакций для выбранного образа
  bool windowsEditionsReady() const;
  /// Индекс выбранной редакции WIM (1-based), 0 — не выбрано
  int windowsEditionIndex() const;
  /// Список редакций
  QList<WimImageInfo> windowsEditions() const { return m_editions; }
  /// Путь к извлечённому WIM для передачи в задание (может быть пустым)
  QString stagedWimPath() const { return m_stagedWimPath; }
  /// Сообщение о состоянии сканирования редакций
  QString windowsEditionsStatus() const;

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
  struct EditionScanResult {
    bool ok = false;
    bool cancelled = false;
    QString error;
    QList<WimImageInfo> editions;
    std::shared_ptr<QTemporaryDir> staging;
    QString stagedWimPath;
    QString imagePath;
  };

  void rebuildClusterSizes();
  void fillFileSystems();
  void updateLabelLimit();
  void showInfo(const QString &text);
  void updateLargeSquashfsWarning();
  void updateEditionUi();
  void onEditionScanFinished();

  QLabel *m_optionsCaption = nullptr;
  QLabel *m_schemeCaption = nullptr;
  QLabel *m_targetCaption = nullptr;
  QLabel *m_fileSystemCaption = nullptr;
  QLabel *m_clusterCaption = nullptr;
  QLabel *m_editionCaption = nullptr;
  QComboBox *m_schemeCombo = nullptr;
  QComboBox *m_targetCombo = nullptr;
  QComboBox *m_fileSystemCombo = nullptr;
  QComboBox *m_clusterCombo = nullptr;
  QComboBox *m_editionCombo = nullptr;
  QToolButton *m_fileSystemInfo = nullptr;
  QLabel *m_labelCaption = nullptr;
  QToolButton *m_labelInfo = nullptr;
  QLineEdit *m_labelEdit = nullptr;
  QCheckBox *m_extendedLabelCheck = nullptr;
  QLabel *m_warningLabel = nullptr;           ///< Предупреждение о squashfs > 4 ГБ
  QPushButton *m_switchToDdButton = nullptr;  ///< Кнопка «Переключить в DD-режим»
  QLabel *m_editionStatus = nullptr;
  QPushButton *m_editionCancelButton = nullptr;

  bool m_active = false;
  bool m_ddMode = false;
  bool m_formatMode = false;
  bool m_wtgMode = false;
  bool m_extendedLabelAvailable = true;
  IsoImageInfo m_isoInfo;  ///< Информация об образе для предупреждений

  QFutureWatcher<EditionScanResult> *m_editionWatcher = nullptr;
  QTimer *m_editionProgressTimer = nullptr;
  std::shared_ptr<std::atomic_bool> m_editionCancel;
  std::shared_ptr<std::atomic_int> m_editionPercent;
  std::shared_ptr<QTemporaryDir> m_staging;
  QString m_stagedWimPath;
  QString m_scannedImagePath;
  QList<WimImageInfo> m_editions;
  QString m_editionStatusText;
  bool m_editionScanning = false;
  bool m_editionOk = false;
};

} // namespace lufus