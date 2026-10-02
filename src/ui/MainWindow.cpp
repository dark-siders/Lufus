#include "ui/MainWindow.h"

#include "core/DeviceEnumerator.h"
#include "core/Job.h"
#include "lufsus/LufusVersion.h"
#include "ui/AboutDialog.h"
#include "ui/BlockCheckDialog.h"
#include "ui/DeviceSelector.h"
#include "ui/ImageOptionsPanel.h"
#include "ui/LogDialog.h"
#include "ui/LogDock.h"
#include "ui/ProgressPanel.h"

#include <QAction>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>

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
{
  setWindowTitle(QStringLiteral("%1 %2")
                     .arg(QLatin1String(LUFUS_DISPLAY_NAME), QLatin1String(LUFUS_VERSION_STRING)));
  buildUi();

  m_deviceWatcher = new QFutureWatcher<DeviceEnumerator::Result>(this);
  connect(m_deviceWatcher, &QFutureWatcherBase::finished, this, [this]() {
    const DeviceEnumerator::Result result = m_deviceWatcher->result();
    if (!result.error.isEmpty()) {
      log(LogLevel::Warning, result.error);
    }
    m_deviceSelector->setDevices(result.devices);
    log(LogLevel::Info, tr("Найдено накопителей: %1").arg(result.devices.size()));
    m_progress->setIdle(tr("Готово"));
  });

  log(LogLevel::Info, tr("%1 %2 — запуск")
                          .arg(QLatin1String(LUFUS_DISPLAY_NAME),
                               QLatin1String(LUFUS_VERSION_STRING)));
  if (m_demoDevices) {
    log(LogLevel::Warning, tr("Демонстрационный режим: список накопителей демонстрационный (--demo-devices)"));
  }

  refreshDevices();
}

MainWindow::~MainWindow()
{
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
  auto *bootCaption = new QLabel(tr("Boot selection:"), central);
  m_bootCombo = new QComboBox(central);
  m_bootCombo->setObjectName(QStringLiteral("bootCombo"));
  m_bootCombo->addItem(tr("ISO Image file"), int(BootMode::Iso));
  m_bootCombo->addItem(tr("Raw disk image (DD)"), int(BootMode::DdRaw));
  m_bootCombo->setToolTip(tr("ISO — образ будет распакован, носитель получит таблицу "
                              "разделов и файловую систему. DD — образ копируется байт в байт."));

  m_alternativesButton = new QToolButton(central);
  m_alternativesButton->setObjectName(QStringLiteral("alternativesButton"));
  m_alternativesButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_alternativesButton->setAutoRaise(true);
  m_alternativesButton->setFixedSize(24, 24);
  m_alternativesButton->setToolTip(tr("Другие варианты загрузки"));
  m_alternativesButton->setPopupMode(QToolButton::InstantPopup);

  auto *alternativesMenu = new QMenu(m_alternativesButton);
  alternativesMenu->addAction(tr("ISO Image file"), this,
                             [this]() { m_bootCombo->setCurrentIndex(0); });
  alternativesMenu->addAction(tr("Raw disk image (DD)"), this,
                             [this]() { m_bootCombo->setCurrentIndex(1); });
  alternativesMenu->addSeparator();
  alternativesMenu->addAction(tr("Очистить журнал"), this, [this]() { m_logDock->clear(); });
  alternativesMenu->addAction(tr("Показать журнал целиком…"), this, &MainWindow::showFullLog);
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
  bootRow->addWidget(bootCaption);
  bootRow->addWidget(m_bootCombo, 1);
  bootRow->addWidget(m_alternativesButton);
  bootRow->addWidget(m_selectButton);
  bootRow->addWidget(m_imageSizeLabel);

  //--- Панель образа ---
  auto *imageFrame = new QFrame(central);
  imageFrame->setObjectName(QStringLiteral("imageFrame"));
  imageFrame->setFrameShape(QFrame::StyledPanel);

  m_options = new ImageOptionsPanel(imageFrame);

  auto *statusCaption = new QLabel(tr("Status:"), imageFrame);
  m_progress = new ProgressPanel(imageFrame);

  auto *frameLayout = new QVBoxLayout(imageFrame);
  frameLayout->setContentsMargins(12, 10, 12, 10);
  frameLayout->setSpacing(6);
  frameLayout->addLayout(bootRow);
  frameLayout->addSpacing(4);
  frameLayout->addWidget(m_options);
  frameLayout->addSpacing(6);
  frameLayout->addWidget(statusCaption);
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
  m_startButton->setToolTip(tr("Запись образа появится в Фазе 2"));

  m_extendedButton = new QToolButton(central);
  m_extendedButton->setObjectName(QStringLiteral("extendedButton"));
  m_extendedButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_extendedButton->setAutoRaise(false);
  m_extendedButton->setFixedSize(28, 40);
  m_extendedButton->setToolTip(tr("Дополнительные действия"));
  m_extendedButton->setPopupMode(QToolButton::InstantPopup);

  auto *extendedMenu = new QMenu(m_extendedButton);
  QAction *badBlocksAction = extendedMenu->addAction(tr("Проверить носитель на битые блоки…"));
  extendedMenu->addSeparator();

  QAction *internalAction = extendedMenu->addAction(tr("Показывать внутренние диски"));
  internalAction->setCheckable(true);
  internalAction->setChecked(m_includeInternal);
  internalAction->setToolTip(
      tr("В списке появятся диски, установленные в корпусе компьютера.\n"
         "Запись на них требует подтверждения."));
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
  log(LogLevel::Info, tr("Поиск накопителей…"));
  m_deviceWatcher->setFuture(DeviceEnumerator::enumerateAsync(options));
}

