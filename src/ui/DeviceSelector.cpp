#include "ui/DeviceSelector.h"

#include "core/SystemDiskFilter.h"
#include "core/Types.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QToolButton>

namespace lufsus {

namespace {

QString riskSuffix(const DeviceAssessment &assessment)
{
  if (assessment.isForbidden()) {
    return assessment.reason;
  }
  if (assessment.requiresConfirmation()) {
    return QCoreApplication::translate("DeviceSelector", "confirmation required: %1")
        .arg(assessment.reason);
  }
  return QString();
}

} // namespace

DeviceSelector::DeviceSelector(QWidget *parent)
    : QWidget(parent)
{
  m_caption = new QLabel(tr("Device:"), this);

  m_combo = new QComboBox(this);
  m_combo->setObjectName(QStringLiteral("deviceCombo"));
  m_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  m_combo->setMinimumWidth(360);
  m_combo->setToolTip(tr("Device for writing image"));

  m_refreshButton = new QToolButton(this);
  m_refreshButton->setObjectName(QStringLiteral("deviceRefreshButton"));
  m_refreshButton->setIcon(QIcon(QStringLiteral(":/icons/refresh.svg")));
  m_refreshButton->setToolTip(tr("Refresh list"));
  m_refreshButton->setAutoRaise(true);
  m_refreshButton->setFixedSize(24, 24);

  m_badBlocksButton = new QToolButton(this);
  m_badBlocksButton->setObjectName(QStringLiteral("badBlocksButton"));
  m_badBlocksButton->setIcon(QIcon(QStringLiteral(":/icons/shield-check.svg")));
  m_badBlocksButton->setToolTip(tr("Check device for bad blocks"));
  m_badBlocksButton->setAutoRaise(true);
  m_badBlocksButton->setFixedSize(24, 24);

  m_internalButton = new QToolButton(this);
  m_internalButton->setObjectName(QStringLiteral("internalButton"));
  m_internalButton->setIcon(QIcon(QStringLiteral(":/icons/hard-drive.svg")));
  m_internalButton->setToolTip(tr("Show internal disks"));
  m_internalButton->setCheckable(true);
  m_internalButton->setAutoRaise(true);
  m_internalButton->setFixedSize(24, 24);

  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  layout->addWidget(m_caption);
  layout->addWidget(m_combo, 1);
  layout->addWidget(m_refreshButton);
  layout->addWidget(m_internalButton);
  layout->addWidget(m_badBlocksButton);

  connect(m_combo, &QComboBox::currentIndexChanged, this, [this](int) {
    Q_EMIT selectionChanged(hasSelection());
  });
  connect(m_refreshButton, &QToolButton::clicked, this, [this]() { Q_EMIT refreshRequested(); });
  connect(m_badBlocksButton, &QToolButton::clicked, this, [this]() {
    if (hasSelection()) {
      Q_EMIT badBlocksRequested(selectedDevice());
    }
  });
  connect(m_internalButton, &QToolButton::toggled, this, [this](bool checked) {
    Q_EMIT includeInternalToggled(checked);
  });

  rebuildCombo();
}

void DeviceSelector::setDevices(const QList<DeviceInfo> &devices)
{
  const QString previous = selectedDevice().path;

  m_devices = devices;
  m_mounts = MountInfo::read();
  rebuildCombo();

  if (m_combo->count() > 0) {
    const int index = m_combo->findData(previous);
    if (index >= 0) {
      m_combo->setCurrentIndex(index);
    } else {
      selectFirstWritable();
    }
  }

  Q_EMIT selectionChanged(hasSelection());
}

bool DeviceSelector::hasSelection() const
{
  //--- Данные элемента — это DeviceInfo, поэтому toString() здесь всегда пуст ---
  return m_combo->currentIndex() >= 0 && !selectedDevice().path.isEmpty();
}

bool DeviceSelector::isSelectionWritable() const
{
  return hasSelection() && !selectedAssessment().isForbidden();
}

DeviceInfo DeviceSelector::selectedDevice() const
{
  return m_combo->currentData().value<DeviceInfo>();
}

DeviceAssessment DeviceSelector::selectedAssessment() const
{
  if (!hasSelection()) {
    return {};
  }
  return SystemDiskFilter::assess(selectedDevice(), m_mounts);
}

void DeviceSelector::clearSelection()
{
  m_combo->setCurrentIndex(-1);
}

bool DeviceSelector::includeInternal() const
{
  return m_internalButton->isChecked();
}

void DeviceSelector::setIncludeInternal(bool on)
{
  QSignalBlocker blocker(m_internalButton);
  m_internalButton->setChecked(on);
}

void DeviceSelector::selectFirstWritable()
{
  //--- QComboBox показывает запрещённые позиции, но выбирать их в списке не даёт ---
  for (int i = 0; i < m_combo->count(); ++i) {
    const QModelIndex modelIndex = m_combo->model()->index(i, 0);
    if (m_combo->model()->flags(modelIndex) & Qt::ItemIsEnabled) {
      m_combo->setCurrentIndex(i);
      return;
    }
  }
  m_combo->setCurrentIndex(m_combo->count() > 0 ? 0 : -1);
}

void DeviceSelector::rebuildCombo()
{
  m_combo->blockSignals(true);
  m_combo->clear();

  auto *model = qobject_cast<QStandardItemModel *>(m_combo->model());

  int writable = 0;
  for (const DeviceInfo &device : m_devices) {
    const DeviceAssessment assessment = SystemDiskFilter::assess(device, m_mounts);
    const QString suffix = riskSuffix(assessment);
    const QString title = suffix.isEmpty()
                              ? QStringLiteral("%1  (%2)").arg(device.displayName(), formatSize(device.size))
                              : QStringLiteral("%1  (%2)  — %3")
                                    .arg(device.displayName(), formatSize(device.size), suffix);

    m_combo->addItem(title, QVariant::fromValue(device));
    const int index = m_combo->count() - 1;

    if (assessment.isForbidden()) {
      //--- Системный носитель остаётся в списке видимым, но выбрать его нельзя ---
      if (model != nullptr && model->item(index) != nullptr) {
        model->item(index)->setEnabled(false);
        model->item(index)->setToolTip(assessment.reason);
      }
    } else {
      ++writable;
    }
  }

  if (m_combo->count() == 0) {
    m_combo->addItem(tr("No available devices"), QString());
  } else if (writable == 0) {
    m_combo->addItem(tr("All found devices are forbidden for writing"), QString());
  }

  m_combo->blockSignals(false);
}

void DeviceSelector::retranslate()
{
  m_caption->setText(tr("Device:"));
  m_combo->setToolTip(tr("Device for writing image"));
  m_refreshButton->setToolTip(tr("Refresh list"));
  m_internalButton->setToolTip(tr("Show internal disks"));
  m_badBlocksButton->setToolTip(tr("Check device for bad blocks"));

  //--- Комбинацию пересобираем: её пункты переводимые ---
  const QString previous = m_combo->currentData().toString();
  rebuildCombo();

  const int index = m_combo->findData(previous);
  if (index >= 0) {
    m_combo->setCurrentIndex(index);
  } else {
    selectFirstWritable();
  }
}

} // namespace lufsus