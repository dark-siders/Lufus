//--- Проверка новых версий Lufus по Releases API altlinux.space (Forgejo) ---
// Сеть абстрагирована HttpClient (как WindowsIsoService): продакшен использует
// QNetworkAccessManager, тесты — синхронный фейк. Токен не нужен: проект публичный.
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include "core/download/WindowsIsoService.h"

namespace lufus {

/// Результат проверки обновлений.
struct UpdateInfo {
  bool available = false;         ///< true — на altlinux.space есть версия новее текущей
  QString currentVersion;         ///< версия запущенного приложения
  QString latestVersion;          ///< самая свежая версия в релизах (может быть пустой)
  QUrl releaseUrl;                ///< ссылка на страницу последнего релиза
  QString releaseName;            ///< человекочитаемое имя релиза (например «Lufus 1.2.0»)
};

class UpdateChecker : public QObject {
  Q_OBJECT

 public:
  explicit UpdateChecker(HttpClient* client, QObject* parent = nullptr);

  /// Запрашивает список релизов и сравнивает с текущей версией.
  /// Результат отдаётся сигналом finished; ошибка сети — сигналом failed.
  void check();

  /// URL API релизов проекта (вынесен, чтобы тесты сверяли адрес запроса).
  static QUrl releasesApiUrl();

 Q_SIGNALS:
  void finished(const UpdateInfo& info);
  void failed(const QString& error);

 private:
  void handleResponse(const HttpResponse& response);

  HttpClient* client_ = nullptr;
};

} // namespace lufus

Q_DECLARE_METATYPE(lufus::UpdateInfo)
