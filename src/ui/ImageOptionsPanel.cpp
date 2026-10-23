#include "ui/ImageOptionsPanel.h"
#include "core/IsoExtractor.h"
#include "core/Types.h"
#include "core/windows/WindowsImage.h"

#include <QComboBox>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <atomic>

namespace lufus {

namespace {

//--- Подписи полей совпадают с оригиналом Rufus ---
struct ComboEntry {
  int value;
  QString label;
};

void fillCombo(QComboBox *combo, const QList<ComboEntry> &entries)
{
  combo->clear();
  for (const ComboEntry &entry : entries) {
    combo->addItem(entry.label, entry.value);
  }
}

} // namespace

ImageOptionsPanel::ImageOptionsPanel(QWidget *parent)
    : QWidget(parent)
    , m_editionWatcher(new QFutureWatcher<EditionScanResult>(this))
{
  m_optionsCaption = new QLabel(tr("Image options:"), this);

  m_schemeCombo = new QComboBox(this);
  m_schemeCombo->setToolTip(tr("MBR compatible with BIOS and UEFI, GPT only with UEFI"));
  fillCombo(m_schemeCombo, {{int(PartitionScheme::Mbr), tr("MBR")},
                            {int(PartitionScheme::Gpt), tr("GPT")}});

  m_targetCombo = new QComboBox(this);
  m_targetCombo->setToolTip(tr("Target system for written media"));
  fillCombo(m_targetCombo, {{int(TargetSystem::Bios), tr("BIOS (or UEFI)")},
                            {int(TargetSystem::Uefi), tr("UEFI (non CSM)")}});

  m_fileSystemCombo = new QComboBox(this);
  m_fileSystemCombo->setToolTip(tr("Filesystem on target device"));
  fillFileSystems();

  m_clusterCombo = new QComboBox(this);
  m_clusterCombo->setToolTip(tr("Cluster size"));

  m_fileSystemInfo = new QToolButton(this);
  m_fileSystemInfo->setIcon(QIcon(QStringLiteral(":/icons/info.svg")));
  m_fileSystemInfo->setAutoRaise(true);
  m_fileSystemInfo->setFixedSize(20, 20);
  m_fileSystemInfo->setToolTip(tr("Why these filesystems"));

  m_labelCaption = new QLabel(tr("New volume label:"), this);

  m_labelInfo = new QToolButton(this);
  m_labelInfo->setIcon(QIcon(QStringLiteral(":/icons/info.svg")));
  m_labelInfo->setAutoRaise(true);
  m_labelInfo->setFixedSize(20, 20);
  m_labelInfo->setToolTip(tr("Volume label restrictions"));

  m_labelEdit = new QLineEdit(this);
  m_labelEdit->setObjectName(QStringLiteral("volumeLabelEdit"));
  m_labelEdit->setMaxLength(11);

  m_extendedLabelCheck = new QCheckBox(
      tr("Create extended label and icon files (autorun.inf)"), this);
  m_extendedLabelCheck->setToolTip(
      tr("Adds autorun.inf and a volume icon to the root of the drive so Windows "
         "Explorer shows the label and the icon"));

  m_editionCaption = new QLabel(tr("Windows edition:"), this);
  m_editionCaption->setVisible(false);
  m_editionCombo = new QComboBox(this);
  m_editionCombo->setVisible(false);
  m_editionCombo->setMinimumWidth(200);
  connect(m_editionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (index >= 0) {
              Q_EMIT optionsChanged();
            }
          });
  m_editionStatus = new QLabel(this);
  m_editionStatus->setWordWrap(true);
  m_editionStatus->setVisible(false);
  m_editionCancelButton = new QPushButton(tr("Cancel"), this);
  m_editionCancelButton->setVisible(false);
  connect(m_editionCancelButton, &QPushButton::clicked, this,
          &ImageOptionsPanel::cancelWindowsEditionScan);

  //--- Предупреждение о squashfs > 4 ГБ и кнопка переключения в DD-режим ---
  m_warningLabel = new QLabel(this);
  m_warningLabel->setWordWrap(true);
  m_warningLabel->setStyleSheet(
      QStringLiteral("QLabel { color: #ff9800; background: #fff3e0; padding: 6px; border-radius: 4px; }"));
  m_warningLabel->setVisible(false);

