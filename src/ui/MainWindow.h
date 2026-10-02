//--- Главное окно: компоновка повторяет Rufus (устройство, образ, опции, статус) ---
#pragma once

#include "core/DeviceEnumerator.h"
#include "core/DeviceInfo.h"
#include "core/Job.h"
#include "core/Progress.h"
#include "core/Types.h"

#include <QFutureWatcher>
#include <QMainWindow>

class QLabel;
class QComboBox;
class QPushButton;
class QToolButton;

namespace lufsus {

class DeviceSelector;
class ImageOptionsPanel;
class LogDock;
class ProgressPanel;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  MainWindow(bool demoDevices, QWidget *parent = nullptr, bool includeInternal = false);
  ~MainWindow() override;

private Q_SLOTS:
  void refreshDevices();
  void onDeviceSelected(bool valid);
  void onSelectImage();
  void onBootModeChanged();
  void onOptionsChanged();
  void onStartClicked();
  void showAbout();
  void showFullLog();
  void showBadBlocks(const lufsus::DeviceInfo &device);

private:
  void buildUi();
  void applyStartButtonState();
  void updateDriveSizeLabel();
  WriteMode currentMode() const;
  void log(LogLevel level, const QString &message);
  void reportCompatibility();
  WriteJob currentJob() const;

  bool m_demoDevices = false;
  bool m_includeInternal = false;
  QString m_imagePath;
  quint64 m_imageSize = 0;

  DeviceSelector *m_deviceSelector = nullptr;
  QComboBox *m_bootCombo = nullptr;
  QToolButton *m_alternativesButton = nullptr;
  QPushButton *m_selectButton = nullptr;
  QLabel *m_imageSizeLabel = nullptr;
  ImageOptionsPanel *m_options = nullptr;
  ProgressPanel *m_progress = nullptr;
  LogDock *m_logDock = nullptr;
  QLabel *m_modeLabel = nullptr;
  QLabel *m_driveSizeLabel = nullptr;
  QPushButton *m_startButton = nullptr;
  QToolButton *m_extendedButton = nullptr;
  QPushButton *m_aboutButton = nullptr;

  QFutureWatcher<DeviceEnumerator::Result> *m_deviceWatcher = nullptr;
};

} // namespace lufsus