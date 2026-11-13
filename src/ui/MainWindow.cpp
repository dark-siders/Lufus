#include "ui/MainWindow.h"

#include "core/DeviceEnumerator.h"
#include "core/IsoImage.h"
#include "core/IsoLayout.h"
#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/Persistence.h"
#include "core/RootAuthority.h"
#include "core/download/QNetworkHttpClient.h"
#include "core/windows/WindowsApplier.h"
#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WindowsToGoWriter.h"
#include "lufus/LufusVersion.h"
#include "ui/AboutDialog.h"
#include "ui/BlockCheckDialog.h"
#include "ui/ChecksumDialog.h"
#include "ui/DeviceSelector.h"
#include "ui/DownloadDialog.h"
#include "ui/ImageOptionsPanel.h"
#include "ui/LogDialog.h"
#include "ui/LogDock.h"
#include "ui/PersistencePanel.h"
#include "ui/ProgressPanel.h"
#include "ui/WindowsOptionsPanel.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QSettings>

namespace lufus {

namespace {

enum class BootMode {
  Iso,
  DdRaw,
  Format,
  Erase,
  WindowsToGo
};

} // namespace

MainWindow::MainWindow(bool demoDevices, QWidget *parent, bool includeInternal)
    : QMainWindow(parent)
    , m_demoDevices(demoDevices)
    , m_includeInternal(includeInternal)
    , m_rootAuthority(nullptr)
    , m_translationManager(nullptr)
    , m_writing(false)
{
  setWindowTitle(QStringLiteral("%1 %2")
                     .arg(QLatin1String(LUFUS_DISPLAY_NAME), QLatin1String(LUFUS_VERSION_STRING)));
  buildUi();

  //--- Опции Windows-модификаций читаем до диалога: сам панель их не хранит ---
  m_windowsOptions = UnattendOptions::loadSettings();

  m_translationManager = new TranslationManager(this);
  connect(m_translationManager, &TranslationManager::languageChanged, this, &MainWindow::onLanguageChanged);

  //--- Проверка обновлений: HTTP-клиент и проверяльщик релизов altlinux.space.
  //     Проверка необязательна и никогда не мешает работе (см. loadSettings) ---
  m_httpClient = new QNetworkHttpClient(this);
  m_updateChecker = new UpdateChecker(m_httpClient, this);
  connect(m_updateChecker, &UpdateChecker::finished, this, &MainWindow::onUpdateChecked);
  connect(m_updateChecker, &UpdateChecker::failed, this, &MainWindow::onUpdateCheckFailed);

  m_rootAuthority = new RootAuthority(this);
  connect(m_rootAuthority, &RootAuthority::progress, this, &MainWindow::onWriteProgress);
  connect(m_rootAuthority, &RootAuthority::logMessage, this, &MainWindow::onWriteLog);
  connect(m_rootAuthority, &RootAuthority::finished, this, &MainWindow::onWriteFinished);

  m_deviceWatcher = new QFutureWatcher<DeviceEnumerator::Result>(this);
  connect(m_deviceWatcher, &QFutureWatcherBase::finished, this, [this]() {
    const DeviceEnumerator::Result result = m_deviceWatcher->result();
    if (!result.error.isEmpty()) {
      log(LogLevel::Warning, result.error);
    }
    m_deviceSelector->setDevices(result.devices);
    log(LogLevel::Info, tr("Devices found: %1").arg(result.devices.size()));
    m_progress->setIdle(tr("Done"));
  });

  log(LogLevel::Info, tr("Starting %1 %2")
                          .arg(QLatin1String(LUFUS_DISPLAY_NAME),
                               QLatin1String(LUFUS_VERSION_STRING)));
  if (m_demoDevices) {
    log(LogLevel::Warning, tr("Demo mode: the device list is a demonstration set (--demo-devices)"));
  }

  loadSettings();
  refreshDevices();

  //--- Проверка обновлений при запуске: фоном, чтобы старт окна не ждал сеть.
  //     Отключается чекбоксом в меню «Настройки» ---
  if (m_updateCheckOnStartup) {
    QTimer::singleShot(0, this, &MainWindow::checkForUpdates);
  }
}

MainWindow::~MainWindow()
{
  saveSettings();
  if (m_deviceWatcher) {
    m_deviceWatcher->waitForFinished();
  }
}

void MainWindow::buildUi()
{
  auto *central = new QWidget(this);
  central->setObjectName(QStringLiteral("centralWidget"));

  //--- Строка выбора устройства ---
  m_deviceSelector = new DeviceSelector(central);
  connect(m_deviceSelector, &DeviceSelector::refreshRequested, this, &MainWindow::refreshDevices);
  connect(m_deviceSelector, &DeviceSelector::selectionChanged, this, &MainWindow::onDeviceSelected);
  connect(m_deviceSelector, &DeviceSelector::badBlocksRequested, this, &MainWindow::showBadBlocks);
  connect(m_deviceSelector, &DeviceSelector::includeInternalToggled, this, [this](bool checked) {
    m_includeInternal = checked;
    refreshDevices();
  });

  //--- Строка выбора образа ---
  m_bootCaption = new QLabel(tr("Boot selection:"), central);
  m_bootCombo = new QComboBox(central);
  m_bootCombo->setObjectName(QStringLiteral("bootCombo"));
  m_bootCombo->addItem(tr("ISO Image file"), int(BootMode::Iso));
  m_bootCombo->addItem(tr("Raw disk image (DD)"), int(BootMode::DdRaw));
  m_bootCombo->addItem(tr("Non bootable"), int(BootMode::Format));
  m_bootCombo->addItem(tr("Secure erase"), int(BootMode::Erase));
  m_bootCombo->addItem(tr("Windows To Go"), int(BootMode::WindowsToGo));
  m_bootCombo->setToolTip(tr("ISO: the image is extracted and the device gets a partition table and a filesystem. DD: the image is copied byte for byte. Non bootable: the device is only partitioned and formatted. Secure erase: the whole device is overwritten with zeros or random data. Windows To Go: a portable Windows installation is applied to an NTFS partition."));

  //--- Кнопка «Настройки»: тема, язык и журнал (в нижней строке окна) ---
  m_settingsButton = new QPushButton(tr("Settings"), central);
  m_settingsButton->setObjectName(QStringLiteral("settingsButton"));
  m_settingsButton->setIcon(QIcon(QStringLiteral(":/icons/gear.svg")));
  m_settingsButton->setMinimumSize(120, 40);
  m_settingsButton->setToolTip(tr("Theme, language and log settings"));

  auto *settingsMenu = new QMenu(m_settingsButton);

  // Тема оформления
  auto *themeMenu = settingsMenu->addMenu(tr("Theme"));
  m_themeMenu = themeMenu;
  //--- Имя объекта нужно, чтобы находить меню при восстановлении настроек:
  //    искать по тексту нельзя, он переводится ---
  themeMenu->setObjectName(QStringLiteral("themeMenu"));
  auto *themeGroup = new QActionGroup(themeMenu);
  themeGroup->setExclusive(true);

  auto *actSystem = themeMenu->addAction(tr("System"));
  m_actThemeSystem = actSystem;
  actSystem->setCheckable(true);
  actSystem->setData(int(Theme::System));
  themeGroup->addAction(actSystem);

  auto *actLight = themeMenu->addAction(tr("Light"));
  m_actThemeLight = actLight;
  actLight->setCheckable(true);
  actLight->setData(int(Theme::Light));
  themeGroup->addAction(actLight);

  auto *actDark = themeMenu->addAction(tr("Dark"));
  m_actThemeDark = actDark;
  actDark->setCheckable(true);
  actDark->setData(int(Theme::Dark));
  themeGroup->addAction(actDark);

  connect(themeGroup, &QActionGroup::triggered, this, [this](QAction *act) {
    onThemeChanged(Theme(act->data().toInt()));
  });

  // Язык интерфейса
  auto *langMenu = settingsMenu->addMenu(tr("Language"));
  m_languageMenu = langMenu;
  langMenu->setObjectName(QStringLiteral("languageMenu"));
  auto *langGroup = new QActionGroup(langMenu);
  langGroup->setExclusive(true);

  auto *actSysLang = langMenu->addAction(tr("System language"));
  m_actLangSystem = actSysLang;
  actSysLang->setCheckable(true);
  actSysLang->setData(int(TranslationManager::Language::System));
  langGroup->addAction(actSysLang);

  auto *actRu = langMenu->addAction(QStringLiteral("Русский"));
  m_actLangRu = actRu;
  actRu->setCheckable(true);
  actRu->setData(int(TranslationManager::Language::Russian));
  langGroup->addAction(actRu);

  auto *actEn = langMenu->addAction(tr("English"));
  m_actLangEn = actEn;
  actEn->setCheckable(true);
  actEn->setData(int(TranslationManager::Language::English));
  langGroup->addAction(actEn);

  connect(langGroup, &QActionGroup::triggered, this, [this](QAction *act) {
    onLanguageChanged(TranslationManager::Language(act->data().toInt()));
  });

  settingsMenu->addSeparator();
  m_actSaveLog = settingsMenu->addAction(tr("Save log..."), this, &MainWindow::saveLog);
  m_actClearLog = settingsMenu->addAction(tr("Clear log"), this, [this]() { m_logDock->clear(); });
  m_actFullLog = settingsMenu->addAction(tr("Show full log..."), this, &MainWindow::showFullLog);

  settingsMenu->addSeparator();
  m_actCheckUpdatesOnStartup = settingsMenu->addAction(tr("Check for updates on startup"));
  m_actCheckUpdatesOnStartup->setCheckable(true);
  m_actCheckUpdatesOnStartup->setChecked(m_updateCheckOnStartup);
  connect(m_actCheckUpdatesOnStartup, &QAction::toggled, this, [this](bool checked) {
    m_updateCheckOnStartup = checked;
    saveSettings();
  });

  m_settingsButton->setMenu(settingsMenu);

  m_selectButton = new QPushButton(tr("SELECT"), central);
  m_selectButton->setObjectName(QStringLiteral("selectButton"));
  m_selectButton->setMinimumWidth(110);

  //--- Кнопка загрузки образа (аналог Rufus Download): активна в ISO-режиме ---
  m_downloadButton = new QPushButton(tr("Download"), central);
  m_downloadButton->setObjectName(QStringLiteral("downloadButton"));
  m_downloadButton->setIcon(QIcon(QStringLiteral(":/icons/download.svg")));
  m_downloadButton->setToolTip(tr("Download a Windows or UEFI Shell image"));

  //--- Контрольные суммы выбранного образа (аналог кнопки CHECK у Rufus) ---
  m_checksumButton = new QPushButton(tr("Checksum"), central);
  m_checksumButton->setObjectName(QStringLiteral("checksumButton"));
  m_checksumButton->setIcon(QIcon(QStringLiteral(":/icons/checksum.svg")));
  m_checksumButton->setToolTip(tr("Show MD5, SHA-1 and SHA-256 checksums of the image"));
  m_checksumButton->setEnabled(false);

  m_imageSizeLabel = new QLabel(central);
  m_imageSizeLabel->setObjectName(QStringLiteral("imageSizeLabel"));
  m_imageSizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_imageSizeLabel->setMinimumWidth(72);

  auto *bootRow = new QHBoxLayout;
  bootRow->setContentsMargins(0, 0, 0, 0);
  bootRow->setSpacing(4);
  bootRow->addWidget(m_bootCaption);
  bootRow->addWidget(m_bootCombo, 1);
  bootRow->addWidget(m_downloadButton);
  bootRow->addWidget(m_selectButton);
  bootRow->addWidget(m_checksumButton);
  bootRow->addWidget(m_imageSizeLabel);

  //--- Панель образа ---
  auto *imageFrame = new QFrame(central);
  imageFrame->setObjectName(QStringLiteral("imageFrame"));
  imageFrame->setFrameShape(QFrame::StyledPanel);

  m_options = new ImageOptionsPanel(imageFrame);

  m_persistence = new PersistencePanel(imageFrame);

  //--- Строка безопасного стирания: видна только в режиме Erase ---
  m_eraseRow = new QWidget(imageFrame);
  auto *eraseLayout = new QHBoxLayout(m_eraseRow);
  eraseLayout->setContentsMargins(0, 0, 0, 0);
  m_eraseRandom = new QCheckBox(tr("Random data instead of zeros"), m_eraseRow);
  m_eraseRandom->setToolTip(
      tr("Overwrite with random data from the system entropy source instead of zeros"));
  eraseLayout->addWidget(m_eraseRandom);
  eraseLayout->addStretch(1);
  m_eraseRow->setVisible(false);

  //--- Строка форматирования: полное форматирование видно в ISO/Non bootable ---
  m_formatRow = new QWidget(imageFrame);
  auto *formatLayout = new QHBoxLayout(m_formatRow);
  formatLayout->setContentsMargins(0, 0, 0, 0);
  m_fullFormat = new QCheckBox(tr("Full format (wipe the partition with zeros)"), m_formatRow);
  m_fullFormat->setToolTip(
      tr("Overwrite the partition with zeros before creating the filesystem. "
         "Slower, but the previous data cannot be recovered"));
  formatLayout->addWidget(m_fullFormat);
  formatLayout->addStretch(1);
  m_formatRow->setVisible(false);

  m_statusCaption = new QLabel(tr("Status:"), imageFrame);
  m_progress = new ProgressPanel(imageFrame);

  auto *frameLayout = new QVBoxLayout(imageFrame);
  frameLayout->setContentsMargins(12, 10, 12, 10);
  frameLayout->setSpacing(6);
  frameLayout->addLayout(bootRow);
  frameLayout->addSpacing(4);
  frameLayout->addWidget(m_options);
  frameLayout->addWidget(m_eraseRow);
  frameLayout->addWidget(m_formatRow);
  frameLayout->addWidget(m_persistence);
  frameLayout->addSpacing(6);
  frameLayout->addWidget(m_statusCaption);
  frameLayout->addWidget(m_progress);

  //--- Нижняя строка: журнал, размер носителя, кнопки ---
  m_logDock = new LogDock(central);
  m_modeLabel = new QLabel(central);
  m_modeLabel->setObjectName(QStringLiteral("modeLabel"));

  m_driveSizeLabel = new QLabel(central);
  m_driveSizeLabel->setObjectName(QStringLiteral("driveSizeLabel"));
  m_driveSizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_driveSizeLabel->setMinimumWidth(80);

  m_startButton = new QPushButton(tr("READY"), central);
  m_startButton->setObjectName(QStringLiteral("startButton"));
  m_startButton->setMinimumSize(140, 40);
  m_startButton->setEnabled(false);
  m_startButton->setToolTip(tr("Write the image to the device"));

  m_aboutButton = new QPushButton(tr("About"), central);
  m_aboutButton->setObjectName(QStringLiteral("aboutButton"));
  m_aboutButton->setMinimumSize(90, 40);

  //--- Кнопка ручной проверки обновлений (рядом с «Настройки») ---
  m_checkUpdatesButton = new QPushButton(tr("Updates"), central);
  m_checkUpdatesButton->setObjectName(QStringLiteral("checkUpdatesButton"));
  m_checkUpdatesButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
  m_checkUpdatesButton->setMinimumSize(110, 40);
  m_checkUpdatesButton->setToolTip(tr("Check whether a newer Lufus version is available"));

  //--- Одноразовый баннер «доступна новая версия»: полоса над нижней строкой.
  //     Скрыт, пока проверка не нашла более свежую версию ---
  m_updateBanner = new QFrame(central);
  m_updateBanner->setObjectName(QStringLiteral("updateBanner"));
  m_updateBanner->setFrameShape(QFrame::StyledPanel);
  auto *bannerLayout = new QHBoxLayout(m_updateBanner);
  bannerLayout->setContentsMargins(8, 4, 8, 4);
  m_updateBannerText = new QLabel(m_updateBanner);
  m_updateBannerText->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_updateBannerOpen = new QPushButton(tr("Open release"), m_updateBanner);
  m_updateBannerClose = new QPushButton(tr("Dismiss"), m_updateBanner);
  bannerLayout->addWidget(m_updateBannerText, 1);
  bannerLayout->addWidget(m_updateBannerOpen);
  bannerLayout->addWidget(m_updateBannerClose);
  m_updateBanner->setVisible(false);

  auto *bottomRow = new QHBoxLayout;
  bottomRow->setContentsMargins(0, 0, 0, 0);
  bottomRow->setSpacing(6);
  bottomRow->addWidget(m_logDock->toggleButton());
  bottomRow->addWidget(m_modeLabel);
  bottomRow->addStretch(1);
  bottomRow->addWidget(m_driveSizeLabel);
  bottomRow->addWidget(m_startButton);
  bottomRow->addWidget(m_checkUpdatesButton);
  bottomRow->addWidget(m_settingsButton);
  bottomRow->addWidget(m_aboutButton);

  auto *rootLayout = new QVBoxLayout(central);
  rootLayout->setContentsMargins(8, 8, 8, 8);
  rootLayout->setSpacing(6);
  rootLayout->addWidget(m_deviceSelector);
  rootLayout->addWidget(imageFrame, 1);
  rootLayout->addWidget(m_updateBanner);
  rootLayout->addLayout(bottomRow);
  rootLayout->addWidget(m_logDock);

  setCentralWidget(central);

  auto *status = new QLabel(this);
  status->setObjectName(QStringLiteral("infoBar"));
  statusBar()->addPermanentWidget(status);

  connect(m_selectButton, &QPushButton::clicked, this, &MainWindow::onSelectImage);
  connect(m_downloadButton, &QPushButton::clicked, this, &MainWindow::onDownloadImage);
  connect(m_checksumButton, &QPushButton::clicked, this, &MainWindow::showChecksums);
  connect(m_bootCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onBootModeChanged);
  connect(m_options, &ImageOptionsPanel::optionsChanged, this, &MainWindow::onOptionsChanged);
  connect(m_persistence, &PersistencePanel::optionsChanged, this, &MainWindow::onOptionsChanged);
  connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  connect(m_aboutButton, &QPushButton::clicked, this, &MainWindow::showAbout);
  connect(m_checkUpdatesButton, &QPushButton::clicked, this, &MainWindow::checkForUpdates);
  connect(m_updateBannerClose, &QPushButton::clicked, this, [this]() {
    m_updateBanner->setVisible(false);
  });
  connect(m_updateBannerOpen, &QPushButton::clicked, this, [this]() {
    if (m_updateInfo.releaseUrl.isValid()) {
      QDesktopServices::openUrl(m_updateInfo.releaseUrl);
    }
  });

  m_modeLabel->setText(writeModeName(currentMode()));
  updateDriveSizeLabel();
  applyStartButtonState();

  resize(880, 620);
  setMinimumSize(720, 480);
}

void MainWindow::refreshDevices()
{
  DeviceEnumerator::Options options;
  options.demo = m_demoDevices;
  options.includeInternal = m_includeInternal;
  log(LogLevel::Info, tr("Looking for devices..."));
  m_deviceWatcher->setFuture(DeviceEnumerator::enumerateAsync(options));
}

void MainWindow::onDeviceSelected(bool valid)
{
  updateDriveSizeLabel();
  updatePersistenceLimits();
  applyStartButtonState();

  if (!valid) {
    return;
  }

  const DeviceInfo device = m_deviceSelector->selectedDevice();
  log(LogLevel::Info, tr("Selected device %1 - %2").arg(device.path, device.detailText()));

  //--- Причину, по которой запись запрещена или потребует подтверждения, показываем сразу ---
  const DeviceAssessment assessment = m_deviceSelector->selectedAssessment();
  if (assessment.isForbidden()) {
    log(LogLevel::Error, tr("Write forbidden: %1").arg(assessment.reason));
  } else if (assessment.requiresConfirmation()) {
    log(LogLevel::Warning, tr("Confirmation will be required: %1").arg(assessment.reason));
  }
}

void MainWindow::onSelectImage()
{
  const QString initial =
      QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  const QString fileName = QFileDialog::getOpenFileName(
      this, tr("Select image"), initial,
      tr("Disk images (*.iso *.img *.dd *.raw *.ima *.vhd *.vmdk);;All files (*)"));
  if (fileName.isEmpty()) {
    return;
  }

  applySelectedImage(fileName, /*logIt=*/true);
}

void MainWindow::onDownloadImage()
{
  DownloadDialog dialog(this);
  if (dialog.exec() == QDialog::Accepted && !dialog.downloadedPath().isEmpty()) {
    log(LogLevel::Info, tr("Downloaded image: %1").arg(dialog.downloadedPath()));
    applySelectedImage(dialog.downloadedPath(), /*logIt=*/true);
  }
}

void MainWindow::showChecksums()
{
  if (m_imagePath.isEmpty()) {
    return;
  }
  ChecksumDialog dialog(m_imagePath, this);
  dialog.exec();
}

//--- Обновляет подписи, параметры и доступность кнопки START под выбранный образ.
//--- Используется и при ручном выборе, и при восстановлении из настроек. ---
void MainWindow::applySelectedImage(const QString &fileName, bool logIt)
{
  const QFileInfo info(fileName);
  m_imagePath = info.absoluteFilePath();
  m_imageSize = static_cast<quint64>(info.size());

  m_options->setVolumeLabel(info.completeBaseName());
  m_imageSizeLabel->setText(formatSize(m_imageSize));
  if (m_checksumButton) {
    m_checksumButton->setEnabled(currentMode() != WriteMode::Format
                                 && currentMode() != WriteMode::Erase);
  }

  if (logIt) {
    log(LogLevel::Info, tr("Selected image: %1 (%2)").arg(info.fileName(), formatSize(m_imageSize)));
    log(LogLevel::Info, tr("Mode: %1").arg(writeModeName(currentMode())));
  }

  //--- Инспектируем образ для предупреждений (squashfs > 4 ГБ и т.д.) ---
  QApplication::setOverrideCursor(Qt::WaitCursor);
  QString inspectError;
  const IsoImageInfo isoInfo = IsoImage::inspect(m_imagePath, &inspectError);
  QApplication::restoreOverrideCursor();

  if (!inspectError.isEmpty()) {
    log(LogLevel::Warning, tr("Could not inspect image: %1").arg(inspectError));
  } else {
    m_options->setIsoInfo(isoInfo);
  }

  m_options->setActive(true);
  updatePersistenceSupport(isoInfo);
  m_progress->setIdle(tr("Done"));
  reportCompatibility();
  applyStartButtonState();

  //--- Windows To Go: список редакций зависит от образа, читаем его заново ---
  if (currentMode() == WriteMode::WindowsToGo) {
    m_options->scanWindowsEditions(m_imagePath);
  } else {
    m_options->cancelWindowsEditionScan();
  }

  //--- В BIOS режиме с squashfs > 4 ГБ: показываем диалог с предложением DD ---
  if (isoInfo.hasLargeSquashfs && currentMode() == WriteMode::Iso
      && m_options->target() == TargetSystem::Bios) {
    QMessageBox::StandardButton btn = QMessageBox::question(
        this, tr("Large squashfs detected"),
        tr("This image contains a squashfs file larger than 4 GB (%1). "
           "FAT32 cannot store files > 4 GB, so ISO mode in BIOS will fail.\n\n"
           "Switch to DD mode instead?")
           .arg(formatSize(isoInfo.maxFileSize)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (btn == QMessageBox::Yes) {
      m_bootCombo->setCurrentIndex(
          m_bootCombo->findData(int(WriteMode::DdRaw)));
      onBootModeChanged();
    }
  }
}

void MainWindow::onBootModeChanged()
{
  const WriteMode mode = currentMode();
  const bool ddMode = mode == WriteMode::DdRaw;
  const bool formatMode = mode == WriteMode::Format;
  const bool eraseMode = mode == WriteMode::Erase;
  const bool wtgMode = mode == WriteMode::WindowsToGo;
  m_options->setDdMode(ddMode);
  m_options->setFormatMode(formatMode);
  m_options->setWtgMode(wtgMode);
  //--- autorun.inf дописывается только в ISO/Non bootable (в DD — байты образа) ---
  m_options->setExtendedLabelAvailable(mode == WriteMode::Iso || mode == WriteMode::Format);
  //--- В режиме формата образа нет, но разметка/ФС/метка всё равно нужны;
  //    в стирании настроек записи нет вовсе — панели прячем ---
  m_options->setActive(!eraseMode && (formatMode || !m_imagePath.isEmpty()));
  m_options->setVisible(!eraseMode);
  m_persistence->setVisible(!eraseMode);
  m_eraseRow->setVisible(eraseMode);
  //--- Полное форматирование есть только там, где есть раздел: ISO и Non bootable ---
  m_formatRow->setVisible(mode == WriteMode::Iso || mode == WriteMode::Format);
  //--- Подпись под устройством: в формате образа нет, в стирании нет ничего ---
  if (eraseMode) {
    m_imageSizeLabel->setText(tr("Whole device"));
  } else if (formatMode) {
    m_imageSizeLabel->setText(tr("Format only"));
  } else if (!m_imagePath.isEmpty()) {
    m_imageSizeLabel->setText(formatSize(m_imageSize));
  } else {
    m_imageSizeLabel->clear();
  }
  //--- Загрузка образов доступна только в ISO-режиме (как в Rufus) ---
  if (m_downloadButton) {
    m_downloadButton->setEnabled(mode == WriteMode::Iso);
  }
  //--- В формате и стирании образ не выбирается: кнопка SELECT не нужна ---
  if (m_selectButton) {
    m_selectButton->setEnabled(!formatMode && !eraseMode);
  }
  //--- Контрольные суммы считаются только для выбранного образа ---
  if (m_checksumButton) {
    m_checksumButton->setEnabled(!formatMode && !eraseMode && !m_imagePath.isEmpty());
  }
  updatePersistenceSupport();
  m_modeLabel->setText(writeModeName(mode));

  //--- Windows To Go: список редакций читается фоном из выбранного образа;
  //    при уходе из режима сканирование отменяется, чтобы не тратить диск ---
  if (wtgMode) {
    if (!m_imagePath.isEmpty()) {
      m_options->scanWindowsEditions(m_imagePath);
    }
  } else {
    m_options->cancelWindowsEditionScan();
  }

  if (ddMode) {
    log(LogLevel::Info, tr("DD mode: the image will be copied to the device unchanged; "
                           "partition and filesystem settings are not applied"));
  } else if (formatMode) {
    log(LogLevel::Info, tr("Non bootable mode: the device will get a %1 partition table "
                           "and a %2 filesystem")
                           .arg(partitionSchemeName(m_options->scheme()),
                                fileSystemName(m_options->fileSystem())));
  } else if (eraseMode) {
    log(LogLevel::Warning,
        tr("Secure erase mode: the whole device will be overwritten with %1; "
           "the data on it cannot be recovered")
            .arg(m_eraseRandom->isChecked() ? tr("random data") : tr("zeros")));
  } else if (wtgMode) {
    log(LogLevel::Info, tr("Windows To Go mode: an EFI system partition and an NTFS partition "
                           "will be created; the whole device will be erased"));
  } else {
    log(LogLevel::Info, tr("ISO mode: the device will get a %1 partition table, a %2 filesystem "
                           "and the image contents")
                           .arg(partitionSchemeName(m_options->scheme()),
                                fileSystemName(m_options->fileSystem())));
  }

  applyStartButtonState();
  reportCompatibility();
}

void MainWindow::updatePersistenceSupport(const IsoImageInfo &isoInfo)
{
  if (m_imagePath.isEmpty() || currentMode() != WriteMode::Iso) {
    const WriteMode mode = currentMode();
    m_persistenceKind = PersistenceKind::None;
    m_persistence->setActive(false);
    m_persistence->setSupport(
        false,
        mode == WriteMode::Format
            ? tr("Persistence is not available in non-bootable mode")
            : (mode == WriteMode::DdRaw
                   ? tr("Persistence is not available in DD mode")
                   : (mode == WriteMode::Erase
                          ? tr("Persistence is not available in erase mode")
                          : (mode == WriteMode::WindowsToGo
                                 ? tr("Persistence is not available in Windows To Go mode")
                                 : tr("Select a bootable image to enable persistence")))));
    return;
  }

  //--- Используем уже полученную информацию из isoInfo ---
  LiveImageInfo live;
  live.isLive = isoInfo.isLive;
  live.distroId = isoInfo.distroId;
  live.bootloader = isoInfo.bootloader;

  m_persistence->setActive(true);
  const PersistenceKind kind = live.isLive ? Persistence::kindFor(live.distroId)
                                           : PersistenceKind::None;
  m_persistenceKind = kind;
  if (kind != PersistenceKind::None) {
    m_persistence->setSupport(true, QString());
    updatePersistenceLimits();
  } else {
    m_persistence->setSupport(
        false, tr("Persistence is available only for Ubuntu, Linux Mint and Debian live images"));
  }
}

void MainWindow::updatePersistenceLimits()
{
  //--- Файл фиксированного размера: он должен поместиться рядом с образом.
  //    live-boot пишет ОТДЕЛЬНЫЙ ext4-раздел, поэтому предел FAT32 к нему не
  //    применяется (иначе необоснованные 4 ГиБ). ---
  const FileSystemKind persistenceFs = m_persistenceKind == PersistenceKind::LiveBoot
                                           ? FileSystemKind::Ext4
                                           : m_options->fileSystem();
  quint64 maxBytes = Persistence::maxBytes(persistenceFs);
  if (m_deviceSelector->hasSelection() && m_imageSize > 0) {
    const quint64 deviceBytes = m_deviceSelector->selectedDevice().size;
    const quint64 overhead = IsoLayoutPlanner::kEspBytes + 256ull * 1024ull * 1024ull;
    const quint64 used = m_imageSize + IsoLayoutPlanner::kAlignment + overhead;
    const quint64 free = deviceBytes > used ? deviceBytes - used : 0;
    maxBytes = qMin(maxBytes, free);
  }
  m_persistence->setMaxBytes(maxBytes);
}

void MainWindow::onOptionsChanged()
{
  const WriteMode mode = currentMode();
  if (mode == WriteMode::Format) {
    log(LogLevel::Info, tr("Settings: %1, %2, cluster %3 bytes, label \u00ab%4\u00bb")
                             .arg(partitionSchemeName(m_options->scheme()),
                                  fileSystemName(m_options->fileSystem()))
                             .arg(m_options->clusterSize())
                             .arg(m_options->volumeLabel()));
    m_imageSizeLabel->setText(tr("Format only"));
    applyStartButtonState();
    return;
  }
  if (m_imagePath.isEmpty()) {
    return;
  }
  if (mode == WriteMode::WindowsToGo) {
    applyStartButtonState();
    return;
  }
  if (mode == WriteMode::Iso) {
    log(LogLevel::Info, tr("Settings: %1, %2, %3, cluster %4 bytes, label \u00ab%5\u00bb")
                             .arg(partitionSchemeName(m_options->scheme()),
                                  m_options->target() == TargetSystem::Uefi
                                      ? tr("UEFI")
                                      : tr("BIOS (or UEFI)"),
                                  fileSystemName(m_options->fileSystem()))
                             .arg(m_options->clusterSize())
                             .arg(m_options->volumeLabel()));
  }
  updatePersistenceLimits();
  reportCompatibility();
}

bool MainWindow::prepareWindowsCustomization(WriteJob *job)
{
  if (job == nullptr || job->imagePath.isEmpty()) {
    return true;
  }

  //--- Windows To Go: образ не модифицируется (WIM применяется как есть), но
  //    перед записью спрашиваем опции первого запуска. По умолчанию обход
  //    создания учётной записи включён: без него Windows 10 на съёмном
  //    носителе падает с ошибкой OOBESETTINGS сразу после создания
  //    пользователя (в ISO-режиме то же делает autounattend.xml). ---
  if (job->mode == WriteMode::WindowsToGo) {
    UnattendOptions wtgOptions = m_windowsOptions;
    wtgOptions.bypassOnlineAccount = true;
    wtgOptions.bypassHardwareChecks = false;
    wtgOptions.applySkuSiPolicy = false;
    //--- Пароль не переносим из ISO-диалога: его вводят заново на каждую запись ---
    wtgOptions.localPassword.clear();

    WindowsOptionsPanel panel(wtgOptions, this, true);
    if (panel.exec() != QDialog::Accepted) {
      log(LogLevel::Info, tr("Windows To Go options cancelled"));
      return false;
    }

    job->unattendOptions = panel.options();
    //--- Имя пользователя запоминаем, но флаги ISO-режима не меняем: панель
    //    WTG показывает только учётную запись и телеметрию ---
    m_windowsOptions.localUsername = job->unattendOptions.localUsername;
    m_windowsOptions.saveSettings();

    if (job->unattendOptions.bypassOnlineAccount) {
      log(LogLevel::Info,
          tr("Windows To Go: the local account \u00ab%1\u00bb will be created at first start")
              .arg(job->unattendOptions.localUsername.trimmed()));
    } else {
      log(LogLevel::Info, tr("Windows To Go: OOBE account creation is not bypassed"));
    }
    return true;
  }

  //--- В режиме DD образ копируется побайтово: файлы в нём не разбираются,
  //    и модификации были бы молчаливым пустым делом. Rufus в DD-режиме
  //    такой диалог вообще не показывает. Проверка стоит ДО детекта образа:
  //    иначе каждый .img лишний раз сканируется как ISO, а в журнал попадает
  //    ложное предупреждение о том, что образ не разобрался. ---
  if (job->mode != WriteMode::Iso) {
    log(LogLevel::Info, tr("Windows options are not available in this mode: the image is not "
                           "modified"));
    return true;
  }

  //--- Определение образа читает заголовки ISO, а не содержимое файлов,
  //    но всё же делает работу с диском: показываем ожидание ---
  QApplication::setOverrideCursor(Qt::WaitCursor);
  QString error;
  const WindowsImageInfo info = WindowsImage::inspectIso(job->imagePath, &error);
  QApplication::restoreOverrideCursor();

  if (!info.valid) {
    log(LogLevel::Warning, tr("Could not inspect the image for Windows modifications: %1").arg(error));
    return true;
  }
  if (!info.isWindows) {
    return true;
  }

  log(LogLevel::Info, tr("Windows image detected: %1").arg(WindowsImage::describe(info)));

  //--- Разметка UEFI для Windows-носителя должна быть один том (а не ESP +
  //    контент-раздел): иначе Boot Manager не находит sources\boot.wim. Флаг
  //    ставится сразу после детекта — он влияет на разметку независимо от
  //    того, решает ли пользователь что-либо менять в образе. ---
  job->isWindows = true;

  //--- install.wim/esd больше 4 ГиБ в FAT32 не помещается: планировщик уйдёт на
  //    NTFS-контент + маленький FAT с загрузчиком UEFI:NTFS (в UEFI). ---
  job->windowsInstallExceeds4GiB = info.installImageExceeds4GiB;

  //--- Без wimlib-imagex и reged половина пунктов (обход TPM/Secure Boot/RAM)
  //    невыполнима. Молча пропускать их нельзя, поэтому пишем образ без
  //    модификаций и говорим об этом прямо. ---
  const QString missingTools = WindowsApplier::missingReason();
  if (!missingTools.isEmpty()) {
    QMessageBox::warning(this, tr("Windows options unavailable"),
                          tr("Windows modifications are disabled:\n%1\n\n"
                             "The image will be written without changes.").arg(missingTools));
    log(LogLevel::Warning, tr("Windows modifications disabled: %1").arg(missingTools));
    return true;
  }

  const quint64 deviceBytes = m_deviceSelector->hasSelection()
                                  ? m_deviceSelector->selectedDevice().size
                                  : 0;
  if (deviceBytes > 0 && !WindowsImage::fitsDevice(info, deviceBytes)) {
    const QMessageBox::StandardButton btn = QMessageBox::warning(
        this, tr("Device is too small"),
        tr("The contents of this image may not fit on the selected device "
           "(about %1 needed, %2 available).\n\nWindows Setup will not be able to install "
           "Windows. Continue anyway?").arg(formatSize(info.contentSize), formatSize(deviceBytes)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) {
      return false;
    }
  }

  WindowsOptionsPanel panel(m_windowsOptions, this);
  if (panel.exec() != QDialog::Accepted) {
    log(LogLevel::Info, tr("Windows customization cancelled"));
    return false;
  }

  m_windowsOptions = panel.options();
  m_windowsOptions.saveSettings();

  WindowsCustomizer::Input input;
  input.unattendOpts = m_windowsOptions;
  input.imageInfo = info;
  input.isoSize = static_cast<qint64>(job->imageSize);
  input.targetMediaSize = static_cast<qint64>(deviceBytes);

  QString planError;
  const TransformPlan plan = WindowsCustomizer::buildPlan(input, &planError);
  if (!planError.isEmpty()) {
    QMessageBox::critical(this, tr("Windows options"),
                          tr("Failed to prepare Windows modifications:\n%1").arg(planError));
    return false;
  }

  for (const QString &warning : plan.warnings) {
    log(LogLevel::Warning, warning);
  }

  job->transforms = plan.actions;
  job->transformReserveBytes = WindowsCustomizer::reserveBytesFor(plan.actions);

  if (job->transforms.isEmpty()) {
    return true;
  }

  log(LogLevel::Info, tr("Windows modifications: %1 action(s), about %2 reserved on the device")
                          .arg(job->transforms.size())
                          .arg(formatSize(job->transformReserveBytes)));
  return true;
}

void MainWindow::onStartClicked()
{
  if (m_writing) {
    return;
  }

  const WriteJob job = currentJob();
  //--- В формате и стирании образ не нужен: пустой imagePath — норма ---
  const bool needsImage = job.mode != WriteMode::Format && job.mode != WriteMode::Erase;
  if ((needsImage && job.imagePath.isEmpty()) || job.devicePath.isEmpty()) {
    log(LogLevel::Error, needsImage
                             ? tr("Job is incomplete: select an image and a device")
                             : tr("Job is incomplete: select a device"));
    return;
  }

  const DeviceAssessment assessment = m_deviceSelector->selectedAssessment();
  if (assessment.isForbidden()) {
    QMessageBox::critical(this, tr("Write forbidden"),
                          tr("Write to this device is forbidden:\n%1").arg(assessment.reason));
    return;
  }
  if (assessment.requiresConfirmation()) {
    const QMessageBox::StandardButton btn = QMessageBox::question(
        this, tr("Confirm write"),
        tr("Writing to this device requires confirmation:\n%1\n\nContinue?")
            .arg(assessment.reason),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) {
      return;
    }
  }

  //--- Стирание необратимо: отдельное подтверждение, даже если диск внешний ---
  if (job.mode == WriteMode::Erase) {
    const QMessageBox::StandardButton btn = QMessageBox::warning(
        this, tr("Secure erase"),
        tr("The whole device %1 will be overwritten with %2.\n"
           "All data on it will be destroyed permanently.\n\nContinue?")
            .arg(job.devicePath, m_eraseRandom->isChecked() ? tr("random data") : tr("zeros")),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) {
      return;
    }
  }

  //--- Windows To Go размечает диск заново: данные будут уничтожены ---
  if (job.mode == WriteMode::WindowsToGo) {
    const QMessageBox::StandardButton btn = QMessageBox::warning(
        this, tr("Windows To Go"),
        tr("The whole device %1 will be repartitioned and formatted, and a portable "
           "Windows installation will be applied to it.\n"
           "All data on it will be destroyed permanently.\n\nContinue?")
            .arg(job.devicePath),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) {
      return;
    }
  }

  //--- Диалог Windows-модификаций: без него образ пишется как есть ---
  WriteJob prepared = currentJob();
  if (!prepareWindowsCustomization(&prepared)) {
    return;
  }

  m_writing = true;
  m_startButton->setText(tr("CANCEL"));
  m_startButton->setEnabled(true);
  disconnect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  connect(m_startButton, &QPushButton::clicked, this, &MainWindow::cancelWrite);

  m_progress->applyProgress({WriteStage::Analysing, 0, 0, 0, tr("Starting write...")});
  if (prepared.mode == WriteMode::Format) {
    log(LogLevel::Info, tr("Starting formatting of %1").arg(prepared.devicePath));
  } else if (prepared.mode == WriteMode::Erase) {
    log(LogLevel::Warning, tr("Starting secure erase of %1 (%2)")
                               .arg(prepared.devicePath,
                                    prepared.eraseRandom ? tr("random data") : tr("zeros")));
  } else {
    log(LogLevel::Info, tr("Starting write: %1 → %2").arg(prepared.imagePath, prepared.devicePath));
  }

  m_rootAuthority->start(prepared);
}

void MainWindow::cancelWrite()
{
  if (!m_writing) {
    return;
  }
  m_rootAuthority->cancel();
  m_startButton->setText(tr("Cancelling..."));
  m_startButton->setEnabled(false);
  log(LogLevel::Warning, tr("Cancelling write..."));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
  if (!m_writing) {
    event->accept();
    return;
  }

  const QMessageBox::StandardButton btn = QMessageBox::question(
      this, tr("Write in progress"),
      tr("A write is in progress. Cancel it and exit?\n"
         "The device may be left in an unusable state."),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  if (btn != QMessageBox::Yes) {
    event->ignore();
    return;
  }

  cancelWrite();

  //--- Ждём, пока воркер корректно остановится (kill дочерних утилит,
  //    размонтирование, сброс буферов). Раньше деструктор сразу делал SIGKILL,
  //    и носитель оставался полуживым. По таймауту закрываемся всё равно. ---
  if (m_writing) {
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(m_rootAuthority, &RootAuthority::finished, &loop, &QEventLoop::quit);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(180000);
    loop.exec();
  }
  event->accept();
}

void MainWindow::onWriteProgress(const Progress &progress)
{
  m_progress->applyProgress(progress);
}

void MainWindow::onWriteLog(const QString &message)
{
  log(LogLevel::Info, message);
}

void MainWindow::onWriteFinished(const QString &error,
                                 const IsoWriter::Result &result,
                                 quint64 bytesWritten)
{
  m_writing = false;
  disconnect(m_startButton, &QPushButton::clicked, this, &MainWindow::cancelWrite);
  connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  m_startButton->setText(tr("READY"));
  applyStartButtonState();

  if (result.cancelled) {
    log(LogLevel::Warning, tr("Write cancelled"));
    m_progress->applyFinished(false, tr("Write cancelled"));
  } else if (!error.isEmpty()) {
    log(LogLevel::Error, tr("Write failed: %1").arg(error));
    m_progress->applyFinished(false, error);
  } else {
    log(LogLevel::Success, tr("Write completed successfully, written %1").arg(formatSize(bytesWritten)));
    m_progress->applyFinished(true, tr("Done"));
  }
}

void MainWindow::showAbout()
{
  AboutDialog dialog(this);
  dialog.exec();
}

void MainWindow::checkForUpdates()
{
  if (m_updateChecker == nullptr) {
    return;
  }
  m_checkUpdatesButton->setEnabled(false);
  log(LogLevel::Info, tr("Checking for updates..."));
  m_updateChecker->check();
}

void MainWindow::onUpdateChecked(const UpdateInfo &info)
{
  m_checkUpdatesButton->setEnabled(true);
  m_updateInfo = info;

  if (info.available) {
    log(LogLevel::Success,
        tr("A new Lufus version is available: %1 (you have %2). Download: %3")
            .arg(info.latestVersion, info.currentVersion, info.releaseUrl.toString()));
    if (!m_updateBannerShown) {
      showUpdateBanner(info);
    }
  } else {
    log(LogLevel::Info, tr("Lufus is up to date (%1)").arg(info.currentVersion));
  }
}

void MainWindow::onUpdateCheckFailed(const QString &error)
{
  m_checkUpdatesButton->setEnabled(true);
  //--- Проверка обновлений не критична: пишем предупреждение в журнал и молчим.
  //     Для сетевого сбоя — понятная формулировка вместо технического текста Qt ---
  log(LogLevel::Warning,
      tr("Could not check for updates: the network is unavailable (or the server is "
         "unreachable). Details: %1")
          .arg(error));
}

void MainWindow::showUpdateBanner(const UpdateInfo &info)
{
  m_updateBannerShown = true;
  m_updateBannerText->setText(
      tr("New version %1 is available (you have %2).").arg(info.latestVersion, info.currentVersion));
  m_updateBannerOpen->setVisible(info.releaseUrl.isValid());
  m_updateBanner->setVisible(true);
}

void MainWindow::showFullLog()
{
  LogDialog dialog(this);
  //--- Подписка до снапшота, чтобы окно получало строки, приходящие, пока
  //     оно открыто: раньше показывался устаревший текст до переоткрытия ---
  connect(m_logDock, &LogDock::lineAppended, &dialog, &LogDialog::appendLine);
  dialog.setText(m_logDock->plainText());
  dialog.exec();
}

void MainWindow::saveLog()
{
  //--- Тот же экспорт, что и в диалоге журнала, но без его открытия:
  //    имя файла предлагается с датой-временем, чтобы экспорты не затирались ---
  const QString suggested =
      QStringLiteral("lufus-log-%1.txt")
          .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  const QString fileName = QFileDialog::getSaveFileName(
      this, tr("Save log"), QDir::homePath() + QLatin1Char('/') + suggested,
      tr("Text files (*.txt);;All files (*)"));
  if (fileName.isEmpty()) {
    return;
  }
  QString error;
  if (!LogDialog::saveText(m_logDock->plainText(), fileName, &error)) {
    QMessageBox::warning(this, tr("Save failed"), error);
    return;
  }
  log(LogLevel::Info, tr("Log saved: %1").arg(fileName));
}

void MainWindow::showBadBlocks(const DeviceInfo &device)
{
  BlockCheckDialog dialog(this);
  dialog.setDevicePath(device.path);
  dialog.exec();
}

void MainWindow::applyStartButtonState()
{
  const WriteMode mode = currentMode();
  const bool formatMode = mode == WriteMode::Format;
  const bool eraseMode = mode == WriteMode::Erase;
  const bool wtgMode = mode == WriteMode::WindowsToGo;
  const bool deviceReady = m_deviceSelector->isSelectionWritable();
  //--- В формате и стирании образ не нужен: пишем только носитель.
  //    В Windows To Go нужен не только образ, но и выбранная редакция. ---
  bool imageReady = formatMode || eraseMode || !m_imagePath.isEmpty();
  bool sizeReady = true;
  if (wtgMode) {
    imageReady = !m_imagePath.isEmpty() && m_options->windowsEditionsReady();
    sizeReady = m_deviceSelector->hasSelection()
                && m_deviceSelector->selectedDevice().size >= WindowsToGoWriter::kMinDeviceBytes;
  }
  const bool ready = deviceReady && imageReady && sizeReady;
  m_startButton->setEnabled(ready);
  m_startButton->setText(tr("READY"));

  if (wtgMode) {
    if (!imageReady) {
      const QString status = m_options->windowsEditionsStatus();
      m_progress->setIdle(status.isEmpty()
                              ? tr("Select a Windows image and an edition")
                              : status);
    } else if (!sizeReady) {
      m_progress->setIdle(tr("Windows To Go requires a device of at least %1")
                              .arg(formatSize(WindowsToGoWriter::kMinDeviceBytes)));
    } else if (!deviceReady) {
      m_progress->setIdle(tr("Select a device"));
    } else {
      m_progress->setIdle(tr("Done"));
    }
    return;
  }

  if (deviceReady && imageReady) {
    m_progress->setIdle(tr("Done"));
  } else if (!imageReady) {
    m_progress->setIdle(tr("Select an image"));
  }
}

void MainWindow::updateDriveSizeLabel()
{
  if (!m_deviceSelector->hasSelection()) {
    m_driveSizeLabel->clear();
    return;
  }
  const DeviceInfo device = m_deviceSelector->selectedDevice();
  m_driveSizeLabel->setText(formatSize(device.size));
}

WriteMode MainWindow::currentMode() const
{
  switch (m_bootCombo->currentData().toInt()) {
  case int(BootMode::DdRaw):
    return WriteMode::DdRaw;
  case int(BootMode::Format):
    return WriteMode::Format;
  case int(BootMode::Erase):
    return WriteMode::Erase;
  case int(BootMode::WindowsToGo):
    return WriteMode::WindowsToGo;
  default:
    return WriteMode::Iso;
  }
}

void MainWindow::log(LogLevel level, const QString &message)
{
  m_logDock->append(level, message);
}

void MainWindow::reportCompatibility()
{
  if (m_imagePath.isEmpty() || currentMode() != WriteMode::Iso) {
    return;
  }
  const QString warning = m_options->compatibilityWarning();
  if (!warning.isEmpty()) {
    log(LogLevel::Warning, warning);
  }
}

WriteJob MainWindow::currentJob() const
{
  WriteJob job;
  job.mode = currentMode();
  job.imagePath = m_imagePath;
  job.imageSize = m_imageSize;
  job.scheme = m_options->scheme();
  job.target = m_options->target();
  job.fileSystem = m_options->fileSystem();
  job.clusterSize = m_options->clusterSize();
  job.volumeLabel = m_options->volumeLabel();
  job.extendedLabel = m_options->extendedLabel();
  //--- Стирание: вариант затирания (нули/random) забираем из строки Erase и
  //    только в этом режиме — иначе установленный чекбокс из строки Erase
  //    просачивался бы в ISO/Format и Job отвергал задание (проверяется в fromJson) ---
  job.eraseRandom = job.mode == WriteMode::Erase && m_eraseRandom->isChecked();
  //--- Полное форматирование — только для ISO/Non bootable (проверяется в Job::fromJson) ---
  job.fullFormat = m_fullFormat->isChecked()
                   && (job.mode == WriteMode::Iso || job.mode == WriteMode::Format);
  //--- В режиме формата образа нет: persistence и модификации неприменимы ---
  job.persistenceBytes = job.mode == WriteMode::Iso ? m_persistence->bytes() : 0;
  if (job.mode == WriteMode::WindowsToGo) {
    //--- Windows To Go всегда GPT + UEFI, ФС и метку выбирает писатель ---
    job.scheme = PartitionScheme::Gpt;
    job.target = TargetSystem::Uefi;
    job.fileSystem = FileSystemKind::Ntfs;
    job.clusterSize = 0;
    job.extendedLabel = false;
    job.fullFormat = false;
    job.persistenceBytes = 0;
    job.wimIndex = m_options->windowsEditionIndex();
    job.stagedWimPath = m_options->stagedWimPath();
  }
  if (m_deviceSelector->hasSelection()) {
    const DeviceInfo device = m_deviceSelector->selectedDevice();
    job.devicePath = device.path;
    job.deviceModel = device.model;
    //--- Advanced format: логический сектор носителя (512 у 512e/512n, 4096 у 4Kn) ---
    job.sectorSize = device.logicalSectorSize != 0 ? device.logicalSectorSize : 512;
  }
  return job;
}

void MainWindow::applyTheme(Theme theme)
{
  m_currentTheme = theme;

  //--- Режим «системная» реально смотрит на палитру Qt, а не просто берёт
  //    светлую тему: иначе переключатель ничего не менял ---
  bool dark = (theme == Theme::Dark);
  if (theme == Theme::System) {
    if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
      const QPalette palette = app->palette();
      dark = palette.color(QPalette::Window).lightness() < palette.color(QPalette::WindowText).lightness();
    }
  }

  const QString path = dark ? QStringLiteral(":/styles/lufus-dark.qss")
                            : QStringLiteral(":/styles/lufus.qss");

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    qWarning() << "MainWindow: не удалось открыть" << path << ":" << file.errorString();
    return;
  }

  if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
    app->setStyleSheet(QString::fromUtf8(file.readAll()));
  }
}

void MainWindow::loadSettings()
{
  m_settings.beginGroup("MainWindow");
  restoreGeometry(m_settings.value("geometry").toByteArray());
  restoreState(m_settings.value("windowState").toByteArray());

  m_includeInternal = m_settings.value("includeInternal", false).toBool();
  if (m_deviceSelector) {
    m_deviceSelector->setIncludeInternal(m_includeInternal);
  }
  //--- Проверка обновлений при запуске (по умолчанию включена) ---
  m_updateCheckOnStartup = m_settings.value("checkUpdatesOnStartup", true).toBool();
  if (m_actCheckUpdatesOnStartup) {
    m_actCheckUpdatesOnStartup->setChecked(m_updateCheckOnStartup);
  }
  m_currentTheme = Theme(m_settings.value("theme", int(Theme::System)).toInt());
  applyTheme(m_currentTheme);

  //--- Сессионное состояние (образ, режим записи) не восстанавливается между запусками,
  //    как в Rufus. Пользовательские настройки (окно, тема, язык, проверка обновлений)
  //    сохраняются отдельно. ---

  // Восстанавливаем выбор темы в меню
  if (m_settingsButton && m_settingsButton->menu()) {
    if (auto *themeMenu = m_settingsButton->menu()->findChild<QMenu *>(
            QStringLiteral("themeMenu"))) {
      for (QAction *act : themeMenu->actions()) {
        if (act->data().toInt() == int(m_currentTheme)) {
          act->setChecked(true);
          break;
        }
      }
    }
  }

  // Восстанавливаем выбор языка
  if (m_translationManager) {
    const int savedLang = m_settings.value("language", int(TranslationManager::Language::System)).toInt();
    const TranslationManager::Language lang = TranslationManager::Language(savedLang);
    m_translationManager->setLanguage(lang);

    if (m_settingsButton && m_settingsButton->menu()) {
      if (auto *langMenu = m_settingsButton->menu()->findChild<QMenu *>(
              QStringLiteral("languageMenu"))) {
        for (QAction *langAct : langMenu->actions()) {
          if (langAct->data().toInt() == savedLang) {
            langAct->setChecked(true);
            break;
          }
        }
      }
    }
  }

  //--- Persistence: включаем после того, как образ уже выбран и панель настроена ---
  if (m_persistence) {
    const bool persistenceEnabled = m_settings.value("persistenceEnabled", false).toBool();
    const quint64 persistenceBytes =
        quint64(m_settings.value("persistenceBytes", 0).toLongLong());
    if (persistenceEnabled && persistenceBytes > 0) {
      m_persistence->setValues(true, persistenceBytes);
    }
  }
  m_settings.endGroup();
}

void MainWindow::saveSettings()
{
  m_settings.beginGroup("MainWindow");
  m_settings.setValue("geometry", saveGeometry());
  m_settings.setValue("windowState", saveState());
  m_settings.setValue("includeInternal", m_includeInternal);
  m_settings.setValue("checkUpdatesOnStartup", m_updateCheckOnStartup);
  if (m_persistence) {
    m_settings.setValue("persistenceEnabled", m_persistence->enabled());
    m_settings.setValue("persistenceBytes", qint64(m_persistence->bytes()));
  }
  m_settings.setValue("theme", int(m_currentTheme));
  if (m_translationManager) {
    m_settings.setValue("language", int(m_translationManager->currentLanguage()));
  }
  m_settings.endGroup();
}

void MainWindow::onThemeChanged(Theme theme)
{
  if (theme == m_currentTheme) return;
  applyTheme(theme);
  m_currentTheme = theme;
  saveSettings(); // сохраняем сразу
}

void MainWindow::onLanguageChanged(TranslationManager::Language language)
{
  if (m_translationManager) {
    m_translationManager->setLanguage(language);
    saveSettings(); // сохраняем сразу
  }
}

void MainWindow::changeEvent(QEvent *event)
{
  //--- Qt присылает LanguageChange при установке/смене переводчика.
  //     Без обработчика уже созданные виджеты остались бы на старом языке. ---
  if (event->type() == QEvent::LanguageChange) {
    retranslateUi();
  }
  QMainWindow::changeEvent(event);
}

void MainWindow::retranslateUi()
{
  setWindowTitle(QStringLiteral("%1 %2")
                     .arg(QLatin1String(LUFUS_DISPLAY_NAME), QLatin1String(LUFUS_VERSION_STRING)));

  m_bootCaption->setText(tr("Boot selection:"));
  m_statusCaption->setText(tr("Status:"));

  //--- Комбобоксы пересобираем с сохранением выбора по userData ---
  const int boot = m_bootCombo->currentData().toInt();
  m_bootCombo->blockSignals(true);
  m_bootCombo->clear();
  m_bootCombo->addItem(tr("ISO Image file"), int(BootMode::Iso));
  m_bootCombo->addItem(tr("Raw disk image (DD)"), int(BootMode::DdRaw));
  m_bootCombo->addItem(tr("Non bootable"), int(BootMode::Format));
  m_bootCombo->addItem(tr("Secure erase"), int(BootMode::Erase));
  m_bootCombo->addItem(tr("Windows To Go"), int(BootMode::WindowsToGo));
  int index = m_bootCombo->findData(boot);
  m_bootCombo->setCurrentIndex(index >= 0 ? index : 0);
  m_bootCombo->blockSignals(false);

  m_bootCombo->setToolTip(
      tr("ISO: the image is extracted and the device gets a partition table and a filesystem. "
         "DD: the image is copied byte for byte. Non bootable: the device is only partitioned "
         "and formatted. Secure erase: the whole device is overwritten with zeros or random "
         "data. Windows To Go: a portable Windows installation is applied to an NTFS "
         "partition."));
  m_settingsButton->setText(tr("Settings"));
  m_settingsButton->setToolTip(tr("Theme, language and log settings"));
  m_checkUpdatesButton->setText(tr("Updates"));
  m_checkUpdatesButton->setToolTip(tr("Check whether a newer Lufus version is available"));
  m_updateBannerOpen->setText(tr("Open release"));
  m_updateBannerClose->setText(tr("Dismiss"));
  if (m_updateBanner->isVisible()) {
    m_updateBannerText->setText(
        tr("New version %1 is available (you have %2).")
            .arg(m_updateInfo.latestVersion, m_updateInfo.currentVersion));
  }
  m_downloadButton->setText(tr("Download"));
  m_downloadButton->setToolTip(tr("Download a Windows or UEFI Shell image"));
  m_checksumButton->setText(tr("Checksum"));
  m_checksumButton->setToolTip(tr("Show MD5, SHA-1 and SHA-256 checksums of the image"));

  if (m_themeMenu) m_themeMenu->setTitle(tr("Theme"));
  if (m_languageMenu) m_languageMenu->setTitle(tr("Language"));

  if (m_actThemeSystem) m_actThemeSystem->setText(tr("System"));
  if (m_actThemeLight) m_actThemeLight->setText(tr("Light"));
  if (m_actThemeDark) m_actThemeDark->setText(tr("Dark"));

  //--- Название языка оставляем на его собственном языке ---
  if (m_actLangSystem) m_actLangSystem->setText(tr("System language"));
  if (m_actLangRu) m_actLangRu->setText(QStringLiteral("Русский"));
  if (m_actLangEn) m_actLangEn->setText(QStringLiteral("English"));

  if (m_actSaveLog) m_actSaveLog->setText(tr("Save log..."));
  if (m_actClearLog) m_actClearLog->setText(tr("Clear log"));
  if (m_actFullLog) m_actFullLog->setText(tr("Show full log..."));
  if (m_actCheckUpdatesOnStartup) {
    m_actCheckUpdatesOnStartup->setText(tr("Check for updates on startup"));
  }

  if (!m_writing) {
    m_selectButton->setText(m_imagePath.isEmpty() ? tr("SELECT") : tr("OPEN"));
    m_startButton->setText(tr("READY"));
  }

  //--- Дочерние панели переводят свои подписи сами ---
  if (m_deviceSelector) m_deviceSelector->retranslate();
  if (m_eraseRandom) {
    m_eraseRandom->setText(tr("Random data instead of zeros"));
    m_eraseRandom->setToolTip(
        tr("Overwrite with random data from the system entropy source instead of zeros"));
  }
  if (m_fullFormat) {
    m_fullFormat->setText(tr("Full format (wipe the partition with zeros)"));
    m_fullFormat->setToolTip(
        tr("Overwrite the partition with zeros before creating the filesystem. "
           "Slower, but the previous data cannot be recovered"));
  }
  if (m_options) m_options->retranslate();
  if (m_persistence) m_persistence->retranslate();
  if (m_logDock) m_logDock->retranslate();
  if (m_progress) m_progress->retranslate();

  applyStartButtonState();
}

} // namespace lufus