  m_switchToDdButton = new QPushButton(tr("Switch to DD mode"), this);
  m_switchToDdButton->setVisible(false);
  connect(m_switchToDdButton, &QPushButton::clicked, this,
          &ImageOptionsPanel::switchToDdModeRequested);

  auto *grid = new QGridLayout;
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setHorizontalSpacing(8);
  grid->setVerticalSpacing(4);

  const auto addRow = [grid, this](int row, const QString &caption, QLabel **labelOut,
                                   QWidget *widget) {
    auto *label = new QLabel(caption, this);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(label, row, 0);
    grid->addWidget(widget, row, 1);
    if (labelOut) {
      *labelOut = label;
    }
  };

  addRow(0, tr("Partition scheme:"), &m_schemeCaption, m_schemeCombo);
  addRow(1, tr("Target system:"), &m_targetCaption, m_targetCombo);
  addRow(2, tr("File system:"), &m_fileSystemCaption, m_fileSystemCombo);
  grid->addWidget(m_fileSystemInfo, 2, 2, Qt::AlignLeft | Qt::AlignVCenter);
  addRow(3, tr("Cluster size:"), &m_clusterCaption, m_clusterCombo);
  grid->setColumnStretch(1, 1);

  auto *labelRow = new QHBoxLayout;
  labelRow->setContentsMargins(0, 0, 0, 0);
  labelRow->setSpacing(4);
  labelRow->addWidget(m_labelInfo);

  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  layout->addWidget(m_optionsCaption);
  layout->addLayout(grid);
  layout->addSpacing(4);
  layout->addWidget(m_editionCaption);
  layout->addWidget(m_editionCombo);
  layout->addWidget(m_editionStatus);
  layout->addWidget(m_editionCancelButton, 0, Qt::AlignLeft);
  layout->addSpacing(4);
  layout->addWidget(m_warningLabel);       // Предупреждение о squashfs > 4 ГБ
  layout->addWidget(m_switchToDdButton);   // Кнопка переключения в DD
  layout->addSpacing(4);
  layout->addWidget(m_labelCaption);
  layout->addLayout(labelRow);
  layout->addWidget(m_labelEdit);
  layout->addSpacing(6);
  layout->addWidget(m_extendedLabelCheck);

  m_schemeCombo->setCurrentIndex(0);
  m_targetCombo->setCurrentIndex(0);
  rebuildClusterSizes();
  updateLabelLimit();
  setActive(false);

  connect(m_editionWatcher, &QFutureWatcher<EditionScanResult>::finished, this,
          &ImageOptionsPanel::onEditionScanFinished);
  m_editionProgressTimer = new QTimer(this);
  m_editionProgressTimer->setInterval(250);
  connect(m_editionProgressTimer, &QTimer::timeout, this, [this]() {
    if (!m_editionScanning || !m_editionPercent) {
      return;
    }
    const int percent = m_editionPercent->load();
    if (percent < 0) {
      return;
    }
    m_editionStatusText = tr("Reading the Windows editions... %1%").arg(percent);
    updateEditionUi();
  });

  connect(m_schemeCombo, &QComboBox::currentIndexChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_targetCombo, &QComboBox::currentIndexChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_fileSystemCombo, &QComboBox::currentIndexChanged, this, [this]() {
    rebuildClusterSizes();
    updateLabelLimit();
    updateLargeSquashfsWarning();
    Q_EMIT optionsChanged();
  });
  connect(m_clusterCombo, &QComboBox::currentIndexChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_labelEdit, &QLineEdit::textChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_extendedLabelCheck, &QCheckBox::toggled, this, &ImageOptionsPanel::optionsChanged);
  connect(m_fileSystemInfo, &QToolButton::clicked, this, [this]() {
    QStringList lines;
    for (const FileSystemOption &option : fileSystemOptions()) {
      lines << QStringLiteral("%1 — %2").arg(option.label, option.note);
    }
    showInfo(lines.join(QLatin1Char('\n')));
  });
  connect(m_labelInfo, &QToolButton::clicked, this, [this]() {
    const FileSystemOption &option = fileSystemOption(fileSystem());
    showInfo(tr("For the selected filesystem (%1) the volume label may contain at most %2 characters.")
                 .arg(fileSystemName(option.kind))
                 .arg(option.maxLabelLength));
  });
}

