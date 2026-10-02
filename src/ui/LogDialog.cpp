#include "ui/LogDialog.h"

#include "lufsus/LufusVersion.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

namespace lufsus {

LogDialog::LogDialog(QWidget *parent)
    : QDialog(parent)
{
  setWindowTitle(tr("Журнал — %1").arg(QLatin1String(LUFUS_DISPLAY_NAME)));
  setObjectName(QStringLiteral("logDialog"));

  m_view = new QPlainTextEdit(this);
  m_view->setObjectName(QStringLiteral("logView"));
  m_view->setReadOnly(true);
  m_view->setLineWrapMode(QPlainTextEdit::NoWrap);
  m_view->setMinimumSize(760, 460);

  m_buttonBox = new QDialogButtonBox(this);
  m_copyButton = m_buttonBox->addButton(tr("Копировать"), QDialogButtonBox::ActionRole);
  m_saveButton = m_buttonBox->addButton(tr("Сохранить…"), QDialogButtonBox::ActionRole);
  m_buttonBox->addButton(QDialogButtonBox::Close);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(m_view);
  layout->addWidget(m_buttonBox);

  connect(m_buttonBox, &QDialogButtonBox::clicked, this, [this](QAbstractButton *button) {
    if (button == m_copyButton) {
      QApplication::clipboard()->setText(m_view->toPlainText());
      m_copyButton->setText(tr("Скопировано"));
      QTimer::singleShot(1500, this, [this]() { m_copyButton->setText(tr("Копировать")); });
    } else if (button == m_saveButton) {
      const QString fileName = QFileDialog::getSaveFileName(
          this, tr("Сохранить журнал"), QString(),
          tr("Текстовые файлы (*.txt);;Все файлы (*)"));
      if (fileName.isEmpty()) {
        return;
      }
      QString error;
      if (!saveToFile(fileName, &error)) {
        QMessageBox::warning(this, tr("Сохранение не удалось"), error);
      }
    } else {
      accept();
    }
  });
}

void LogDialog::setText(const QString &text)
{
  m_view->setPlainText(text);
}

QString LogDialog::text() const
{
  return m_view->toPlainText();
}

bool LogDialog::saveToFile(const QString &fileName, QString *error) const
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
  stream << m_view->toPlainText();
  return true;
}

} // namespace lufsus