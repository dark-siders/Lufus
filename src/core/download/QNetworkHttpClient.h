//--- Продакшен-реализация HttpClient поверх QNetworkAccessManager ---
#pragma once

#include <QNetworkAccessManager>
#include <QObject>

#include "core/download/WindowsIsoService.h"

namespace lufsus {

class QNetworkHttpClient : public QObject, public HttpClient {
  Q_OBJECT

 public:
  explicit QNetworkHttpClient(QObject* parent = nullptr);

  void get(const QUrl& url, const QByteArray& referer, bool noRedirect,
           HttpCallback callback) override;

 private:
  QNetworkAccessManager nam_;
};

} // namespace lufsus