void ImageOptionsPanel::setActive(bool active)
{
  m_active = active;
  //--- В DD разметка не применяется; в Windows To Go схема, цель, ФС и метка
  //    фиксированы внутри писателя, менять их нечего ---
  const bool optionsEnabled = active && !m_ddMode && !m_wtgMode;
  m_optionsCaption->setEnabled(optionsEnabled);
  m_schemeCombo->setEnabled(optionsEnabled);
  //--- В режиме формата целевая система не нужна: загрузчика нет ---
  m_targetCombo->setEnabled(optionsEnabled && !m_formatMode);
  m_fileSystemCombo->setEnabled(optionsEnabled);
  m_clusterCombo->setEnabled(optionsEnabled);
  m_fileSystemInfo->setEnabled(optionsEnabled);
  m_labelCaption->setEnabled(optionsEnabled);
  m_labelInfo->setEnabled(optionsEnabled);
  m_labelEdit->setEnabled(optionsEnabled);
  m_extendedLabelCheck->setEnabled(optionsEnabled && m_extendedLabelAvailable);
  m_editionCaption->setEnabled(active && m_wtgMode);
  m_editionCombo->setEnabled(active && m_wtgMode && !m_editions.isEmpty());
}

void ImageOptionsPanel::setWtgMode(bool wtgMode)
{
  if (m_wtgMode == wtgMode) {
    return;
  }
  m_wtgMode = wtgMode;
  m_editionCaption->setVisible(wtgMode);
  m_editionCombo->setVisible(wtgMode);
  m_editionStatus->setVisible(wtgMode);
  setActive(m_active);
  updateEditionUi();
}

