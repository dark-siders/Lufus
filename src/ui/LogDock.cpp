#include "ui/LogDock.h"

#include "core/ErrorLog.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QToolButton>

namespace lufus {

namespace {

QString logLevelColor(LogLevel level)
{
  switch (level) {
  case LogLevel::Command:
    return QStringLiteral("#6a8759");
  case LogLevel::Success:
    return QStringLiteral("#3c8a3c");
  case LogLevel::Warning:
    return QStringLiteral("#b8860b");
  case LogLevel::Error:
    return QStringLiteral("#c0392b");
  case LogLevel::Info:
    break;
  }
  return QStringLiteral("#333333");
}

} // namespace

LogDock::LogDock(QWidget *parent)
    : QWidget(parent)
{
  m_toggleButton = new QToolButton(this);
  m_toggleButton->setObjectName(QStringLiteral("logToggle"));
  m_toggleButton->setIcon(QIcon(QStringLiteral(":/icons/arrow-down.svg")));
  m_toggleButton->setToolTip(tr("Show log"));
  m_toggleButton->setAutoRaise(true);
  m_toggleButton->setFixedSize(24, 24);
  m_toggleButton->setFocusPolicy(Qt::NoFocus);
  connect(m_toggleButton, &QToolButton::clicked, this, [this]() { setExpanded(!isExpanded()); });

  m_view = new QPlainTextEdit(this);
  m_view->setObjectName(QStringLiteral("logView"));
  m_view->setReadOnly(true);
  m_view->setUndoRedoEnabled(false);
  m_view->setLineWrapMode(QPlainTextEdit::NoWrap);
  m_view->setMaximumBlockCount(20000);

  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(m_view);

  setExpanded(false);
}

void LogDock::append(LogLevel level, const QString &message)
{
  //--- Панель — единственный funnel сообщений в окне, поэтому файловый журнал
  //     получает каждую строку отсюда. В тестах и до initialize() вызов
  //     ничего не делает: файл не создаётся там, где его никто не просил ---
  ErrorLog::write(level, message);

  const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
  const QString text =
      QStringLiteral("%1&nbsp;&nbsp;<span style=\"color:%2;\">%3</span>&nbsp;&nbsp;%4")
          .arg(stamp, logLevelColor(level), logLevelName(level), message.toHtmlEscaped());

  //--- Та же строка без HTML — окно полного журнала показывает её онлайн,
  //     пока открыто, вместо устаревшего снапшота при каждом открытии ---
  const QString plainLine = QStringLiteral("%1\u00A0\u00A0%2\u00A0\u00A0%3")
                                .arg(stamp, logLevelName(level), message);
  Q_EMIT lineAppended(plainLine);

  QScrollBar *scrollBar = m_view->verticalScrollBar();
  const bool atBottom = scrollBar->maximum() - scrollBar->value() < 4;
  m_view->appendHtml(text);
  if (atBottom) {
    scrollBar->setValue(scrollBar->maximum());
  }
}

void LogDock::appendCommand(const QString &command)
{
  append(LogLevel::Command, command);
}

void LogDock::clear()
{
  m_view->clear();
}

QString LogDock::plainText() const
{
  return m_view->toPlainText();
}

bool LogDock::isExpanded() const
{
  return m_view->isVisible();
}

QToolButton *LogDock::toggleButton() const
{
  return m_toggleButton;
}

void LogDock::setExpanded(bool expanded)
{
  m_view->setVisible(expanded);
  m_toggleButton->setIcon(QIcon(QString::fromLatin1(expanded ? ":/icons/arrow-up.svg"
                                                               : ":/icons/arrow-down.svg")));
  m_toggleButton->setToolTip(expanded ? tr("Hide log") : tr("Show log"));
  Q_EMIT expandedChanged(expanded);
}

void LogDock::retranslate()
{
  setExpanded(isExpanded());
}

} // namespace lufus