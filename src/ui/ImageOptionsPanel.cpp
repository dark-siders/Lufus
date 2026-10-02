#include "ui/ImageOptionsPanel.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace lufsus {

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
  m_schemeCombo->setToolTip(tr("MBR совместим с BIOS и UEFI, GPT — только с UEFI"));
  fillCombo(m_schemeCombo, {{int(PartitionScheme::Mbr), tr("MBR")},
                            {int(PartitionScheme::Gpt), tr("GPT")}});

  m_targetCombo = new QComboBox(this);
  m_targetCombo->setToolTip(tr("Целевая система загрузки записанного носителя"));
  fillCombo(m_targetCombo, {{int(TargetSystem::Bios), tr("BIOS (or UEFI)")},
                            {int(TargetSystem::Uefi), tr("UEFI (non CSM)")}});

  m_fileSystemCombo = new QComboBox(this);
  m_fileSystemCombo->setToolTip(tr("Файловая система на носителе"));
  const auto &options = fileSystemOptions();
  for (const FileSystemOption &option : options) {
    m_fileSystemCombo->addItem(option.label, int(option.kind));
  }

  m_clusterCombo = new QComboBox(this);
  m_clusterCombo->setToolTip(tr("Размер кластера"));

  m_fileSystemInfo = new QToolButton(this);
  m_fileSystemInfo->setIcon(QIcon(QStringLiteral(":/icons/info.svg")));
  m_fileSystemInfo->setAutoRaise(true);
  m_fileSystemInfo->setFixedSize(20, 20);
  m_fileSystemInfo->setToolTip(tr("Почему именно эти файловые системы"));

  m_labelCaption = new QLabel(tr("New volume label:"), this);

  m_labelInfo = new QToolButton(this);
  m_labelInfo->setIcon(QIcon(QStringLiteral(":/icons/info.svg")));
  m_labelInfo->setAutoRaise(true);
  m_labelInfo->setFixedSize(20, 20);
  m_labelInfo->setToolTip(tr("Ограничения на метку тома"));

  m_labelEdit = new QLineEdit(this);
  m_labelEdit->setObjectName(QStringLiteral("volumeLabelEdit"));
  m_labelEdit->setMaxLength(11);

  auto *grid = new QGridLayout;
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setHorizontalSpacing(8);
  grid->setVerticalSpacing(4);

  const auto addRow = [grid, this](int row, const QString &caption, QWidget *widget) {
    auto *label = new QLabel(caption, this);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(label, row, 0);
    grid->addWidget(widget, row, 1);
  };

  addRow(0, tr("Partition scheme:"), m_schemeCombo);
  addRow(1, tr("Target system:"), m_targetCombo);
  addRow(2, tr("File system:"), m_fileSystemCombo);
  grid->addWidget(m_fileSystemInfo, 2, 2, Qt::AlignLeft | Qt::AlignVCenter);
  addRow(3, tr("Cluster size:"), m_clusterCombo);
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
  layout->addWidget(m_labelCaption);
  layout->addLayout(labelRow);
  layout->addWidget(m_labelEdit);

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
    Q_EMIT optionsChanged();
  });
  connect(m_clusterCombo, &QComboBox::currentIndexChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_labelEdit, &QLineEdit::textChanged, this, &ImageOptionsPanel::optionsChanged);
  connect(m_fileSystemInfo, &QToolButton::clicked, this, [this]() {
    QStringList lines;
    for (const FileSystemOption &option : fileSystemOptions()) {
      lines << QStringLiteral("%1 — %2").arg(option.label, option.note);
    }
    showInfo(lines.join(QLatin1Char('\n')));
  });
  connect(m_labelInfo, &QToolButton::clicked, this, [this]() {
    const FileSystemOption &option = fileSystemOption(fileSystem());
    showInfo(tr("Для выбранной файловой системы (%1) метка тома может содержать "
                "не более %2 символов.")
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
  m_targetCombo->setEnabled(optionsEnabled);
  m_fileSystemCombo->setEnabled(optionsEnabled);
  m_clusterCombo->setEnabled(optionsEnabled);
  m_fileSystemInfo->setEnabled(optionsEnabled);
  m_labelCaption->setEnabled(optionsEnabled);
  m_labelInfo->setEnabled(optionsEnabled);
  m_labelEdit->setEnabled(optionsEnabled);
}

void ImageOptionsPanel::setDdMode(bool ddMode)
{
  m_ddMode = ddMode;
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
    return tr("С раздела NTFS Windows не загрузится — ни в режиме BIOS, ни UEFI.");
  }
  if (kind == FileSystemKind::Ext4) {
    return tr("Содержимое ext4 недоступно в Windows; для установки Windows выберите FAT32.");
  }
  if (kind == FileSystemKind::Exfat) {
    return tr("exFAT не содержит загрузчика: Windows не загрузится с такого раздела.");
  }
  return QString();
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
  QMessageBox::information(this, tr("Справка"), text);
}

} // namespace lufsus