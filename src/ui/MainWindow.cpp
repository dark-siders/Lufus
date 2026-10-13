#include "ui/MainWindow.h"

#include "core/DeviceEnumerator.h"
#include "core/IsoImage.h"
#include "core/IsoLayout.h"
#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/Persistence.h"
#include "core/RootAuthority.h"
#include "core/windows/WindowsApplier.h"
#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsImage.h"
#include "lufus/LufusVersion.h"
#include "ui/AboutDialog.h"
#include "ui/BlockCheckDialog.h"
#include "ui/DeviceSelector.h"
#include "ui/ImageOptionsPanel.h"
#include "ui/LogDialog.h"
#include "ui/LogDock.h"
#include "ui/PersistencePanel.h"
#include "ui/ProgressPanel.h"
#include "ui/WindowsOptionsPanel.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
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
#include <QToolButton>
#include <QVBoxLayout>
#include <QSettings>

namespace lufsus {

namespace {

enum class BootMode {
  Iso,
  DdRaw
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

  //--- Строка выбора образа ---
  m_bootCaption = new QLabel(tr("Boot selection:"), central);
  m_bootCombo = new QComboBox(central);
  m_bootCombo->setObjectName(QStringLiteral("bootCombo"));
  m_bootCombo->addItem(tr("ISO Image file"), int(BootMode::Iso));
  m_bootCombo->addItem(tr("Raw disk image (DD)"), int(BootMode::DdRaw));
  m_bootCombo->setToolTip(tr("ISO: the image is extracted and the device gets a partition table and a filesystem. DD: the image is copied byte for byte."));

  m_alternativesButton = new QToolButton(central);
  m_alternativesButton->setObjectName(QStringLiteral("alternativesButton"));
  m_alternativesButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_alternativesButton->setAutoRaise(true);
  m_alternativesButton->setFixedSize(24, 24);
  m_alternativesButton->setToolTip(tr("Other boot options"));
  m_alternativesButton->setPopupMode(QToolButton::InstantPopup);

  auto *alternativesMenu = new QMenu(m_alternativesButton);
  m_actBootIso = alternativesMenu->addAction(tr("ISO Image file"), this,
                             [this]() { m_bootCombo->setCurrentIndex(0); });
  m_actBootDd = alternativesMenu->addAction(tr("Raw disk image (DD)"), this,
                             [this]() { m_bootCombo->setCurrentIndex(1); });
  alternativesMenu->addSeparator();

  // Тема оформления
  auto *themeMenu = alternativesMenu->addMenu(tr("Theme"));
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
  auto *langMenu = alternativesMenu->addMenu(tr("Language"));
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

  alternativesMenu->addSeparator();
  m_actClearLog = alternativesMenu->addAction(tr("Clear log"), this, [this]() { m_logDock->clear(); });
  m_actFullLog = alternativesMenu->addAction(tr("Show full log..."), this, &MainWindow::showFullLog);
  m_alternativesButton->setMenu(alternativesMenu);

  m_selectButton = new QPushButton(tr("SELECT"), central);
  m_selectButton->setObjectName(QStringLiteral("selectButton"));
  m_selectButton->setMinimumWidth(110);

  m_imageSizeLabel = new QLabel(central);
  m_imageSizeLabel->setObjectName(QStringLiteral("imageSizeLabel"));
  m_imageSizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_imageSizeLabel->setMinimumWidth(72);

  auto *bootRow = new QHBoxLayout;
  bootRow->setContentsMargins(0, 0, 0, 0);
  bootRow->setSpacing(4);
  bootRow->addWidget(m_bootCaption);
  bootRow->addWidget(m_bootCombo, 1);
  bootRow->addWidget(m_alternativesButton);
  bootRow->addWidget(m_selectButton);
  bootRow->addWidget(m_imageSizeLabel);

  //--- Панель образа ---
  auto *imageFrame = new QFrame(central);
  imageFrame->setObjectName(QStringLiteral("imageFrame"));
  imageFrame->setFrameShape(QFrame::StyledPanel);

  m_options = new ImageOptionsPanel(imageFrame);

  m_persistence = new PersistencePanel(imageFrame);

  m_statusCaption = new QLabel(tr("Status:"), imageFrame);
  m_progress = new ProgressPanel(imageFrame);

