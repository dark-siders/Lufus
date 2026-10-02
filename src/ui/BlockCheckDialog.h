//--- Диалог проверки носителя на битые блоки ---
#pragma once

#include "core/BlockChecker.h"

#include <QDialog>
#include <QFutureWatcher>
#include <QVector>

class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;

namespace lufsus {

/// Сетка блоков носителя: зелёный — блок прочитан, красный — ошибка чтения
class BlockMapWidget : public QWidget {
  Q_OBJECT

public:
  explicit BlockMapWidget(QWidget *parent = nullptr);

  void reset(int columns, int rows);
  void markOk(int cell);
  void markBad(int cell);
  void applyResult(const QVector<bool> &cellBad);
  int badCellCount() const;

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  int m_columns = 32;
  int m_rows = 16;
  QVector<bool> m_bad;
  QVector<bool> m_checked;
};

class BlockCheckDialog : public QDialog {
  Q_OBJECT

public:
  explicit BlockCheckDialog(QWidget *parent = nullptr);
  ~BlockCheckDialog() override;

  QString devicePath() const;
  void setDevicePath(const QString &path);
  bool isNonDestructive() const;

public Q_SLOTS:
  void start();
  void stop();

Q_SIGNALS:
  void progressChanged(int percent);
  void logMessage(const QString &text);

private:
  void reportFinished();

  QLabel *m_deviceLabel = nullptr;
  QCheckBox *m_modeCheck = nullptr;
  BlockMapWidget *m_map = nullptr;
  QProgressBar *m_progress = nullptr;
  QLabel *m_summary = nullptr;
  QPushButton *m_startButton = nullptr;
  QPushButton *m_closeButton = nullptr;
  QPushButton *m_stopButton = nullptr;
  QLabel *m_speedLabel = nullptr;
  QFutureWatcher<BlockChecker::Result> *m_watcher = nullptr;

  QString m_devicePath;
  bool m_running = false;
  bool m_cancelled = false;
};

} // namespace lufsus