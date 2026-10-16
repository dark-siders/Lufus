//--- Диалог контрольных сумм образа: MD5, SHA-1 и SHA-256 и сверка с эталоном ---
#pragma once

#include "core/ImageChecksum.h"

#include <QDialog>
#include <QFutureWatcher>

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

namespace lufsus {

class ChecksumDialog : public QDialog {
  Q_OBJECT

public:
  explicit ChecksumDialog(const QString &imagePath, QWidget *parent = nullptr);
  ~ChecksumDialog() override;

public Q_SLOTS:
  void start();

private:
  void reportFinished();
  void updateMatch();

  QString m_imagePath;
  QLineEdit *m_md5 = nullptr;
  QLineEdit *m_sha1 = nullptr;
  QLineEdit *m_sha256 = nullptr;
  QLineEdit *m_expected = nullptr;
  QLabel *m_status = nullptr;
  QProgressBar *m_progress = nullptr;
  bool m_cancelled = false;
  ImageChecksum::Result m_result;
  QFutureWatcher<ImageChecksum::Result> *m_watcher = nullptr;
};

} // namespace lufsus
