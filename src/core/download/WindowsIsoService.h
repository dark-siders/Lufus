//--- Оркестратор запросов к Microsoft software-download / GitHub UEFI-Shell ---
//--- Сеть абстрагирована HttpClient: продакшен использует QNetworkAccessManager,
//    тесты — синхронный фейк. Так вся цепочка проверяется без сети. ---
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

#include "core/download/WindowsIsoCatalog.h"

namespace lufsus {

struct HttpResponse {
  int status = 0;
  QByteArray body;
  QString error; ///< непустая при сетевой ошибке
};

using HttpCallback = std::function<void(const HttpResponse&)>;

/// Минимальный GET-клиент. noRedirect=true — не следовать за перенаправлением
/// (нужно для проверки доступности локали, как в Fido).
class HttpClient {
 public:
  virtual ~HttpClient() = default;
  virtual void get(const QUrl& url, const QByteArray& referer, bool noRedirect,
                   HttpCallback callback) = 0;
};

class WindowsIsoService : public QObject {
  Q_OBJECT

 public:
  explicit WindowsIsoService(HttpClient* client, QObject* parent = nullptr);

  /// Запрашивает список языков для выбранного издания.
  /// Для UEFI Shell сети не требует — сразу отдаёт единственный английский.
  void requestLanguages(const CatalogProduct& product, const CatalogRelease& release,
                        const CatalogEdition& edition);
  /// Запрашивает ссылки на скачивание для выбранного языка.
  void requestLinks(const CatalogProduct& product, const CatalogRelease& release,
                    const CatalogEdition& edition, const WindowsLanguage& language);

 Q_SIGNALS:
  void languagesReady(const QList<WindowsLanguage>& languages, int suggestedIndex);
  void linksReady(const QList<DownloadLink>& links, int suggestedIndex);
  void failed(const QString& error);

 private:
  void checkLocale(const std::function<void(const QString&)>& done);
  QList<WindowsLanguage> mergeLanguages(const QList<QList<WindowsLanguage>>& lists) const;
  int suggestLanguageIndex(const QList<WindowsLanguage>& languages) const;
  int suggestArchIndex(const QList<DownloadLink>& links) const;

  HttpClient* client_ = nullptr;
  QString locale_ = QStringLiteral("en-US");
  bool localeChecked_ = false;
  QStringList sessions_;
};

} // namespace lufsus
