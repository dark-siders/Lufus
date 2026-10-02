#include "ui/BlockCheckDialog.h"

#include "core/Types.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPaintEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace lufsus {

//--- Сетка блоков ---

BlockMapWidget::BlockMapWidget(QWidget *parent)
    : QWidget(parent)
{
  setObjectName(QStringLiteral("blockMap"));
  setMinimumHeight(120);
  reset(32, 16);
}

void BlockMapWidget::reset(int columns, int rows)
{
  m_columns = qMax(1, columns);
  m_rows = qMax(1, rows);
  const int cells = m_columns * m_rows;
  m_bad.assign(cells, false);
  m_checked.assign(cells, false);
  update();
}

void BlockMapWidget::markOk(int cell)
{
  if (cell < 0 || cell >= m_checked.size()) {
    return;
  }
  m_checked[cell] = true;
  update();
}

void BlockMapWidget::markBad(int cell)
{
  if (cell < 0 || cell >= m_bad.size()) {
    return;
  }
  m_checked[cell] = true;
  m_bad[cell] = true;
  update();
}

void BlockMapWidget::applyResult(const QVector<bool> &cellBad)
{
  for (int i = 0; i < cellBad.size() && i < m_checked.size(); ++i) {
    m_checked[i] = true;
    m_bad[i] = cellBad.at(i);
  }
  update();
}

int BlockMapWidget::badCellCount() const
{
  int count = 0;
  for (bool bad : m_bad) {
    count += bad ? 1 : 0;
  }
  return count;
}

void BlockMapWidget::paintEvent(QPaintEvent *event)
{
  Q_UNUSED(event);
  QPainter painter(this);
  painter.fillRect(rect(), palette().base());

  const double gap = 1.0;
  const double cellWidth = rect().width() / m_columns;
  const double cellHeight = rect().height() / m_rows;

  const QColor okColor(76, 175, 80);
  const QColor badColor(211, 47, 47);
  const QColor idleColor(214, 214, 214);

  painter.setPen(Qt::NoPen);
  for (int row = 0; row < m_rows; ++row) {
    for (int column = 0; column < m_columns; ++column) {
      const int cell = row * m_columns + column;
      const QRectF cellRect(column * cellWidth + gap, row * cellHeight + gap,
                            qMax(1.0, cellWidth - 2 * gap), qMax(1.0, cellHeight - 2 * gap));
      if (!m_checked.value(cell)) {
        painter.fillRect(cellRect, idleColor);
      } else {
        painter.fillRect(cellRect, m_bad.value(cell) ? badColor : okColor);
      }
    }
  }
}

//--- Диалог ---

BlockCheckDialog::BlockCheckDialog(QWidget *parent)
    : QDialog(parent)
{
  setWindowTitle(tr("Проверка носителя на битые блоки"));
  setObjectName(QStringLiteral("blockCheckDialog"));

  m_deviceLabel = new QLabel(tr("Устройство: —"), this);
  m_deviceLabel->setObjectName(QStringLiteral("blockCheckDevice"));

  m_modeCheck = new QCheckBox(tr("Неразрушающий режим (только чтение)"), this);
  m_modeCheck->setToolTip(tr("Без этой галочки блоки перезаписываются образцом — "
                             "проверка полностью стирает содержимое носителя"));
  //--- По умолчанию проверка только читает носитель: полная проверка стирает данные ---
  m_modeCheck->setChecked(true);

  m_map = new BlockMapWidget(this);

  m_progress = new QProgressBar(this);
  m_progress->setRange(0, 100);
  m_progress->setValue(0);

  m_summary = new QLabel(tr("Готов к проверке"), this);

  m_speedLabel = new QLabel(this);

  auto *buttonBox = new QDialogButtonBox(this);
  m_startButton = buttonBox->addButton(tr("Проверить"), QDialogButtonBox::ActionRole);
  m_stopButton = buttonBox->addButton(tr("Остановить"), QDialogButtonBox::ActionRole);
  m_closeButton = buttonBox->addButton(QDialogButtonBox::Close);
  m_stopButton->setEnabled(false);

  auto *buttonsRow = new QHBoxLayout;
  buttonsRow->addWidget(m_startButton);
  buttonsRow->addWidget(m_stopButton);
  buttonsRow->addStretch(1);
  buttonsRow->addWidget(m_closeButton);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(m_deviceLabel);
  layout->addWidget(m_map, 1);
  layout->addWidget(m_progress);
  layout->addWidget(m_speedLabel);
  layout->addWidget(m_summary);
  layout->addWidget(m_modeCheck);
  layout->addLayout(buttonsRow);

  m_watcher = new QFutureWatcher<BlockChecker::Result>(this);
  connect(m_watcher, &QFutureWatcherBase::finished, this, &BlockCheckDialog::reportFinished);

  connect(m_startButton, &QToolButton::clicked, this, &BlockCheckDialog::start);
  connect(m_stopButton, &QToolButton::clicked, this, &BlockCheckDialog::stop);
  connect(m_closeButton, &QToolButton::clicked, this, &QDialog::accept);
  connect(this, &QDialog::finished, this, [this]() {
    if (m_running) {
      m_cancelled = true;
      m_watcher->waitForFinished();
    }
  });

  setMinimumWidth(520);
}

