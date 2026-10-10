//--- Главное окно: компоновка повторяет Rufus (устройство, образ, опции, статус) ---
#pragma once

#include "core/DeviceEnumerator.h"
#include "core/DeviceInfo.h"
#include "core/Job.h"
#include "core/Progress.h"
#include "core/RootAuthority.h"
#include "core/TranslationManager.h"
#include "core/Types.h"
#include "core/windows/UnattendOptions.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QSettings>

class QLabel;
class QComboBox;
class QPushButton;
class QToolButton;
class QMenu;

namespace lufsus {

class DeviceSelector;
class ImageOptionsPanel;
class LogDock;
class PersistencePanel;
class ProgressPanel;

enum class Theme {
  System,
  Light,
  Dark
};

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
  void onWriteProgress(const Progress &progress);
  void onWriteLog(const QString &message);
  void onWriteFinished(const QString &error, const IsoWriter::Result &result, quint64 bytesWritten);
  void showAbout();
  void showFullLog();
  void showBadBlocks(const lufsus::DeviceInfo &device);
  void onThemeChanged(Theme theme);
  void onLanguageChanged(TranslationManager::Language language);

private:
  void buildUi();
  void buildThemeMenu();
  void applyStartButtonState();
  void updateDriveSizeLabel();
  WriteMode currentMode() const;
  void log(LogLevel level, const QString &message);
  void reportCompatibility();
  WriteJob currentJob() const;
  /// Диалог Windows-модификаций и план преобразований в задание.
  /// false — запись не начинается: пользователь отказался или план не построен.
  bool prepareWindowsCustomization(WriteJob *job);
  /// Persistence доступен только для casper-образов; пересчитывает поддержку
  void updatePersistenceSupport();
  /// Предел размера persistence по свободному месту на выбранном носителе
  void updatePersistenceLimits();
  void startWrite();
  void cancelWrite();
  void applySelectedImage(const QString &fileName, bool logIt);
  void applyTheme(Theme theme);
  void loadSettings();
  void saveSettings();
  /// Перерисовать все надписи после смены языка интерфейса
  void retranslateUi();
  void changeEvent(QEvent *event) override;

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
  PersistencePanel *m_persistence = nullptr;
  ProgressPanel *m_progress = nullptr;
  LogDock *m_logDock = nullptr;
  QLabel *m_modeLabel = nullptr;
  QLabel *m_driveSizeLabel = nullptr;
  QPushButton *m_startButton = nullptr;
  QToolButton *m_extendedButton = nullptr;
  QPushButton *m_aboutButton = nullptr;

  QFutureWatcher<DeviceEnumerator::Result> *m_deviceWatcher = nullptr;
  RootAuthority *m_rootAuthority = nullptr;
  TranslationManager *m_translationManager = nullptr;
  bool m_writing = false;

  QSettings m_settings;
  Theme m_currentTheme = Theme::System;

  /// Опции Windows-модификаций для следующего диалога. Пароль живёт только
  /// в памяти: в настройки он не пишется.
  UnattendOptions m_windowsOptions;

  QMenu *m_themeMenu = nullptr;
  QMenu *m_languageMenu = nullptr;
  /// Кнопки в меню, чтобы обновлять подписи при смене языка
  QAction *m_actBootIso = nullptr;
  QAction *m_actBootDd = nullptr;
  QAction *m_actThemeSystem = nullptr;
  QAction *m_actThemeLight = nullptr;
  QAction *m_actThemeDark = nullptr;
  QAction *m_actLangSystem = nullptr;
  QAction *m_actLangRu = nullptr;
  QAction *m_actLangEn = nullptr;
  QAction *m_actClearLog = nullptr;
  QAction *m_actFullLog = nullptr;
  QAction *m_actBadBlocks = nullptr;
  QAction *m_actInternal = nullptr;
  QLabel *m_bootCaption = nullptr;
  QLabel *m_statusCaption = nullptr;
};

} // namespace lufsus