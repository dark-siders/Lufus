#include "ui/PersistencePanel.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lufsus {

namespace {
constexpr quint64 kMiB = 1024ull * 1024ull;
}

PersistencePanel::PersistencePanel(QWidget *parent)
    : QWidget(parent)
{
  m_check = new QCheckBox(tr("Persistent partition"), this);
  m_check->setObjectName(QStringLiteral("persistenceCheck"));

  m_sizeCaption = new QLabel(tr("Persistent size (MB):"), this);

  m_size = new QSpinBox(this);
  m_size->setObjectName(QStringLiteral("persistenceSize"));
  m_size->setRange(1, 4032);
  m_size->setValue(1024);
  m_size->setSingleStep(256);

  auto *row = new QHBoxLayout;
  row->setContentsMargins(0, 0, 0, 0);
  row->setSpacing(8);
  row->addWidget(m_check);
  row->addWidget(m_sizeCaption);
  row->addWidget(m_size);
  row->addStretch(1);

  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addLayout(row);

  connect(m_check, &QCheckBox::toggled, this, [this]() {
    updateEnabledState();
    Q_EMIT optionsChanged();
  });
  connect(m_size, &QSpinBox::valueChanged, this, &PersistencePanel::optionsChanged);

  updateEnabledState();
}

void PersistencePanel::setActive(bool active)
{
  m_active = active;
  updateEnabledState();
}

void PersistencePanel::setSupport(bool supported, const QString &reason)
{
  m_supported = supported;
  m_reason = reason;
  m_check->setToolTip(reason.isEmpty() ? tr("Keep changes between sessions (Ubuntu, Debian, Linux Mint)")
                                       : reason);
  if (!supported) {
    m_check->setChecked(false);
  }
  updateEnabledState();
}

void PersistencePanel::setMaxBytes(quint64 bytes)
{
  const int maxMiB = int(qBound<quint64>(1, bytes / kMiB, 4032));
  m_size->setMaximum(maxMiB);
  if (m_size->value() > maxMiB) {
    m_size->setValue(maxMiB);
  }
}

void PersistencePanel::setValues(bool enabled, quint64 bytes)
{
  if (bytes > 0) {
    const int miB = int(qBound<quint64>(1, (bytes + kMiB - 1) / kMiB, quint64(m_size->maximum())));
    m_size->setValue(miB);
  }
  m_check->setChecked(enabled);
}

bool PersistencePanel::enabled() const
{
  return m_active && m_supported && m_check->isChecked();
}

quint64 PersistencePanel::bytes() const
{
  return enabled() ? quint64(m_size->value()) * kMiB : 0;
}

void PersistencePanel::updateEnabledState()
{
  const bool usable = m_active && m_supported;
  m_check->setEnabled(usable);
  m_sizeCaption->setEnabled(usable && m_check->isChecked());
  m_size->setEnabled(usable && m_check->isChecked());
}

void PersistencePanel::retranslate()
{
  m_check->setText(tr("Persistent partition"));
  m_sizeCaption->setText(tr("Persistent size (MB):"));
  m_check->setToolTip(m_supported
                          ? tr("Keep changes between sessions (Ubuntu, Debian, Linux Mint)")
                          : m_reason);
}

} // namespace lufsus
