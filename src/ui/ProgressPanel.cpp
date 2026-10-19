#include "ui/ProgressPanel.h"

#include "core/Types.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

namespace lufsus {

ProgressPanel::ProgressPanel(QWidget *parent)
    : QWidget(parent)
{
  m_progressBar = new QProgressBar(this);
  m_progressBar->setObjectName(QStringLiteral("writeProgress"));
  m_progressBar->setRange(0, 1000);
  m_progressBar->setValue(0);
  m_progressBar->setTextVisible(true);
  m_progressBar->setFormat(QStringLiteral("%p%"));
  m_progressBar->setMinimumHeight(22);

  m_speedLabel = new QLabel(this);
  m_speedLabel->setObjectName(QStringLiteral("speedLabel"));
  m_speedLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_speedLabel->setMinimumWidth(96);

  m_etaLabel = new QLabel(this);
  m_etaLabel->setObjectName(QStringLiteral("etaLabel"));
  m_etaLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_etaLabel->setMinimumWidth(96);

  m_detailLabel = new QLabel(this);
  m_detailLabel->setObjectName(QStringLiteral("detailLabel"));
  m_detailLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

  auto *metrics = new QHBoxLayout;
  metrics->setContentsMargins(0, 0, 0, 0);
  metrics->setSpacing(8);
  metrics->addWidget(m_speedLabel);
  metrics->addStretch(1);
  metrics->addWidget(m_etaLabel);

  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(2);
  layout->addWidget(m_progressBar);
  layout->addLayout(metrics);
  layout->addWidget(m_detailLabel);

  reset();
}

void ProgressPanel::reset()
{
  m_startedAt = 0;
  m_progressBar->setValue(0);
  m_speedLabel->clear();
  m_etaLabel->clear();
  m_detailLabel->clear();

  //--- Сбрасываем и запомненное состояние, иначе retranslate() воскресит
  //    старый прогресс после сброса ---
  m_hasProgress = false;
  m_finished = false;
  m_finishedMessage.clear();
  m_lastProgress = lufsus::Progress{};
}

void ProgressPanel::setIdle(const QString &text)
{
  reset();
  m_progressBar->setValue(0);
  m_idleText = text;
  m_detailLabel->setText(text);
}

void ProgressPanel::applyProgress(const lufsus::Progress &progress)
{
  m_lastProgress = progress;
  m_hasProgress = true;

  if (m_startedAt == 0) {
    m_startedAt = QDateTime::currentMSecsSinceEpoch();
  }

  //--- ISO присылает проценты (percent >= 0), DD — реальные байты. Раньше
  //    проценты подсовывались в done/total, и подпись показывала «50 B of 100 B» ---
  const bool hasPercent = progress.percent >= 0;
  if (hasPercent) {
    m_progressBar->setValue(qBound(0, progress.percent * 10, 1000));
  } else if (progress.bytesTotal > 0) {
    const double ratio = static_cast<double>(progress.bytesDone) / static_cast<double>(progress.bytesTotal);
    m_progressBar->setValue(qBound(0, static_cast<int>(ratio * 1000.0), 1000));
  }

  m_speedLabel->setText(progress.speedBytesPerSecond > 0
                            ? tr("Speed: %1").arg(formatSpeed(progress.speedBytesPerSecond))
                            : QString());

  if (!hasPercent) {
    updateEta(progress.bytesDone, progress.bytesTotal, progress.speedBytesPerSecond);
  } else {
    m_etaLabel->clear();
  }

  QString detail = writeStageName(progress.stage);
  if (!progress.message.isEmpty()) {
    detail += QStringLiteral(": ") + progress.message;
  }
  if (!hasPercent && progress.bytesTotal > 0) {
    detail += tr("  —  %1 of %2")
                  .arg(formatSize(progress.bytesDone), formatSize(progress.bytesTotal));
  }
  m_detailLabel->setText(detail);
}

void ProgressPanel::applyFinished(bool success, const QString &message)
{
  m_finished = true;
  m_finishedMessage = message;

  m_progressBar->setValue(success ? 1000 : m_progressBar->value());
  m_speedLabel->clear();
  m_etaLabel->clear();
  m_detailLabel->setText(message);
}

int ProgressPanel::percent() const
{
  return m_progressBar->value() / 10;
}

void ProgressPanel::updateEta(quint64 bytesDone, quint64 bytesTotal, quint64 speed)
{
  if (bytesTotal == 0 || speed == 0 || bytesDone >= bytesTotal) {
    m_etaLabel->clear();
    return;
  }
  const qint64 remaining = static_cast<qint64>((bytesTotal - bytesDone) / speed * 1000.0);
  m_etaLabel->setText(tr("ETA: %1").arg(formatDuration(remaining)));
}

void ProgressPanel::retranslate()
{
  // Перерисовываем строку состояния целиком: надписи внутри неё переводимые.
  if (m_finished) {
    m_detailLabel->setText(m_finishedMessage);
    return;
  }
  if (m_hasProgress) {
    const lufsus::Progress progress = m_lastProgress;
    m_hasProgress = false; // чтобы applyProgress не зациклился
    applyProgress(progress);
    m_hasProgress = true;
    return;
  }
  m_detailLabel->setText(m_idleText);
}

} // namespace lufsus