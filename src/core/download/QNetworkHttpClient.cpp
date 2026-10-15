#include "core/download/QNetworkHttpClient.h"

#include <QNetworkReply>
#include <QNetworkRequest>

namespace lufsus {

namespace {
const char kUserAgent[] =
    "Mozilla/5.0 (X11; Linux x86_64; rv:128.0) Gecko/20100101 Firefox/128.0";
}

QNetworkHttpClient::QNetworkHttpClient(QObject* parent)
    : QObject(parent)
{
}

void QNetworkHttpClient::get(const QUrl& url, const QByteArray& referer, bool noRedirect,
                             HttpCallback callback)
{
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
  request.setRawHeader("Accept", "application/json, text/javascript, text/html, */*");
  if (!referer.isEmpty()) {
    request.setRawHeader("Referer", referer);
  }
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       noRedirect ? QNetworkRequest::ManualRedirectPolicy
                                  : QNetworkRequest::NoLessSafeRedirectPolicy);
  request.setTransferTimeout(30000);

  QNetworkReply* reply = nam_.get(request);
  connect(reply, &QNetworkReply::finished, this, [reply, callback = std::move(callback)]() {
    HttpResponse response;
    response.status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    response.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) {
      response.error = reply->errorString();
    }
    callback(response);
    reply->deleteLater();
  });
}

} // namespace lufsus
