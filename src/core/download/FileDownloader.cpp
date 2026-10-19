#include "core/download/FileDownloader.h"

#include "core/Types.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace lufsus {

namespace {
const char kUserAgent[] =
    "Mozilla/5.0 (X11; Linux x86_64; rv:128.0) Gecko/20100101 Firefox/128.0";
constexpr qint64 kRefreshMs = 200;
}

FileDownloader::FileDownloader(QObject* parent)
    : QObject(parent)
    , m_throttle(new QElapsedTimer)
{
  m_throttle->start();
}

FileDownloader::~FileDownloader()
{
  if (m_reply) {
    m_reply->abort();
  }
  delete m_throttle;
}

void FileDownloader::cleanupPart()
{
  if (m_file.isOpen()) {
    m_file.close();
  }
  if (!m_partPath.isEmpty()) {
    QFile::remove(m_partPath);
  }
}

void FileDownloader::start(const QUrl& url, const QString& destination)
{
  if (m_reply) {
    return;
  }
  m_finalPath = destination;
  m_partPath = destination + QStringLiteral(".part");
  m_received = 0;
  m_finalUrl.clear();

  const QFileInfo info(destination);
  if (!info.absoluteDir().exists() && !QDir().mkpath(info.absolutePath())) {
    Q_EMIT failed(tr("Cannot create the destination directory"));
    return;
  }

  m_file.setFileName(m_partPath);
  if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    Q_EMIT failed(tr("Cannot open %1 for writing").arg(m_partPath));
    return;
  }

  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       QNetworkRequest::NoLessSafeRedirectPolicy);
  //--- Большой ISO: таймаут передачи не ставим (0 — без ограничения) ---
  request.setTransferTimeout(0);

  m_reply = m_nam.get(request);
  connect(m_reply, &QNetworkReply::readyRead, this, [this]() {
    if (!m_reply) {
      return;
    }
    const QByteArray chunk = m_reply->readAll();
    //--- Диск переполнен или ошибка записи: рвём загрузку сразу, не дожидаясь
    //    конца — иначе молча запишется обрезанный файл ---
    if (m_file.write(chunk) != chunk.size()) {
      QNetworkReply* reply = m_reply;
      m_reply = nullptr;
      reply->disconnect(this);
      reply->abort();
      reply->deleteLater();
      cleanupPart();
      Q_EMIT failed(tr("Write error while downloading (disk full?)"));
      return;
    }
    m_received += chunk.size();
    const qint64 total = m_reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
    if (m_throttle->elapsed() >= kRefreshMs) {
      m_throttle->restart();
      Q_EMIT progress(m_received, total);
    }
  });
  connect(m_reply, &QNetworkReply::finished, this, [this]() {
    QNetworkReply* reply = m_reply;
    m_reply = nullptr;
    if (!reply) {
      return;
    }
    reply->deleteLater();
    //--- URL после редиректов: от него зависят и хост, и путь файла ---
    m_finalUrl = reply->url().toString();

    if (reply->error() == QNetworkReply::OperationCanceledError) {
      cleanupPart();
      Q_EMIT cancelled();
      return;
    }
    if (reply->error() != QNetworkReply::NoError) {
      const QString error = reply->errorString();
      cleanupPart();
      Q_EMIT failed(error);
      return;
    }

    const QByteArray tail = reply->readAll();
    if (!tail.isEmpty()) {
      m_file.write(tail);
      m_received += tail.size();
    }
    if (!m_file.flush() || m_file.error() != QFileDevice::NoError) {
      m_file.close();
      cleanupPart();
      Q_EMIT failed(tr("Write error while saving %1 (disk full?)").arg(m_partPath));
      return;
    }
    m_file.close();

    //--- Полнота передачи: если сервер прислал Content-Length, размер файла
    //    обязан совпасть (обрезанный по сети ISO — битый установщик) ---
    const QVariant lengthHeader = reply->header(QNetworkRequest::ContentLengthHeader);
    if (lengthHeader.isValid()) {
      const qint64 expected = lengthHeader.toLongLong();
      if (expected > 0 && m_received != expected) {
        cleanupPart();
        Q_EMIT failed(tr("Download incomplete: got %1 of %2")
                          .arg(formatSize(quint64(m_received)), formatSize(quint64(expected))));
        return;
      }
    }

    if (QFile::exists(m_finalPath)) {
      QFile::remove(m_finalPath);
    }
    if (!QFile::rename(m_partPath, m_finalPath)) {
      cleanupPart();
      Q_EMIT failed(tr("Cannot save the downloaded image to %1").arg(m_finalPath));
      return;
    }
    Q_EMIT progress(m_received, m_received);
    Q_EMIT finished(m_finalPath);
  });
}

void FileDownloader::cancel()
{
  if (m_reply) {
    m_reply->abort();
  }
}

} // namespace lufsus
