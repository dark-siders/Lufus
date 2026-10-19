//--- Диалог загрузки Windows/UEFI Shell: выбор версии, языка и архитектуры,
//    затем скачивание образа с прогрессом. Аналог Rufus «Download». ---
#pragma once

#include "core/ImageChecksum.h"
#include "core/download/WindowsIsoCatalog.h"

#include <QDialog>
#include <QFutureWatcher>
#include <QList>
#include <QString>

class QComboBox;
class QDialogButtonBox;
class QLabel;
class QProgressBar;
class QPushButton;

namespace lufsus {

class FileDownloader;
class WindowsIsoService;

class DownloadDialog : public QDialog {
  Q_OBJECT

 public:
  explicit DownloadDialog(QWidget* parent = nullptr);
  ~DownloadDialog() override;

  /// Путь к скачанному образу (пусто, если загрузка не завершилась).
  QString downloadedPath() const { return m_downloadedPath; }

 private Q_SLOTS:
  void onProductChanged();
  void onReleaseChanged();
  void onEditionChanged();
  void onLanguageChanged();
  void onDownloadClicked();
  void onRejected();

 private:
  void buildUi();
  void populateProducts();
  void updateControls();
  void setBusy(bool busy, const QString& message = QString());
  void startDownload();
  /// Считает SHA-256 скачанного образа (для сверки с сайтом Microsoft)
  void verifyChecksum();

  const CatalogProduct* currentProduct() const;
  const CatalogRelease* currentRelease() const;
  const CatalogEdition* currentEdition() const;

  QList<CatalogProduct> m_products;

  QComboBox* m_productCombo = nullptr;
  QComboBox* m_releaseCombo = nullptr;
  QComboBox* m_editionCombo = nullptr;
  QComboBox* m_languageCombo = nullptr;
  QComboBox* m_archCombo = nullptr;
  QLabel* m_status = nullptr;
  QProgressBar* m_progress = nullptr;
  QDialogButtonBox* m_buttons = nullptr;
  QPushButton* m_downloadButton = nullptr;

  WindowsIsoService* m_service = nullptr;
  FileDownloader* m_downloader = nullptr;

  QList<DownloadLink> m_links;
  QList<WindowsLanguage> m_lastLanguages;
  QString m_downloadedPath;
  bool m_busy = false;
  bool m_downloading = false;
  bool m_populating = false;
  bool m_verifying = false;
  bool m_cancelVerify = false;
  QFutureWatcher<ImageChecksum::Result>* m_hashWatcher = nullptr;
};

} // namespace lufsus