BlockCheckDialog::~BlockCheckDialog()
{
  //--- Проверка идёт в фоновом потоке и берёт this: окно обязано дождаться её ---
  if (m_watcher != nullptr && !m_watcher->isFinished()) {
    m_cancelled = true;
    m_watcher->waitForFinished();
  }
}

QString BlockCheckDialog::devicePath() const
{
  return m_devicePath;
}

void BlockCheckDialog::setDevicePath(const QString &path)
{
  m_devicePath = path;
  m_deviceLabel->setText(tr("Устройство: %1").arg(path.isEmpty() ? tr("—") : path));
}

bool BlockCheckDialog::isNonDestructive() const
{
  return m_modeCheck->isChecked();
}

void BlockCheckDialog::start()
{
  if (m_running) {
    return;
  }
  if (m_devicePath.isEmpty()) {
    m_summary->setText(tr("Устройство не выбрано"));
    return;
  }

  m_running = true;
  m_cancelled = false;
  m_startButton->setEnabled(false);
  m_stopButton->setEnabled(true);
  m_progress->setValue(0);
  m_speedLabel->clear();
  m_map->reset(32, 16);

  BlockChecker::Options options;
  options.devicePath = m_devicePath;
  options.destructive = !m_modeCheck->isChecked();
  options.columns = 32;
  options.rows = 16;

  m_summary->setText(options.destructive
                         ? tr("Идёт разрушающая проверка: носитель будет перезаписан")
                         : tr("Идёт проверка только на чтение"));
  Q_EMIT logMessage(m_summary->text());

  //--- Чтение идёт в отдельном потоке, окно остаётся отзывчивым ---
  m_watcher->setFuture(QtConcurrent::run([options, this]() {
    return BlockChecker::run(
        options,
        [this](quint64 checked, quint64 total, quint64) {
          QMetaObject::invokeMethod(
              this,
              [this, checked, total]() {
                if (total == 0) {
                  return;
                }
                m_progress->setValue(int(checked * 100 / total));
              },
              Qt::QueuedConnection);
        },
        [this]() { return m_cancelled; });
  }));
}

void BlockCheckDialog::stop()
{
  if (!m_running) {
    return;
  }
  m_cancelled = true;
  m_stopButton->setEnabled(false);
  m_summary->setText(tr("Останавливаю…"));
}

void BlockCheckDialog::reportFinished()
{
  if (!m_watcher->isFinished()) {
    return;
  }

  const BlockChecker::Result result = m_watcher->result();
  m_running = false;
  m_startButton->setEnabled(true);
  m_stopButton->setEnabled(false);

  if (!result.error.isEmpty()) {
    m_summary->setText(tr("Проверка не выполнена: %1").arg(result.error));
    Q_EMIT logMessage(m_summary->text());
    Q_EMIT progressChanged(m_progress->value());
    return;
  }

  m_map->applyResult(result.cellBad);

  if (result.blocksBad == 0) {
    m_summary->setText(tr("Битых блоков не найдено: проверено блоков %1")
                           .arg(result.blocksChecked));
    Q_EMIT logMessage(tr("Проверка %1: битых блоков не найдено, проверено блоков %2")
                          .arg(m_devicePath)
                          .arg(result.blocksChecked));
  } else {
    const quint64 firstOffset = result.badBlocks.first() * result.blockSize;
    m_summary->setText(tr("Битые блоки: %1 из %2, первый на смещении %3")
                           .arg(result.blocksBad)
                           .arg(result.blocksChecked)
                           .arg(formatSize(firstOffset)));
    Q_EMIT logMessage(tr("Проверка %1: битых блоков %2, первый со смещения %3 байт")
                          .arg(m_devicePath)
                          .arg(result.blocksBad)
                          .arg(firstOffset));
  }

  m_speedLabel->setText(tr("Скорость чтения: %1").arg(formatSpeed(result.bytesPerSecond)));
  Q_EMIT progressChanged(m_progress->value());
}

} // namespace lufsus