//--- Панель журнала: вид с прокруткой и кнопка раскрытия для нижней строки окна ---
#pragma once

#include "core/Progress.h"

#include <QWidget>

class QPlainTextEdit;
class QToolButton;

namespace lufsus {

class LogDock : public QWidget {
  Q_OBJECT

public:
  explicit LogDock(QWidget *parent = nullptr);

  void append(LogLevel level, const QString &message);
  void appendCommand(const QString &command);
  void clear();
  QString plainText() const;

  bool isExpanded() const;

  /// Обновить подписи после смены языка интерфейса
  void retranslate();
  QToolButton *toggleButton() const;

public Q_SLOTS:
  void setExpanded(bool expanded);

Q_SIGNALS:
  void expandedChanged(bool expanded);

private:
  QToolButton *m_toggleButton = nullptr;
  QPlainTextEdit *m_view = nullptr;
};

} // namespace lufsus