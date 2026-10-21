#include "ui/ImageOptionsPanel.h"
#include "core/Types.h"

#include <QComboBox>
#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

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
  const bool optionsEnabled = active && !m_ddMode;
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
  if (!m_isoInfo.hasLargeSquashfs || m_ddMode || !m_active) {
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