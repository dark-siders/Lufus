#include "ui/LogDialog.h"

#include "core/ErrorLog.h"
#include "lufus/LufusVersion.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace lufus {

LogDialog::LogDialog(QWidget *parent)
    : QDialog(parent)
{
  setWindowTitle(tr("Log - %1").arg(QLatin1String(LUFUS_DISPLAY_NAME)));
  setObjectName(QStringLiteral("logDialog"));

  m_view = new QPlainTextEdit(this);
  m_view->setObjectName(QStringLiteral("logView"));
  m_view->setReadOnly(true);
  m_view->setLineWrapMode(QPlainTextEdit::NoWrap);
  m_view->setMinimumSize(760, 460);

  m_buttonBox = new QDialogButtonBox(this);
  m_copyButton = m_buttonBox->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
  m_saveButton = m_buttonBox->addButton(tr("Save..."), QDialogButtonBox::ActionRole);
  //--- Кнопка показывается только когда журнал действительно пишется в файл,
  //     а то открылся бы пустой каталог без единого лога ---
  if (ErrorLog::isEnabled()) {
    m_openFolderButton = m_buttonBox->addButton(tr("Open folder"), QDialogButtonBox::ActionRole);
    m_openFolderButton->setToolTip(ErrorLog::logFilePath());
  }
  m_buttonBox->addButton(QDialogButtonBox::Close);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(m_view);
  layout->addWidget(m_buttonBox);

  connect(m_buttonBox, &QDialogButtonBox::clicked, this, [this](QAbstractButton *button) {
    if (button == m_copyButton) {
      QApplication::clipboard()->setText(m_view->toPlainText());
      m_copyButton->setText(tr("Copied"));
      QTimer::singleShot(1500, this, [this]() { m_copyButton->setText(tr("Copy")); });
    } else if (button == m_saveButton) {
      const QString fileName = QFileDialog::getSaveFileName(
          this, tr("Save log"), QString(),
          tr("Text files (*.txt);;All files (*)"));
      if (fileName.isEmpty()) {
        return;
      }
      QString error;
      if (!saveToFile(fileName, &error)) {
        QMessageBox::warning(this, tr("Save failed"), error);
      }
    } else if (button == m_openFolderButton) {
      //--- Открывается каталог, а не файл: в нём может быть несколько суток
      //     журналов и аварийные дампы ---
      QDesktopServices::openUrl(QUrl::fromLocalFile(ErrorLog::logDirectory()));
    } else {
      accept();
    }
  });
}

void LogDialog::setText(const QString &text)
{
  m_view->setPlainText(text);
}

void LogDialog::appendLine(const QString &line)
{
  //--- Прокручиваем вниз только если пользователь и так внизу: не рвём
  //     чтение, если он листает журнал назад ---
  QScrollBar *scrollBar = m_view->verticalScrollBar();
  const bool atBottom = scrollBar->maximum() - scrollBar->value() < 4;
  m_view->appendPlainText(line);
  if (atBottom) {
    scrollBar->setValue(scrollBar->maximum());
  }
}

QString LogDialog::text() const
{
  return m_view->toPlainText();
}

bool LogDialog::saveToFile(const QString &fileName, QString *error) const
{
  return saveText(m_view->toPlainText(), fileName, error);
}

bool LogDialog::saveText(const QString &text, const QString &fileName, QString *error)
{
  QFile file(fileName);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (error) {
      *error = file.errorString();
    }
    return false;
  }
  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);
  stream << text;
  if (stream.status() != QTextStream::Ok) {
    if (error) {
      *error = file.errorString();
    }
    return false;
  }
  return true;
}

} // namespace lufus