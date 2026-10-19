//--- Загрузка файла образа с прогрессом, отменой и записью во временный .part ---
#pragma once

#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;
class QElapsedTimer;

namespace lufsus {

class FileDownloader : public QObject {
  Q_OBJECT

 public:
  explicit FileDownloader(QObject* parent = nullptr);
  ~FileDownloader() override;

  /// Начинает загрузку url в destination (пишется destination.part,
  /// переименовывается по завершении).
  void start(const QUrl& url, const QString& destination);
  /// Отменяет активную загрузку: .part удаляется.
  void cancel();

  bool isActive() const { return m_reply != nullptr; }

  /// Финальный URL после редиректов (пусто, пока загрузка не завершилась) —
  /// показываем пользователю, чтобы он мог сверить источник сам
  QString finalUrl() const { return m_finalUrl; }

 Q_SIGNALS:
  void progress(qint64 received, qint64 total);
  void finished(const QString& path);
  void failed(const QString& error);
  void cancelled();

 private:
  void cleanupPart();

  QNetworkAccessManager m_nam;
  QNetworkReply* m_reply = nullptr;
  QFile m_file;
  QString m_partPath;
  QString m_finalPath;
  QString m_finalUrl;
  qint64 m_received = 0;
  QElapsedTimer* m_throttle = nullptr;
};

} // namespace lufsus
