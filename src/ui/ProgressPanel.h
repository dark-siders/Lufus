//--- Панель «Status»: прогресс-бар, скорость, оставшееся время, строка состояния ---
#pragma once

#include "core/Progress.h"

#include <QWidget>

class QLabel;
class QProgressBar;

namespace lufus {

class ProgressPanel : public QWidget {
  Q_OBJECT

public:
  explicit ProgressPanel(QWidget *parent = nullptr);

  void reset();
  void setIdle(const QString &text);

  void applyProgress(const lufus::Progress &progress);
  void applyFinished(bool success, const QString &message);

  int percent() const;

  /// Обновить подписи после смены языка интерфейса
  void retranslate();

private:
  void updateEta(quint64 bytesDone, quint64 bytesTotal, quint64 speed);

  QProgressBar *m_progressBar = nullptr;
  QLabel *m_speedLabel = nullptr;
  QLabel *m_etaLabel = nullptr;
  QLabel *m_detailLabel = nullptr;

  qint64 m_startedAt = 0;
  /// Последняя строка состояния: нужна, чтобы перерисовать её при смене языка
  QString m_idleText;
  lufus::Progress m_lastProgress;
  bool m_hasProgress = false;
  bool m_finished = false;
  QString m_finishedMessage;

  //--- Скорость считаем сами по приросту байтов: воркер шлёт speed=0.
  //    Нужна для ETA этапов с байтовым ходом (полное форматирование). ---
  quint64 m_lastBytesDone = 0;
  qint64 m_lastBytesAt = 0;
  quint64 m_measuredSpeed = 0;
};

} // namespace lufus