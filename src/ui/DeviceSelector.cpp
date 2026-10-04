#include "ui/DeviceSelector.h"

#include "core/SystemDiskFilter.h"
#include "core/Types.h"

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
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

  m_menuButton = new QToolButton(this);
  m_menuButton->setObjectName(QStringLiteral("deviceMenuButton"));
  m_menuButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_menuButton->setToolTip(tr("Show all disks"));
  m_menuButton->setPopupMode(QToolButton::InstantPopup);
  m_menuButton->setAutoRaise(true);
  m_menuButton->setFixedSize(24, 24);

  m_badBlocksButton = new QToolButton(this);
  m_badBlocksButton->setObjectName(QStringLiteral("badBlocksButton"));
  m_badBlocksButton->setIcon(QIcon(QStringLiteral(":/icons/shield-check.svg")));
  m_badBlocksButton->setToolTip(tr("Check device for bad blocks"));
  m_badBlocksButton->setAutoRaise(true);
  m_badBlocksButton->setFixedSize(24, 24);

  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  layout->addWidget(m_caption);
  layout->addWidget(m_combo, 1);
  layout->addWidget(m_menuButton);
  layout->addWidget(m_badBlocksButton);

  connect(m_combo, &QComboBox::currentIndexChanged, this, [this](int) {
    Q_EMIT selectionChanged(hasSelection());
  });
  connect(m_badBlocksButton, &QToolButton::clicked, this, [this]() {
    if (hasSelection()) {
      Q_EMIT badBlocksRequested(selectedDevice());
    }
  });

  rebuildMenu();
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

  rebuildMenu();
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

void DeviceSelector::rebuildMenu()
{
  auto *menu = new QMenu(m_menuButton);
  menu->setToolTipsVisible(true);

  for (const DeviceInfo &device : m_devices) {
    const DeviceAssessment assessment = SystemDiskFilter::assess(device, m_mounts);
    const QString suffix = riskSuffix(assessment);
    const QString title = QStringLiteral("%1  —  %2")
                              .arg(device.displayName(), formatSize(device.size));

    QAction *action = menu->addAction(suffix.isEmpty() ? title
                                                        : QStringLiteral("%1  (%2)").arg(title, suffix));
    action->setEnabled(!assessment.isForbidden());
    action->setData(QVariant::fromValue(device));
    action->setToolTip(assessment.isForbidden()
                           ? tr("Writing to this device is forbidden: %1").arg(assessment.reason)
                           : tr("Write image to this device"));
    connect(action, &QAction::triggered, this, [this, device]() {
      const int index = m_combo->findData(QVariant::fromValue(device));
      if (index >= 0) {
        m_combo->setCurrentIndex(index);
      }
    });
  }

  menu->addSeparator();
  QAction *refresh = menu->addAction(tr("Refresh list"));
  connect(refresh, &QAction::triggered, this, [this]() { Q_EMIT refreshRequested(); });

  m_menuButton->setMenu(menu);
}


void DeviceSelector::retranslate()
{
  m_caption->setText(tr("Device:"));
  m_combo->setToolTip(tr("Device for writing image"));
  m_menuButton->setToolTip(tr("Show all disks"));
  m_badBlocksButton->setToolTip(tr("Check device for bad blocks"));

  //--- Комбинацию и меню пересобираем: их пункты переводимые ---
  const QString previous = m_combo->currentData().toString();
  rebuildCombo();

  const int index = m_combo->findData(previous);
  if (index >= 0) {
    m_combo->setCurrentIndex(index);
  } else {
    selectFirstWritable();
  }

  rebuildMenu();
}

} // namespace lufsus