void ImageOptionsPanel::scanWindowsEditions(const QString &imagePath)
{
  if (imagePath.isEmpty()) {
    return;
  }
  if (m_scannedImagePath == imagePath && (m_editionScanning || m_editionOk)) {
    return;   // Уже читаем или уже прочитали этот образ
  }

  cancelWindowsEditionScan();

  m_scannedImagePath = imagePath;
  m_editions.clear();
  m_stagedWimPath.clear();
  m_staging.reset();
  m_editionOk = false;
  m_editionScanning = true;
  m_editionPercent = std::make_shared<std::atomic_int>(-1);
  m_editionStatusText = tr("Reading the Windows editions...");
  m_editionProgressTimer->start();
  updateEditionUi();

  auto cancelFlag = std::make_shared<std::atomic_bool>(false);
  m_editionCancel = cancelFlag;
  const QString path = imagePath;
  const bool haveWimTool = WimTool::isAvailable();
  const auto percentFlag = m_editionPercent;

  m_editionWatcher->setFuture(
      QtConcurrent::run([path, cancelFlag, haveWimTool, percentFlag]() {
    EditionScanResult result;
    result.imagePath = path;
    const auto cancelled = [cancelFlag]() { return cancelFlag->load(); };

    QString error;
    const WindowsImageInfo info = WindowsImage::inspectIso(path, &error);
    if (!error.isEmpty()) {
      result.error = error;
      return result;
    }
    if (!info.isWindows || info.installImagePath.isEmpty()) {
      result.error = QCoreApplication::translate(
          "lufus::ImageOptionsPanel",
          "The selected image is not a Windows installation image");
      return result;
    }
    if (!haveWimTool) {
      result.error = WimTool::missingReason();
      return result;
    }
    if (cancelled()) {
      result.cancelled = true;
      return result;
    }

    //--- Каталог для WIM: обычная ФС (файл может быть больше 4 ГиБ) ---
    QString parent;
    const QStringList candidates{QFileInfo(path).absolutePath(),
                                 QStringLiteral("/var/tmp"), QDir::tempPath(),
                                 QDir::homePath()};
    const quint64 needed = info.installImageSize + 512ull * 1024ull * 1024ull;
    quint64 bestFree = 0;
    for (const QString &candidate : candidates) {
      if (candidate.isEmpty()) {
        continue;
      }
      const QStorageInfo storage(candidate);
      if (!storage.isValid() || !storage.isReady() || storage.isReadOnly()) {
        continue;
      }
      const QString fsType = QString::fromLatin1(storage.fileSystemType()).toLower();
      if (fsType == QLatin1String("vfat") || fsType == QLatin1String("fat")
          || fsType == QLatin1String("msdos") || fsType == QLatin1String("exfat")) {
        continue;
      }
      const quint64 free = quint64(storage.bytesAvailable());
      if (free > bestFree) {
        bestFree = free;
        parent = candidate;
      }
      if (free >= needed) {
        parent = candidate;
        break;
      }
    }
    if (parent.isEmpty() || bestFree < needed) {
      result.error = QCoreApplication::translate(
          "lufus::ImageOptionsPanel",
          "No filesystem with enough space for the temporary WIM");
      return result;
    }

    auto staging = std::make_shared<QTemporaryDir>(parent + QStringLiteral("/lufus-wtg-XXXXXX"));
    if (!staging->isValid()) {
      result.error = QCoreApplication::translate(
          "lufus::ImageOptionsPanel",
          "Failed to create a temporary directory in %1").arg(parent);
      return result;
    }

    const IsoExtractor::Result extracted = IsoExtractor::extractSingleFile(
        path, info.installImagePath, staging->path(), {}, cancelled,
        [percentFlag](quint64 done, quint64 total) {
          if (total == 0 || !percentFlag) {
            return;
          }
          percentFlag->store(int((done * 100) / total));
        });
    if (cancelled()) {
      result.cancelled = true;
      return result;
    }
    if (!extracted.ok) {
      result.error = extracted.error;
      return result;
    }

    QString member = info.installImagePath;
    member.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (member.startsWith(QLatin1Char('/'))) {
      member.remove(0, 1);
    }
    const QString wimPath = staging->path() + QLatin1Char('/') + member;
    QString listError;
    const QList<WimImageInfo> editions = WimTool::listImages(wimPath, &listError);
    if (!listError.isEmpty()) {
      result.error = listError;
      return result;
    }
    if (editions.isEmpty()) {
      result.error = QCoreApplication::translate(
          "lufus::ImageOptionsPanel",
          "No Windows editions were found in the image");
      return result;
    }

    result.ok = true;
    result.editions = editions;
    result.staging = staging;
    result.stagedWimPath = wimPath;
    return result;
  }));
}

void ImageOptionsPanel::cancelWindowsEditionScan()
{
  if (!m_editionScanning) {
    return;
  }
  if (m_editionCancel) {
    m_editionCancel->store(true);
  }
  m_editionScanning = false;
  if (m_editionProgressTimer) {
    m_editionProgressTimer->stop();
  }
  m_editionStatusText.clear();
  m_editions.clear();
  m_stagedWimPath.clear();
  m_staging.reset();
  m_editionOk = false;
  updateEditionUi();
  Q_EMIT optionsChanged();
}

bool ImageOptionsPanel::windowsEditionsReady() const
{
  return m_editionOk && !m_editions.isEmpty() && windowsEditionIndex() >= 1;
}

int ImageOptionsPanel::windowsEditionIndex() const
{
  if (m_editionCombo->currentIndex() < 0) {
    return 0;
  }
  return m_editionCombo->currentData().toInt();
}

QString ImageOptionsPanel::windowsEditionsStatus() const
{
  return m_editionStatusText;
}

