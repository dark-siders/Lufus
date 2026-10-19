#include "ui/DownloadDialog.h"

#include "core/Types.h"
#include "core/download/FileDownloader.h"
#include "core/download/QNetworkHttpClient.h"
#include "core/download/WindowsIsoService.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace lufsus {

DownloadDialog::DownloadDialog(QWidget* parent)
    : QDialog(parent)
{
  setWindowTitle(tr("Download Windows image"));
  setModal(true);
  setMinimumWidth(460);

  buildUi();

  auto* client = new QNetworkHttpClient(this);
  m_service = new WindowsIsoService(client, this);
  m_downloader = new FileDownloader(this);

  connect(m_productCombo, &QComboBox::currentIndexChanged, this, &DownloadDialog::onProductChanged);
  connect(m_releaseCombo, &QComboBox::currentIndexChanged, this, &DownloadDialog::onReleaseChanged);
  connect(m_editionCombo, &QComboBox::currentIndexChanged, this, &DownloadDialog::onEditionChanged);
  connect(m_languageCombo, &QComboBox::currentIndexChanged, this, &DownloadDialog::onLanguageChanged);
  connect(m_archCombo, &QComboBox::currentIndexChanged, this, &DownloadDialog::updateControls);
  connect(m_service, &WindowsIsoService::languagesReady, this,
          [this](const QList<WindowsLanguage>& languages, int suggested) {
            m_lastLanguages = languages;
            m_populating = true;
            m_languageCombo->clear();
            for (const WindowsLanguage& lang : languages) {
              m_languageCombo->addItem(lang.displayName);
            }
            if (suggested >= 0 && suggested < m_languageCombo->count()) {
              m_languageCombo->setCurrentIndex(suggested);
            }
            m_populating = false;
            setBusy(false);
            onLanguageChanged();
          });
  connect(m_service, &WindowsIsoService::linksReady, this,
          [this](const QList<DownloadLink>& links, int suggested) {
            m_links = links;
            m_populating = true;
            m_archCombo->clear();
            for (const DownloadLink& link : links) {
              m_archCombo->addItem(link.arch.isEmpty() ? tr("Default") : link.arch);
            }
            if (suggested >= 0 && suggested < m_archCombo->count()) {
              m_archCombo->setCurrentIndex(suggested);
            }
            m_populating = false;
            setBusy(false);
          });
  connect(m_service, &WindowsIsoService::failed, this, [this](const QString& error) {
    m_populating = false;
    setBusy(false);
    m_status->setText(error);
    QMessageBox::warning(this, tr("Download error"), error);
  });
  connect(m_downloader, &FileDownloader::progress, this, [this](qint64 received, qint64 total) {
    if (total > 0) {
      //--- Безопасно для образов >2 ГиБ: диапазон в промилле, а не в байтах ---
      m_progress->setRange(0, 1000);
      m_progress->setValue(int((received * 1000) / total));
      m_status->setText(tr("Downloading %1 of %2").arg(formatSize(quint64(received)),
                                                       formatSize(quint64(total))));
    } else {
      m_status->setText(tr("Downloading %1").arg(formatSize(quint64(received))));
    }
  });
  connect(m_downloader, &FileDownloader::finished, this, [this](const QString& path) {
    m_downloadedPath = path;
    m_downloading = false;
    verifyChecksum();
  });
  connect(m_downloader, &FileDownloader::failed, this, [this](const QString& error) {
    m_downloading = false;
    m_progress->setVisible(false);
    m_status->setText(error);
    QMessageBox::warning(this, tr("Download error"), error);
    updateControls();
  });
  connect(m_downloader, &FileDownloader::cancelled, this, [this]() {
    m_downloading = false;
    m_progress->setVisible(false);
    m_status->setText(tr("Download cancelled"));
    updateControls();
  });

  //--- Список версий запускает всю цепочку (релиз -> издание -> языки) ---
  populateProducts();
}

DownloadDialog::~DownloadDialog()
{
  if (m_downloader && m_downloader->isActive()) {
    m_downloader->cancel();
  }
  if (m_hashWatcher) {
    m_cancelVerify = true;
    m_hashWatcher->waitForFinished();
  }
}

