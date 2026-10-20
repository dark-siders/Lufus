//--- Окно с полным журналом операции ---
#pragma once

#include <QDialog>

class QPlainTextEdit;
class QDialogButtonBox;
class QPushButton;

namespace lufus {

class LogDialog : public QDialog {
  Q_OBJECT

public:
  explicit LogDialog(QWidget *parent = nullptr);

  void setText(const QString &text);
  QString text() const;

public Q_SLOTS:
  /// Дозапись новой строки журнала, пока окно открыто (онлайн-обновление)
  void appendLine(const QString &line);

  bool saveToFile(const QString &fileName, QString *error) const;

  /// Запись произвольного текста журнала в файл (UTF-8): используется и пунктом
  /// «Save log» в главном окне, когда диалог не открывается
  static bool saveText(const QString &text, const QString &fileName, QString *error);

private:
  QPlainTextEdit *m_view = nullptr;
  QPushButton *m_copyButton = nullptr;
  QPushButton *m_saveButton = nullptr;
  QPushButton *m_openFolderButton = nullptr;
  QDialogButtonBox *m_buttonBox = nullptr;
};

} // namespace lufus