void ImageOptionsPanel::onEditionScanFinished()
{
  const EditionScanResult result = m_editionWatcher->result();
  m_editionScanning = false;
  m_editionCancel.reset();
  m_editionPercent.reset();
  if (m_editionProgressTimer) {
    m_editionProgressTimer->stop();
  }

  //--- Результат устаревшего сканирования (образ уже сменился) отбрасываем ---
  if (result.imagePath != m_scannedImagePath) {
    return;
  }

  if (result.cancelled) {
    m_editions.clear();
    m_stagedWimPath.clear();
    m_staging.reset();
    m_editionOk = false;
    m_editionStatusText.clear();
    updateEditionUi();
    Q_EMIT optionsChanged();
    return;
  }

  if (!result.ok) {
    m_editions.clear();
    m_stagedWimPath.clear();
    m_staging.reset();
    m_editionOk = false;
    m_editionStatusText = result.error.isEmpty()
                              ? tr("Could not read the Windows editions")
                              : result.error;
    updateEditionUi();
    Q_EMIT optionsChanged();
    return;
  }

  m_editionOk = true;
  m_editions = result.editions;
  m_staging = result.staging;
  m_stagedWimPath = result.stagedWimPath;
  m_editionCombo->blockSignals(true);
  m_editionCombo->clear();
  for (const WimImageInfo &image : m_editions) {
    const QString name = image.displayName.isEmpty() ? image.displayDescription : image.displayName;
    m_editionCombo->addItem(QStringLiteral("%1 (%2)").arg(name).arg(image.index), image.index);
  }
  m_editionCombo->setCurrentIndex(0);
  m_editionCombo->blockSignals(false);
  m_editionStatusText = tr("%n edition(s) found", "", m_editions.size());
  updateEditionUi();
  Q_EMIT optionsChanged();
}

void ImageOptionsPanel::updateEditionUi()
{
  m_editionCancelButton->setVisible(m_wtgMode && m_editionScanning);
  if (!m_wtgMode) {
    return;
  }
  const bool scanning = m_editionScanning;
  if (scanning) {
    m_editionStatus->setText(m_editionStatusText.isEmpty()
                                 ? tr("Reading the Windows editions...")
                                 : m_editionStatusText);
    m_editionStatus->setStyleSheet(QStringLiteral("QLabel { color: #9e9e9e; }"));
    m_editionStatus->setVisible(true);
  } else if (!m_editionStatusText.isEmpty()) {
    m_editionStatus->setText(m_editionStatusText);
    m_editionStatus->setStyleSheet(m_editionOk
                                       ? QStringLiteral("QLabel { color: #4caf50; }")
                                       : QStringLiteral("QLabel { color: #f44336; }"));
    m_editionStatus->setVisible(true);
  } else {
    m_editionStatus->setVisible(false);
  }
  setActive(m_active);
}

void ImageOptionsPanel::setExtendedLabelAvailable(bool available)
{
  if (m_extendedLabelAvailable == available) {
    return;
  }
  m_extendedLabelAvailable = available;
  setActive(m_active);
}

bool ImageOptionsPanel::extendedLabel() const
{
  return m_extendedLabelCheck->isChecked();
}

void ImageOptionsPanel::setDdMode(bool ddMode)
{
  m_ddMode = ddMode;
  setActive(m_active);
}

void ImageOptionsPanel::setFormatMode(bool formatMode)
{
  if (m_formatMode == formatMode) {
    return;
  }
  m_formatMode = formatMode;

  //--- Список ФС перестраиваем (в формате нет ext4): удерживаем сигналы,
  //    чтобы не рассылать optionsChanged во время переключения режима ---
  m_fileSystemCombo->blockSignals(true);
  fillFileSystems();
  m_fileSystemCombo->blockSignals(false);

  rebuildClusterSizes();
  updateLabelLimit();
  setActive(m_active);
}

void ImageOptionsPanel::setVolumeLabel(const QString &label)
{
  m_labelEdit->setText(label.left(m_labelEdit->maxLength()));
}

QString ImageOptionsPanel::volumeLabel() const
{
  return m_labelEdit->text();
}

PartitionScheme ImageOptionsPanel::scheme() const
{
  return PartitionScheme(m_schemeCombo->currentData().toInt());
}

TargetSystem ImageOptionsPanel::target() const
{
  return TargetSystem(m_targetCombo->currentData().toInt());
}

FileSystemKind ImageOptionsPanel::fileSystem() const
{
  return FileSystemKind(m_fileSystemCombo->currentData().toInt());
}

quint32 ImageOptionsPanel::clusterSize() const
{
  const quint32 size = m_clusterCombo->currentData().toUInt();
  return size != 0 ? size : defaultClusterSize(fileSystem()).bytes;
}