void DownloadDialog::buildUi()
{
  auto* layout = new QVBoxLayout(this);

  auto* form = new QFormLayout;
  m_productCombo = new QComboBox(this);
  m_releaseCombo = new QComboBox(this);
  m_editionCombo = new QComboBox(this);
  m_languageCombo = new QComboBox(this);
  m_archCombo = new QComboBox(this);
  form->addRow(tr("Version:"), m_productCombo);
  form->addRow(tr("Release:"), m_releaseCombo);
  form->addRow(tr("Edition:"), m_editionCombo);
  form->addRow(tr("Language:"), m_languageCombo);
  form->addRow(tr("Architecture:"), m_archCombo);
  layout->addLayout(form);

  m_status = new QLabel(this);
  m_status->setWordWrap(true);
  //--- URL источника длинный: даём копировать мышью для ручной сверки ---
  m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_status->setText(tr("Select a version, release, edition, language and architecture"));
  layout->addWidget(m_status);

  m_progress = new QProgressBar(this);
  m_progress->setVisible(false);
  layout->addWidget(m_progress);

  m_buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  m_downloadButton = m_buttons->button(QDialogButtonBox::Ok);
  m_downloadButton->setText(tr("Download"));
  m_buttons->button(QDialogButtonBox::Cancel)->setText(tr("Close"));
  layout->addWidget(m_buttons);

  connect(m_downloadButton, &QPushButton::clicked, this, &DownloadDialog::onDownloadClicked);
  connect(m_buttons, &QDialogButtonBox::rejected, this, &DownloadDialog::onRejected);
}

void DownloadDialog::populateProducts()
{
  m_products = WindowsIsoCatalog::products();
  m_populating = true;
  m_productCombo->clear();
  for (const CatalogProduct& product : m_products) {
    m_productCombo->addItem(product.name);
  }
  m_productCombo->setCurrentIndex(0);
  m_populating = false;
  onProductChanged();
}

const CatalogProduct* DownloadDialog::currentProduct() const
{
  const int index = m_productCombo->currentIndex();
  if (index < 0 || index >= m_products.size()) {
    return nullptr;
  }
  return &m_products.at(index);
}

const CatalogRelease* DownloadDialog::currentRelease() const
{
  const CatalogProduct* product = currentProduct();
  if (!product) {
    return nullptr;
  }
  const int index = m_releaseCombo->currentIndex();
  if (index < 0 || index >= product->releases.size()) {
    return nullptr;
  }
  return &product->releases.at(index);
}

const CatalogEdition* DownloadDialog::currentEdition() const
{
  const CatalogRelease* release = currentRelease();
  if (!release) {
    return nullptr;
  }
  const int index = m_editionCombo->currentIndex();
  if (index < 0 || index >= release->editions.size()) {
    return nullptr;
  }
  return &release->editions.at(index);
}

void DownloadDialog::onProductChanged()
{
  if (m_populating) {
    return;
  }
  const CatalogProduct* product = currentProduct();
  m_populating = true;
  m_releaseCombo->clear();
  m_editionCombo->clear();
  m_languageCombo->clear();
  m_archCombo->clear();
  m_links.clear();
  if (product) {
    for (const CatalogRelease& release : product->releases) {
      m_releaseCombo->addItem(release.name);
    }
    m_releaseCombo->setCurrentIndex(product->releases.isEmpty() ? -1 : 0);
  }
  m_populating = false;
  onReleaseChanged();
}

void DownloadDialog::onReleaseChanged()
{
  if (m_populating) {
    return;
  }
  const CatalogRelease* release = currentRelease();
  m_populating = true;
  m_editionCombo->clear();
  m_languageCombo->clear();
  m_archCombo->clear();
  m_links.clear();
  if (release) {
    for (const CatalogEdition& edition : release->editions) {
      m_editionCombo->addItem(edition.name);
    }
    m_editionCombo->setCurrentIndex(release->editions.isEmpty() ? -1 : 0);
  }
  m_populating = false;
  onEditionChanged();
}

void DownloadDialog::onEditionChanged()
{
  if (m_populating) {
    return;
  }
  m_languageCombo->clear();
  m_archCombo->clear();
  m_links.clear();

  const CatalogProduct* product = currentProduct();
  const CatalogRelease* release = currentRelease();
  const CatalogEdition* edition = currentEdition();
  if (!product || !release || !edition) {
    updateControls();
    return;
  }

  setBusy(true, tr("Retrieving languages..."));
  m_service->requestLanguages(*product, *release, *edition);
}