void MainWindow::onDeviceSelected(bool valid)
{
  updateDriveSizeLabel();
  applyStartButtonState();

  if (!valid) {
    return;
  }

  const DeviceInfo device = m_deviceSelector->selectedDevice();
  log(LogLevel::Info, tr("Выбран накопитель %1 — %2").arg(device.path, device.detailText()));

  //--- Причину, по которой запись запрещена или потребует подтверждения, показываем сразу ---
  const DeviceAssessment assessment = m_deviceSelector->selectedAssessment();
  if (assessment.isForbidden()) {
    log(LogLevel::Error, tr("Запись запрещена: %1").arg(assessment.reason));
  } else if (assessment.requiresConfirmation()) {
    log(LogLevel::Warning, tr("Потребуется подтверждение: %1").arg(assessment.reason));
  }
}

void MainWindow::onSelectImage()
{
  const QString initial =
      QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  const QString fileName = QFileDialog::getOpenFileName(
      this, tr("Выбор образа"), initial,
      tr("Образы дисков (*.iso *.img *.dd *.raw *.ima *.vhd *.vmdk);;Все файлы (*)"));
  if (fileName.isEmpty()) {
    return;
  }

  const QFileInfo info(fileName);
  m_imagePath = info.absoluteFilePath();
  m_imageSize = static_cast<quint64>(info.size());

  const QString baseName = info.completeBaseName();
  m_options->setVolumeLabel(baseName);
  m_imageSizeLabel->setText(formatSize(m_imageSize));

  log(LogLevel::Info, tr("Выбран образ: %1 (%2)").arg(info.fileName(), formatSize(m_imageSize)));
  log(LogLevel::Info, tr("Режим: %1").arg(writeModeName(currentMode())));

  m_options->setActive(true);
  m_progress->setIdle(tr("Готово"));
  reportCompatibility();
  applyStartButtonState();
}

void MainWindow::onBootModeChanged()
{
  const bool ddMode = currentMode() == WriteMode::DdRaw;
  m_options->setDdMode(ddMode);
  m_modeLabel->setText(writeModeName(currentMode()));

  if (ddMode) {
    log(LogLevel::Info, tr("Режим DD: образ будет скопирован на носитель без изменений, "
                           "параметры разметки и файловой системы не применяются"));
  } else {
    log(LogLevel::Info, tr("Режим ISO: носитель получит таблицу разделов %1, файловую "
                           "систему %2 и содержимое образа")
                           .arg(partitionSchemeName(m_options->scheme()),
                                fileSystemName(m_options->fileSystem())));
  }

  reportCompatibility();
  applyStartButtonState();
}

void MainWindow::onOptionsChanged()
{
  if (m_imagePath.isEmpty()) {
    return;
  }
  if (currentMode() == WriteMode::Iso) {
    log(LogLevel::Info, tr("Параметры: %1, %2, %3, кластер %4 байт, метка «%5»")
                             .arg(partitionSchemeName(m_options->scheme()),
                                  m_options->target() == TargetSystem::Uefi
                                      ? tr("UEFI")
                                      : tr("BIOS (или UEFI)"),
                                  fileSystemName(m_options->fileSystem()))
                             .arg(m_options->clusterSize())
                             .arg(m_options->volumeLabel()));
  }
  reportCompatibility();
}

void MainWindow::onStartClicked()
{
  log(LogLevel::Info, tr("Запись образа на носитель появится в Фазе 2"));
  log(LogLevel::Info, tr("Подготовлено задание: %1").arg(currentJob().toJson()));
  m_progress->setIdle(tr("Запись пока не реализована"));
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
    m_progress->setIdle(tr("Готово"));
  } else if (!imageReady) {
    m_progress->setIdle(tr("Выберите образ"));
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
  if (m_deviceSelector->hasSelection()) {
    const DeviceInfo device = m_deviceSelector->selectedDevice();
    job.devicePath = device.path;
    job.deviceModel = device.model;
  }
  return job;
}

} // namespace lufsus