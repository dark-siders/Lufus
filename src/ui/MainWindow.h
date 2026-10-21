//--- Главное окно: компоновка повторяет Rufus (устройство, образ, опции, статус) ---
#pragma once

#include "core/DeviceEnumerator.h"
#include "core/DeviceInfo.h"
#include "core/IsoImage.h"
#include "core/Job.h"
#include "core/Persistence.h"
#include "core/Progress.h"
#include "core/RootAuthority.h"
#include "core/TranslationManager.h"
#include "core/Types.h"
#include "core/UpdateChecker.h"
#include "core/windows/UnattendOptions.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QSettings>

class QLabel;
class QCheckBox;
class QComboBox;
class QFrame;
class QPushButton;
class QMenu;

namespace lufus {

class DeviceSelector;
class ImageOptionsPanel;
class LogDock;
class PersistencePanel;
class ProgressPanel;
class QNetworkHttpClient;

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
  void onDownloadImage();
  void showChecksums();
  void onBootModeChanged();
  void onOptionsChanged();
  void onStartClicked();
  void onWriteProgress(const Progress &progress);
  void onWriteLog(const QString &message);
  void onWriteFinished(const QString &error, const IsoWriter::Result &result, quint64 bytesWritten);
  void showAbout();
  void showFullLog();
  /// Экспорт журнала в файл прямо из главного окна (без открытия диалога)
  void saveLog();
  void showBadBlocks(const lufus::DeviceInfo &device);
  void onThemeChanged(Theme theme);
  void onLanguageChanged(TranslationManager::Language language);
  /// Ручная проверка обновлений (кнопка у «Настройки»)
  void checkForUpdates();
  /// Результат проверки: строка в журнале + одноразовый баннер, если есть новее
  void onUpdateChecked(const lufus::UpdateInfo &info);
  void onUpdateCheckFailed(const QString &error);
  /// Показывает/скрывает баннер новой версии
  void showUpdateBanner(const lufus::UpdateInfo &info);

private:
  void buildUi();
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
  void updatePersistenceSupport(const IsoImageInfo &isoInfo = IsoImageInfo());
  /// Предел размера persistence по свободному месту на выбранном носителе
  void updatePersistenceLimits();
  void cancelWrite();
  /// Закрытие окна: во время записи спрашиваем подтверждение и ждём корректной
  /// отмены воркера (размонтирование, сброс буферов) вместо мгновенного SIGKILL
  void closeEvent(QCloseEvent *event) override;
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
  PersistenceKind m_persistenceKind = PersistenceKind::None;

  DeviceSelector *m_deviceSelector = nullptr;
  QComboBox *m_bootCombo = nullptr;
  QPushButton *m_settingsButton = nullptr;
  QPushButton *m_selectButton = nullptr;
  QPushButton *m_downloadButton = nullptr;
  QPushButton *m_checksumButton = nullptr;
  QLabel *m_imageSizeLabel = nullptr;
  ImageOptionsPanel *m_options = nullptr;
  PersistencePanel *m_persistence = nullptr;
  /// Строка безопасного стирания (режим Erase): случайные данные вместо нулей
  QWidget *m_eraseRow = nullptr;
  QCheckBox *m_eraseRandom = nullptr;
  /// Строка форматирования (ISO/Non bootable): полное форматирование
  QWidget *m_formatRow = nullptr;
  QCheckBox *m_fullFormat = nullptr;
  ProgressPanel *m_progress = nullptr;
  LogDock *m_logDock = nullptr;
  QLabel *m_modeLabel = nullptr;
  QLabel *m_driveSizeLabel = nullptr;
  QPushButton *m_startButton = nullptr;
  QPushButton *m_aboutButton = nullptr;

  QFutureWatcher<DeviceEnumerator::Result> *m_deviceWatcher = nullptr;
  RootAuthority *m_rootAuthority = nullptr;
  TranslationManager *m_translationManager = nullptr;
  bool m_writing = false;

  /// Проверка обновлений: кнопка у «Настройки», HTTP-клиент и состояние баннера
  QNetworkHttpClient *m_httpClient = nullptr;
  UpdateChecker *m_updateChecker = nullptr;
  QPushButton *m_checkUpdatesButton = nullptr;
  QFrame *m_updateBanner = nullptr;
  QLabel *m_updateBannerText = nullptr;
  QPushButton *m_updateBannerOpen = nullptr;
  QPushButton *m_updateBannerClose = nullptr;
  UpdateInfo m_updateInfo;
  bool m_updateCheckOnStartup = true;
  bool m_updateBannerShown = false;

  QSettings m_settings;
  Theme m_currentTheme = Theme::System;

  /// Опции Windows-модификаций для следующего диалога. Пароль живёт только
  /// в памяти: в настройки он не пишется.
  UnattendOptions m_windowsOptions;

  QMenu *m_themeMenu = nullptr;
  QMenu *m_languageMenu = nullptr;
  /// Кнопки в меню, чтобы обновлять подписи при смене языка
  QAction *m_actThemeSystem = nullptr;
  QAction *m_actThemeLight = nullptr;
  QAction *m_actThemeDark = nullptr;
  QAction *m_actLangSystem = nullptr;
  QAction *m_actLangRu = nullptr;
  QAction *m_actLangEn = nullptr;
  QAction *m_actSaveLog = nullptr;
  QAction *m_actClearLog = nullptr;
  QAction *m_actFullLog = nullptr;
  QAction *m_actCheckUpdatesOnStartup = nullptr;
  QLabel *m_bootCaption = nullptr;
  QLabel *m_statusCaption = nullptr;
};

} // namespace lufus