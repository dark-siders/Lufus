//--- Окно с полным журналом операции ---
#pragma once

#include <QDialog>

class QPlainTextEdit;
class QDialogButtonBox;
class QPushButton;

namespace lufsus {

class LogDialog : public QDialog {
  Q_OBJECT

public:
  explicit LogDialog(QWidget *parent = nullptr);

  void setText(const QString &text);
  QString text() const;

  bool saveToFile(const QString &fileName, QString *error) const;

private:
  QPlainTextEdit *m_view = nullptr;
  QPushButton *m_copyButton = nullptr;
  QPushButton *m_saveButton = nullptr;
  QPushButton *m_openFolderButton = nullptr;
  QDialogButtonBox *m_buttonBox = nullptr;
};

} // namespace lufsus