void DownloadDialog::onLanguageChanged()
{
  if (m_populating) {
    return;
  }
  m_archCombo->clear();
  m_links.clear();

  const CatalogProduct* product = currentProduct();
  const CatalogRelease* release = currentRelease();
  const CatalogEdition* edition = currentEdition();
  const int langIndex = m_languageCombo->currentIndex();
  if (!product || !release || !edition || langIndex < 0 ||
      langIndex >= m_lastLanguages.size()) {
    updateControls();
    return;
  }

  setBusy(true, tr("Retrieving download links..."));
  m_service->requestLinks(*product, *release, *edition, m_lastLanguages.at(langIndex));
}

void DownloadDialog::updateControls()
{
  const bool idle = !m_busy && !m_downloading && !m_verifying;
  m_productCombo->setEnabled(idle);
  m_releaseCombo->setEnabled(idle && m_releaseCombo->count() > 0);
  m_editionCombo->setEnabled(idle && m_editionCombo->count() > 0);
  m_languageCombo->setEnabled(idle && m_languageCombo->count() > 0);
  m_archCombo->setEnabled(idle && m_archCombo->count() > 0);
  if (m_downloadButton) {
    m_downloadButton->setEnabled(idle && m_archCombo->count() > 0 &&
                                 m_archCombo->currentIndex() >= 0);
  }
}

void DownloadDialog::setBusy(bool busy, const QString& message)
{
  m_busy = busy;
  if (!message.isEmpty()) {
    m_status->setText(message);
  }
  updateControls();
}

void DownloadDialog::onDownloadClicked()
{
  const int index = m_archCombo->currentIndex();
  if (index < 0 || index >= m_links.size()) {
    return;
  }
  const DownloadLink link = m_links.at(index);

  QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  if (dir.isEmpty()) {
    dir = QDir::homePath();
  }
  const QString suggested = QDir(dir).filePath(windows_iso::fileNameFromUrl(QUrl(link.url)));
  const QString path = QFileDialog::getSaveFileName(
      this, tr("Save image as"), suggested, tr("Disk images (*.iso);;All files (*)"));
  if (path.isEmpty()) {
    return;
  }

  m_downloading = true;
  m_progress->setVisible(true);
  m_progress->setRange(0, 0);
  m_status->setText(tr("Starting download..."));
  updateControls();
  m_downloader->start(QUrl(link.url), path);
}

void DownloadDialog::verifyChecksum()
{
  m_verifying = true;
  m_cancelVerify = false;
  m_progress->setVisible(true);
  m_progress->setRange(0, 0);
  m_status->setText(tr("Verifying download (SHA-256)..."));
  updateControls();

  m_hashWatcher = new QFutureWatcher<ImageChecksum::Result>(this);
  connect(m_hashWatcher, &QFutureWatcherBase::finished, this, [this]() {
    const ImageChecksum::Result result = m_hashWatcher->result();
    m_hashWatcher->deleteLater();
    m_hashWatcher = nullptr;
    m_verifying = false;
    m_progress->setVisible(false);
    updateControls();

    if (result.cancelled) {
      m_status->setText(tr("Verification cancelled, the image was saved as is"));
      return;
    }
    if (!result.ok || result.sha256.isEmpty()) {
      //--- Скачанный файл цел; хэш посчитать не удалось — не блокируем ---
      accept();
      return;
    }

    const QString hash = QString::fromLatin1(result.sha256);
    const QString source = m_downloader->finalUrl();
    m_status->setText(tr("SHA-256: %1").arg(hash) + QLatin1Char('\n') +
                      tr("Source: %1").arg(source));
    QMessageBox::information(
        this, tr("Download complete"),
        tr("The image has been downloaded.\n\nSHA-256:\n%1\n\nCompare it with the value "
           "published by Microsoft before writing.\n\nSource:\n%2")
            .arg(hash, source));
    accept();
  });
  m_hashWatcher->setFuture(QtConcurrent::run([this]() {
    return ImageChecksum::compute(m_downloadedPath, {}, [this]() { return m_cancelVerify; });
  }));
}

void DownloadDialog::onRejected()
{
  if (m_downloading) {
    m_downloader->cancel();
    return;
  }
  if (m_verifying) {
    //--- Первое нажатие — отмена проверки, второе — закрытие ---
    m_cancelVerify = true;
    return;
  }
  reject();
}

} // namespace lufsus
