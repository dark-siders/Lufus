#include "ui/MainWindow.h"

#include "core/DeviceEnumerator.h"
#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/RootAuthority.h"
#include "lufus/LufusVersion.h"
#include "ui/AboutDialog.h"
#include "ui/BlockCheckDialog.h"
#include "ui/DeviceSelector.h"
#include "ui/ImageOptionsPanel.h"
#include "ui/LogDialog.h"
#include "ui/LogDock.h"
#include "ui/ProgressPanel.h"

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
    log(LogLevel::Info, tr("Найдено накопителей: %1").arg(result.devices.size()));
    m_progress->setIdle(tr("Готово"));
  });

  log(LogLevel::Info, tr("%1 %2 — запуск")
                          .arg(QLatin1String(LUFUS_DISPLAY_NAME),
                               QLatin1String(LUFUS_VERSION_STRING)));
  if (m_demoDevices) {
    log(LogLevel::Warning, tr("Демонстрационный режим: список накопителей демонстрационный (--demo-devices)"));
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

  // Тема оформления
  auto *themeMenu = alternativesMenu->addMenu(tr("Тема"));
  auto *themeGroup = new QActionGroup(themeMenu);
  themeGroup->setExclusive(true);

  auto *actSystem = themeMenu->addAction(tr("Системная"));
  actSystem->setCheckable(true);
  actSystem->setData(int(Theme::System));
  themeGroup->addAction(actSystem);

  auto *actLight = themeMenu->addAction(tr("Светлая"));
  actLight->setCheckable(true);
  actLight->setData(int(Theme::Light));
  themeGroup->addAction(actLight);

  auto *actDark = themeMenu->addAction(tr("Тёмная"));
  actDark->setCheckable(true);
  actDark->setData(int(Theme::Dark));
  themeGroup->addAction(actDark);

  connect(themeGroup, &QActionGroup::triggered, this, [this](QAction *act) {
    onThemeChanged(Theme(act->data().toInt()));
  });

  // Язык интерфейса
  auto *langMenu = alternativesMenu->addMenu(tr("Язык"));
  auto *langGroup = new QActionGroup(langMenu);
  langGroup->setExclusive(true);

  auto *actSysLang = langMenu->addAction(tr("Системный"));
  actSysLang->setCheckable(true);
  actSysLang->setData(int(TranslationManager::Language::System));
  langGroup->addAction(actSysLang);

  auto *actRu = langMenu->addAction(tr("Русский"));
  actRu->setCheckable(true);
  actRu->setData(int(TranslationManager::Language::Russian));
  langGroup->addAction(actRu);

  auto *actEn = langMenu->addAction(tr("English"));
  actEn->setCheckable(true);
  actEn->setData(int(TranslationManager::Language::English));
  langGroup->addAction(actEn);

  connect(langGroup, &QActionGroup::triggered, this, [this](QAction *act) {
    onLanguageChanged(TranslationManager::Language(act->data().toInt()));
  });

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
  if (m_writing) {
    return;
  }

  const WriteJob job = currentJob();
  if (job.imagePath.isEmpty() || job.devicePath.isEmpty()) {
    log(LogLevel::Error, tr("Задание неполное: выберите образ и носитель"));
    return;
  }

  const DeviceAssessment assessment = m_deviceSelector->selectedAssessment();
  if (assessment.isForbidden()) {
    QMessageBox::critical(this, tr("Запись запрещена"),
                          tr("Запись на этот носитель запрещена:\n%1").arg(assessment.reason));
    return;
  }
  if (assessment.requiresConfirmation()) {
    const QMessageBox::StandardButton btn = QMessageBox::question(
        this, tr("Подтверждение записи"),
        tr("Для записи на этот носитель требуется подтверждение:\n%1\n\nПродолжить?")
            .arg(assessment.reason),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) {
      return;
    }
  }

  m_writing = true;
  m_startButton->setText(tr("CANCEL"));
  m_startButton->setEnabled(true);
  disconnect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  connect(m_startButton, &QPushButton::clicked, this, &MainWindow::cancelWrite);

  m_progress->applyProgress({WriteStage::Analysing, 0, 0, 0, tr("Начинаем запись...")});
  log(LogLevel::Info, tr("Начинаем запись: %1 → %2").arg(job.imagePath, job.devicePath));

  m_rootAuthority->start(job);
}

void MainWindow::cancelWrite()
{
  if (!m_writing) {
    return;
  }
  m_rootAuthority->cancel();
  m_startButton->setText(tr("Отмена..."));
  m_startButton->setEnabled(false);
  log(LogLevel::Warning, tr("Отмена записи..."));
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
    log(LogLevel::Error, tr("Запись завершена с ошибкой: %1").arg(error));
    m_progress->applyFinished(false, error);
  } else {
    log(LogLevel::Success, tr("Запись успешно завершена, записано %1").arg(formatSize(bytesWritten)));
    m_progress->applyFinished(true, tr("Готово"));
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

void MainWindow::applyTheme(Theme theme)
{
  m_currentTheme = theme;
  QString styleSheet;
  switch (theme) {
    case Theme::Dark:
      styleSheet = QString::fromUtf8(QFile(":/styles/lufus-dark.qss").readAll());
      break;
    case Theme::Light:
    case Theme::System:
    default:
      styleSheet = QString::fromUtf8(QFile(":/styles/lufus.qss").readAll());
      break;
  }
  qobject_cast<QApplication *>(QCoreApplication::instance())->setStyleSheet(styleSheet);
}

void MainWindow::loadSettings()
{
  m_settings.beginGroup("MainWindow");
  restoreGeometry(m_settings.value("geometry").toByteArray());
  restoreState(m_settings.value("windowState").toByteArray());

  m_includeInternal = m_settings.value("includeInternal", false).toBool();
  m_currentTheme = Theme(m_settings.value("theme", int(Theme::System)).toInt());
  applyTheme(m_currentTheme);

  // Восстанавливаем выбор темы в меню
  if (m_alternativesButton && m_alternativesButton->menu()) {
    auto *themeMenu = m_alternativesButton->menu()->findChild<QMenu *>();
    if (themeMenu) {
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

    // Восстанавливаем выбор языка в меню
    if (m_alternativesButton && m_alternativesButton->menu()) {
      auto *langMenu = m_alternativesButton->menu()->findChild<QMenu *>("", Qt::FindDirectChildrenOnly);
      // Find the language submenu by checking menu actions
      for (QAction *act : m_alternativesButton->menu()->actions()) {
        if (act->menu() && act->text().contains(tr("Язык"), Qt::CaseInsensitive)) {
          for (QAction *langAct : act->menu()->actions()) {
            if (langAct->data().toInt() == savedLang) {
              langAct->setChecked(true);
              break;
            }
          }
          break;
        }
      }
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

} // namespace lufsus