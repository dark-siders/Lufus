#include "ui/ChecksumDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace lufsus {

ChecksumDialog::ChecksumDialog(const QString &imagePath, QWidget *parent)
    : QDialog(parent), m_imagePath(imagePath)
{
  setWindowTitle(tr("Checksums"));
  setObjectName(QStringLiteral("checksumDialog"));
  setMinimumWidth(560);

  auto *pathLabel = new QLabel(imagePath, this);
  pathLabel->setWordWrap(true);
  pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

  auto *hint = new QLabel(
      tr("Checksums are calculated locally and can be compared with the value published by the vendor."),
      this);
  hint->setWordWrap(true);

  m_progress = new QProgressBar(this);
  m_progress->setRange(0, 100);
  m_progress->setValue(0);

  m_status = new QLabel(tr("Calculating..."), this);

  auto *grid = new QGridLayout;
  grid->setHorizontalSpacing(8);
  grid->setVerticalSpacing(6);
  grid->setColumnStretch(1, 1);

  m_md5 = new QLineEdit(this);
  m_sha1 = new QLineEdit(this);
  m_sha256 = new QLineEdit(this);
  m_md5->setObjectName(QStringLiteral("checksumMd5"));
  m_sha1->setObjectName(QStringLiteral("checksumSha1"));
  m_sha256->setObjectName(QStringLiteral("checksumSha256"));
  m_md5->setReadOnly(true);
  m_sha1->setReadOnly(true);
  m_sha256->setReadOnly(true);

  const auto addRow = [this, grid](int row, const QString &name, QLineEdit *field, const QString &copyTip) {
    grid->addWidget(new QLabel(name, this), row, 0);
    grid->addWidget(field, row, 1);
    auto *copy = new QPushButton(tr("Copy"), this);
    copy->setToolTip(copyTip);
    connect(copy, &QPushButton::clicked, this, [field]() {
      QApplication::clipboard()->setText(field->text());
    });
    grid->addWidget(copy, row, 2);
  };

  addRow(0, QStringLiteral("MD5"), m_md5, tr("Copy MD5 to the clipboard"));
  addRow(1, QStringLiteral("SHA-1"), m_sha1, tr("Copy SHA-1 to clipboard"));
  addRow(2, QStringLiteral("SHA-256"), m_sha256, tr("Copy SHA-256 to clipboard"));

  m_expected = new QLineEdit(this);
  m_expected->setObjectName(QStringLiteral("checksumExpected"));
  m_expected->setPlaceholderText(tr("Paste a checksum to compare (optional)"));
  grid->addWidget(new QLabel(tr("Expected:"), this), 3, 0);
  grid->addWidget(m_expected, 3, 1, 1, 2);
  connect(m_expected, &QLineEdit::textChanged, this, &ChecksumDialog::updateMatch);

  auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
  connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::accept);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(pathLabel);
  layout->addWidget(hint);
  layout->addLayout(grid);
  layout->addWidget(m_progress);
  layout->addWidget(m_status);
  layout->addWidget(buttonBox);

  m_watcher = new QFutureWatcher<ImageChecksum::Result>(this);
  connect(m_watcher, &QFutureWatcherBase::finished, this, &ChecksumDialog::reportFinished);

  start();
}

ChecksumDialog::~ChecksumDialog()
{
  if (m_watcher != nullptr && !m_watcher->isFinished()) {
    m_cancelled = true;
    m_watcher->waitForFinished();
  }
}

void ChecksumDialog::start()
{
  m_cancelled = false;
  m_progress->setValue(0);
  m_status->setText(tr("Calculating..."));

  //--- Чтение идёт в отдельном потоке, диалог остаётся отзывчивым ---
  m_watcher->setFuture(QtConcurrent::run([this]() {
    return ImageChecksum::compute(
        m_imagePath,
        [this](quint64 done, quint64 total) {
          QMetaObject::invokeMethod(
              this,
              [this, done, total]() {
                if (total == 0) {
                  return;
                }
                m_progress->setValue(int(done * 100 / total));
              },
              Qt::QueuedConnection);
        },
        [this]() { return m_cancelled; });
  }));
}

void ChecksumDialog::reportFinished()
{
  if (!m_watcher->isFinished()) {
    return;
  }

  m_result = m_watcher->result();
  if (m_result.cancelled) {
    m_status->setText(tr("Cancelled"));
    return;
  }
  if (!m_result.ok) {
    m_status->setText(tr("Error: %1").arg(m_result.error));
    return;
  }

  m_md5->setText(QString::fromLatin1(m_result.md5));
  m_sha1->setText(QString::fromLatin1(m_result.sha1));
  m_sha256->setText(QString::fromLatin1(m_result.sha256));
  m_progress->setValue(100);
  updateMatch();
}

void ChecksumDialog::updateMatch()
{
  if (!m_result.ok) {
    return;
  }

  const QString expected = m_expected->text().trimmed();
  if (expected.isEmpty()) {
    m_status->setText(tr("Checksums calculated"));
    return;
  }

  ChecksumAlgorithm algorithm = ChecksumAlgorithm::Md5;
  if (!ImageChecksum::algorithmForHexLength(expected.size(), &algorithm)) {
    m_status->setText(tr("Unknown checksum length: expected 32, 40 or 64 hex characters"));
    return;
  }

  const QString actual = QString::fromLatin1(ImageChecksum::digest(m_result, algorithm));
  const QString name = ImageChecksum::algorithmName(algorithm);
  if (actual.compare(expected, Qt::CaseInsensitive) == 0) {
    m_status->setText(tr("%1 matches").arg(name));
  } else {
    m_status->setText(tr("%1 does not match").arg(name));
  }
}

} // namespace lufsus