  auto *frameLayout = new QVBoxLayout(imageFrame);
  frameLayout->setContentsMargins(12, 10, 12, 10);
  frameLayout->setSpacing(6);
  frameLayout->addLayout(bootRow);
  frameLayout->addSpacing(4);
  frameLayout->addWidget(m_options);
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

  m_extendedButton = new QToolButton(central);
  m_extendedButton->setObjectName(QStringLiteral("extendedButton"));
  m_extendedButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_extendedButton->setAutoRaise(false);
  m_extendedButton->setFixedSize(28, 40);
  m_extendedButton->setToolTip(tr("Additional actions"));
  m_extendedButton->setPopupMode(QToolButton::InstantPopup);

  auto *extendedMenu = new QMenu(m_extendedButton);
  QAction *badBlocksAction = extendedMenu->addAction(tr("Check device for bad blocks..."));
  m_actBadBlocks = badBlocksAction;
  extendedMenu->addSeparator();

  QAction *internalAction = extendedMenu->addAction(tr("Show internal disks"));
  m_actInternal = internalAction;
  internalAction->setCheckable(true);
  internalAction->setChecked(m_includeInternal);
  internalAction->setToolTip(
      tr("Disks installed inside the computer case will appear in the list.\n"
         "Writing to them requires confirmation."));
  connect(internalAction, &QAction::toggled, this, [this](bool checked) {
    m_includeInternal = checked;
    refreshDevices();
  });

  m_extendedButton->setMenu(extendedMenu);

  m_aboutButton = new QPushButton(tr("About"), central);
  m_aboutButton->setObjectName(QStringLiteral("aboutButton"));
  m_aboutButton->setMinimumSize(90, 40);

  auto *bottomRow = new QHBoxLayout;
  bottomRow->setContentsMargins(0, 0, 0, 0);
  bottomRow->setSpacing(6);
  bottomRow->addWidget(m_logDock->toggleButton());
  bottomRow->addWidget(m_modeLabel);
  bottomRow->addStretch(1);
  bottomRow->addWidget(m_driveSizeLabel);
  bottomRow->addWidget(m_startButton);
  bottomRow->addWidget(m_extendedButton);
  bottomRow->addWidget(m_aboutButton);

  auto *rootLayout = new QVBoxLayout(central);
  rootLayout->setContentsMargins(8, 8, 8, 8);
  rootLayout->setSpacing(6);
  rootLayout->addWidget(m_deviceSelector);
  rootLayout->addWidget(imageFrame, 1);
  rootLayout->addLayout(bottomRow);
  rootLayout->addWidget(m_logDock);

  setCentralWidget(central);

  auto *status = new QLabel(this);
  status->setObjectName(QStringLiteral("infoBar"));
  statusBar()->addPermanentWidget(status);