QString ImageOptionsPanel::compatibilityWarning() const
{
  const FileSystemKind kind = fileSystem();

  if (kind == FileSystemKind::Ntfs) {
    return tr("Windows will not boot from an NTFS partition, neither in BIOS mode nor in UEFI mode.");
  }
  if (kind == FileSystemKind::Ext4) {
    return tr("ext4 contents are not accessible in Windows; choose FAT32 to install Windows.");
  }
  if (kind == FileSystemKind::Exfat) {
    return tr("exFAT has no bootloader: Windows will not boot from such a partition.");
  }
  return QString();
}

void ImageOptionsPanel::fillFileSystems()
{
  const int previous = m_fileSystemCombo->currentData().toInt();

  m_fileSystemCombo->clear();
  for (const FileSystemOption &option : fileSystemOptions()) {
    //--- ext4 пропускаем в режиме формата: Windows его не читает (как в Rufus) ---
    if (m_formatMode && option.kind == FileSystemKind::Ext4) {
      continue;
    }
    m_fileSystemCombo->addItem(option.label, int(option.kind));
  }

  int index = m_fileSystemCombo->findData(previous);
  if (index < 0) {
    //--- Прежний выбор исчез из списка (был ext4): откатываемся на FAT32 ---
    index = m_fileSystemCombo->findData(int(FileSystemKind::Fat32));
  }
  m_fileSystemCombo->setCurrentIndex(index >= 0 ? index : 0);
}

void ImageOptionsPanel::rebuildClusterSizes()
{
  const FileSystemOption &option = fileSystemOption(fileSystem());
  const quint32 previous = m_clusterCombo->currentData().toUInt();

  m_clusterCombo->blockSignals(true);
  m_clusterCombo->clear();
  for (const ClusterSizeOption &cluster : option.clusterSizes) {
    m_clusterCombo->addItem(cluster.label, cluster.bytes);
  }

  const int index = m_clusterCombo->findData(previous);
  m_clusterCombo->setCurrentIndex(index >= 0 ? index : 0);
  m_clusterCombo->blockSignals(false);
}

void ImageOptionsPanel::updateLabelLimit()
{
  const FileSystemOption &option = fileSystemOption(fileSystem());
  const QString text = m_labelEdit->text();
  m_labelEdit->setMaxLength(option.maxLabelLength);
  m_labelEdit->setText(text.left(option.maxLabelLength));
}

void ImageOptionsPanel::showInfo(const QString &text)
{
  QMessageBox::information(this, tr("Help"), text);
}