  connect(m_selectButton, &QPushButton::clicked, this, &MainWindow::onSelectImage);
  connect(m_bootCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onBootModeChanged);
  connect(m_options, &ImageOptionsPanel::optionsChanged, this, &MainWindow::onOptionsChanged);
  connect(m_persistence, &PersistencePanel::optionsChanged, this, &MainWindow::onOptionsChanged);
  connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  connect(m_aboutButton, &QPushButton::clicked, this, &MainWindow::showAbout);
  connect(badBlocksAction, &QAction::triggered, this, [this]() {
    if (m_deviceSelector->hasSelection()) {
      showBadBlocks(m_deviceSelector->selectedDevice());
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

//--- Обновляет подписи, параметры и доступность кнопки START под выбранный образ.
//--- Используется и при ручном выборе, и при восстановлении из настроек. ---
void MainWindow::applySelectedImage(const QString &fileName, bool logIt)
{
  const QFileInfo info(fileName);
  m_imagePath = info.absoluteFilePath();
  m_imageSize = static_cast<quint64>(info.size());

  m_options->setVolumeLabel(info.completeBaseName());
  m_imageSizeLabel->setText(formatSize(m_imageSize));

  if (logIt) {
    log(LogLevel::Info, tr("Selected image: %1 (%2)").arg(info.fileName(), formatSize(m_imageSize)));
    log(LogLevel::Info, tr("Mode: %1").arg(writeModeName(currentMode())));
  }

  m_options->setActive(true);
  updatePersistenceSupport();
  m_progress->setIdle(tr("Done"));
  reportCompatibility();
  applyStartButtonState();
}

void MainWindow::onBootModeChanged()
{
  const bool ddMode = currentMode() == WriteMode::DdRaw;
  m_options->setDdMode(ddMode);
  updatePersistenceSupport();
  m_modeLabel->setText(writeModeName(currentMode()));

  if (ddMode) {
    log(LogLevel::Info, tr("DD mode: the image will be copied to the device unchanged; "
                           "partition and filesystem settings are not applied"));
  } else {
    log(LogLevel::Info, tr("ISO mode: the device will get a %1 partition table, a %2 filesystem "
                           "and the image contents")
                           .arg(partitionSchemeName(m_options->scheme()),
                                fileSystemName(m_options->fileSystem())));
  }

  reportCompatibility();
  applyStartButtonState();
}

void MainWindow::updatePersistenceSupport()
{
  if (m_imagePath.isEmpty() || currentMode() != WriteMode::Iso) {
    m_persistence->setActive(false);
    m_persistence->setSupport(
        false, currentMode() == WriteMode::DdRaw
                   ? tr("Persistence is not available in DD mode")
                   : tr("Select a bootable image to enable persistence"));
    return;
  }

  //--- Детект читает каталог образа: на большом ISO это заметная пауза ---
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const LiveImageInfo live = IsoImage::detectLive(m_imagePath);
  QApplication::restoreOverrideCursor();

  m_persistence->setActive(true);
  if (live.isLive && Persistence::isCasper(live.distroId)) {
    m_persistence->setSupport(true, QString());
    updatePersistenceLimits();
  } else {
    m_persistence->setSupport(
        false, tr("Persistence is available only for Ubuntu, Debian and Linux Mint live images"));
  }
}

void MainWindow::updatePersistenceLimits()
{
  //--- Файл фиксированного размера: он должен поместиться рядом с образом ---
  quint64 maxBytes = Persistence::maxBytes(m_options->fileSystem());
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
  if (m_imagePath.isEmpty()) {
    return;
  }
  if (currentMode() == WriteMode::Iso) {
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

  //--- В режиме DD образ копируется побайтово: файлы в нём не разбираются,
  //    и модификации были бы молчаливым пустым делом. Rufus в DD-режиме
  //    такой диалог вообще не показывает. Проверка стоит ДО детекта образа:
  //    иначе каждый .img лишний раз сканируется как ISO, а в журнал попадает
  //    ложное предупреждение о том, что образ не разобрался. ---
  if (job->mode != WriteMode::Iso) {
    log(LogLevel::Info, tr("Windows options are not available in DD mode: the image will be "
                           "copied unchanged"));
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
  if (job.imagePath.isEmpty() || job.devicePath.isEmpty()) {
    log(LogLevel::Error, tr("Job is incomplete: select an image and a device"));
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
  log(LogLevel::Info, tr("Starting write: %1 → %2").arg(prepared.imagePath, prepared.devicePath));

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

  if (!error.isEmpty()) {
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

void MainWindow::showFullLog()
{
  LogDialog dialog(this);
  dialog.setText(m_logDock->plainText());
  dialog.exec();
}

void MainWindow::showBadBlocks(const DeviceInfo &device)
{
  BlockCheckDialog dialog(this);
  dialog.setDevicePath(device.path);
  dialog.exec();
}

void MainWindow::applyStartButtonState()
{
  const bool deviceReady = m_deviceSelector->isSelectionWritable();
  const bool imageReady = !m_imagePath.isEmpty();
  m_startButton->setEnabled(deviceReady && imageReady);
  m_startButton->setText(tr("READY"));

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
  return m_bootCombo->currentData().toInt() == int(BootMode::DdRaw) ? WriteMode::DdRaw
                                                                    : WriteMode::Iso;
}

void MainWindow::log(LogLevel level, const QString &message)
{
  m_logDock->append(level, message);
}

void MainWindow::reportCompatibility()
{
  if (m_imagePath.isEmpty() || currentMode() == WriteMode::DdRaw) {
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
  job.persistenceBytes = m_persistence->bytes();
  if (m_deviceSelector->hasSelection()) {
    const DeviceInfo device = m_deviceSelector->selectedDevice();
    job.devicePath = device.path;
    job.deviceModel = device.model;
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
  m_currentTheme = Theme(m_settings.value("theme", int(Theme::System)).toInt());
  applyTheme(m_currentTheme);

  //--- Последний выбранный образ: восстанавливаем, только если файл на месте ---
  const QString lastImage = m_settings.value("lastImagePath").toString();
  if (!lastImage.isEmpty()) {
    const QFileInfo info(lastImage);
    if (info.exists() && info.isFile()) {
      applySelectedImage(info.absoluteFilePath(), /*logIt=*/false);
    }
  }

  //--- Режим записи (ISO/DD) ---
  if (m_bootCombo) {
    const int savedMode = m_settings.value("writeMode", int(BootMode::Iso)).toInt();
    const int index = m_bootCombo->findData(savedMode);
    if (index >= 0) {
      m_bootCombo->setCurrentIndex(index);
    }
  }

  // Восстанавливаем выбор темы в меню
  if (m_alternativesButton && m_alternativesButton->menu()) {
    if (auto *themeMenu = m_alternativesButton->menu()->findChild<QMenu *>(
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

    if (m_alternativesButton && m_alternativesButton->menu()) {
      if (auto *langMenu = m_alternativesButton->menu()->findChild<QMenu *>(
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
  if (m_persistence) {
    m_settings.setValue("persistenceEnabled", m_persistence->enabled());
    m_settings.setValue("persistenceBytes", qint64(m_persistence->bytes()));
  }
  m_settings.setValue("theme", int(m_currentTheme));
  m_settings.setValue("lastImagePath", m_imagePath);
  if (m_bootCombo) {
    m_settings.setValue("writeMode", m_bootCombo->currentData().toInt());
  }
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
  int index = m_bootCombo->findData(boot);
  m_bootCombo->setCurrentIndex(index >= 0 ? index : 0);
  m_bootCombo->blockSignals(false);

  m_bootCombo->setToolTip(
      tr("ISO: the image is extracted and the device gets a partition table and a filesystem. "
         "DD: the image is copied byte for byte."));
  m_alternativesButton->setToolTip(tr("Other boot options"));
  m_extendedButton->setToolTip(tr("Additional actions"));

  if (m_themeMenu) m_themeMenu->setTitle(tr("Theme"));
  if (m_languageMenu) m_languageMenu->setTitle(tr("Language"));

  if (m_actBootIso) m_actBootIso->setText(tr("ISO Image file"));
  if (m_actBootDd) m_actBootDd->setText(tr("Raw disk image (DD)"));

  if (m_actThemeSystem) m_actThemeSystem->setText(tr("System"));
  if (m_actThemeLight) m_actThemeLight->setText(tr("Light"));
  if (m_actThemeDark) m_actThemeDark->setText(tr("Dark"));

  //--- Название языка оставляем на его собственном языке ---
  if (m_actLangSystem) m_actLangSystem->setText(tr("System language"));
  if (m_actLangRu) m_actLangRu->setText(QStringLiteral("Русский"));
  if (m_actLangEn) m_actLangEn->setText(QStringLiteral("English"));

  if (m_actClearLog) m_actClearLog->setText(tr("Clear log"));
  if (m_actFullLog) m_actFullLog->setText(tr("Show full log..."));
  if (m_actBadBlocks) m_actBadBlocks->setText(tr("Check device for bad blocks..."));
  if (m_actInternal) m_actInternal->setText(tr("Show internal disks"));

  if (!m_writing) {
    m_selectButton->setText(m_imagePath.isEmpty() ? tr("SELECT") : tr("OPEN"));
    m_startButton->setText(tr("READY"));
  }

  //--- Дочерние панели переводят свои подписи сами ---
  if (m_deviceSelector) m_deviceSelector->retranslate();
  if (m_options) m_options->retranslate();
  if (m_persistence) m_persistence->retranslate();
  if (m_logDock) m_logDock->retranslate();
  if (m_progress) m_progress->retranslate();

  applyStartButtonState();
}

} // namespace lufsus