void ImageOptionsPanel::retranslate()
{
  m_optionsCaption->setText(tr("Image options:"));
  m_schemeCaption->setText(tr("Partition scheme:"));
  m_targetCaption->setText(tr("Target system:"));
  m_fileSystemCaption->setText(tr("File system:"));
  m_clusterCaption->setText(tr("Cluster size:"));
  m_editionCaption->setText(tr("Windows edition:"));
  m_editionCancelButton->setText(tr("Cancel"));
  m_labelCaption->setText(tr("New volume label:"));
  m_extendedLabelCheck->setText(tr("Create extended label and icon files (autorun.inf)"));
  m_switchToDdButton->setText(tr("Switch to DD mode"));

  m_schemeCombo->setToolTip(tr("MBR compatible with BIOS and UEFI, GPT only with UEFI"));
  m_targetCombo->setToolTip(tr("Target system for written media"));
  m_fileSystemCombo->setToolTip(tr("Filesystem on target device"));
  m_clusterCombo->setToolTip(tr("Cluster size"));
  m_fileSystemInfo->setToolTip(tr("Why these filesystems"));
  m_labelInfo->setToolTip(tr("Volume label restrictions"));
  m_extendedLabelCheck->setToolTip(
      tr("Adds autorun.inf and a volume icon to the root of the drive so Windows "
         "Explorer shows the label and the icon"));

  //--- Пункты списков тоже переводимые, поэтому пересобираем их целиком,
  //    сохраняя выбранные значения через userData ---
  const int scheme = m_schemeCombo->currentData().toInt();
  const int target = m_targetCombo->currentData().toInt();
  const int fileSystem = m_fileSystemCombo->currentData().toInt();
  const quint32 cluster = m_clusterCombo->currentData().toUInt();

  m_schemeCombo->blockSignals(true);
  m_targetCombo->blockSignals(true);
  m_fileSystemCombo->blockSignals(true);
  m_clusterCombo->blockSignals(true);

  fillCombo(m_schemeCombo, {{int(PartitionScheme::Mbr), tr("MBR")},
                            {int(PartitionScheme::Gpt), tr("GPT")}});
  fillCombo(m_targetCombo, {{int(TargetSystem::Bios), tr("BIOS (or UEFI)")},
                            {int(TargetSystem::Uefi), tr("UEFI (non CSM)")}});

  fillFileSystems();

  int index = m_schemeCombo->findData(scheme);
  m_schemeCombo->setCurrentIndex(index >= 0 ? index : 0);
  index = m_targetCombo->findData(target);
  m_targetCombo->setCurrentIndex(index >= 0 ? index : 0);
  index = m_fileSystemCombo->findData(fileSystem);
  m_fileSystemCombo->setCurrentIndex(index >= 0 ? index : 0);

  m_schemeCombo->blockSignals(false);
  m_targetCombo->blockSignals(false);
  m_fileSystemCombo->blockSignals(false);

  rebuildClusterSizes();

  // rebuildClusterSizes() снял сигналы, возвращаем блокировку кластера
  m_clusterCombo->blockSignals(false);
  index = m_clusterCombo->findData(cluster);
  if (index >= 0) {
    m_clusterCombo->setCurrentIndex(index);
  }

  //--- Строка состояния редакций хранит переведённый текст: обновляем её ---
  if (m_editionScanning) {
    m_editionStatusText = tr("Reading the Windows editions...");
  } else if (m_editionOk) {
    m_editionStatusText = tr("%n edition(s) found", "", m_editions.size());
  }
  updateEditionUi();

  updateLargeSquashfsWarning();
}

void ImageOptionsPanel::setIsoInfo(const IsoImageInfo &info)
{
  m_isoInfo = info;
  updateLargeSquashfsWarning();
}

void ImageOptionsPanel::updateLargeSquashfsWarning()
{
  // Показываем предупреждение только если:
  // 1. Образ имеет большой squashfs
  // 2. Не в режиме DD (в DD режиме предупреждение не актуально)
  // 3. Панель активна
  if (!m_isoInfo.hasLargeSquashfs || m_ddMode || m_wtgMode || !m_active) {
    m_warningLabel->setVisible(false);
    m_switchToDdButton->setVisible(false);
    return;
  }

  const TargetSystem currentTarget = target();
  const FileSystemKind currentFs = fileSystem();

  if (currentTarget == TargetSystem::Bios) {
    // В BIOS режиме: показываем сильное предупреждение и кнопку переключения в DD
    m_warningLabel->setText(tr(
        "⚠ This image contains a squashfs file larger than 4 GB (%1). "
        "FAT32 cannot store files > 4 GB. "
        "BIOS boot in ISO mode will fail. "
        "Recommended: use DD mode instead.")
        .arg(formatSize(m_isoInfo.maxFileSize)));
    m_warningLabel->setVisible(true);
    m_switchToDdButton->setVisible(true);
  } else {
    // В UEFI режиме: показываем предупреждение, но не принуждаем к DD
    m_warningLabel->setText(tr(
        "⚠ This image contains a squashfs file larger than 4 GB (%1). "
        "FAT32 cannot store files > 4 GB. "
        "Consider using NTFS filesystem for UEFI boot.")
        .arg(formatSize(m_isoInfo.maxFileSize)));
    m_warningLabel->setVisible(true);
    m_switchToDdButton->setVisible(false);
  }

  // Если выбрана NTFS в UEFI — предупреждение можно скрыть (пользователь уже выбрал правильно)
  if (currentTarget == TargetSystem::Uefi && currentFs == FileSystemKind::Ntfs) {
    m_warningLabel->setVisible(false);
    m_switchToDdButton->setVisible(false);
  }
}

} // namespace lufus