#include "core/UpdateChecker.h"

#include "core/VersionCompare.h"
#include "lufus/LufusVersion.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace lufus {

namespace {

/// Проект на altlinux.space (Forgejo). API релизов Gitea/Forgejo возвращает
/// массив объектов с tag_name/name/html_url/draft/prerelease, свежие сверху.
const char kReleasesApiUrl[] =
    "https://altlinux.space/api/v1/repos/dark-siders/lufus/releases?limit=20";

/// Запасная ссылка на страницу релиза, если сервер не вернул html_url.
const char kReleasePageBase[] =
    "https://altlinux.space/dark-siders/lufus/releases/tag/";

} // namespace

UpdateChecker::UpdateChecker(HttpClient* client, QObject* parent)
    : QObject(parent)
    , client_(client)
{
}

QUrl UpdateChecker::releasesApiUrl()
{
  return QUrl(QString::fromLatin1(kReleasesApiUrl));
}

void UpdateChecker::check()
{
  if (client_ == nullptr) {
    Q_EMIT failed(tr("Update check is unavailable: no network client"));
    return;
  }
  client_->get(releasesApiUrl(), QByteArray(), /*noRedirect=*/false,
               [this](const HttpResponse& response) { handleResponse(response); });
}

void UpdateChecker::handleResponse(const HttpResponse& response)
{
  if (!response.error.isEmpty()) {
    Q_EMIT failed(response.error);
    return;
  }
  if (response.status != 200) {
    Q_EMIT failed(tr("The update server returned an unexpected response (HTTP %1)")
                      .arg(response.status));
    return;
  }

  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson(response.body, &parseError);
  if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
    Q_EMIT failed(tr("Could not parse the update server response"));
    return;
  }

  const QString current = QStringLiteral(LUFUS_VERSION_STRING);

  UpdateInfo info;
  info.currentVersion = current;
  info.available = false;

  //--- Список релизов уже отсортирован по published_at (свежие сверху), но
  //    надёжнее явно найти максимальную версию: имена и теги могли расходиться ---
  const QJsonArray releases = doc.array();
  for (const QJsonValue& value : releases) {
    const QJsonObject release = value.toObject();

    //--- Черновики и предрелизы не предлагаем: VersionCompare отбрасывает
    //    суффикс, и v2.0.0-rc1 иначе выглядел бы как стабильная 2.0.0 ---
    if (release.value(QStringLiteral("draft")).toBool() ||
        release.value(QStringLiteral("prerelease")).toBool()) {
      continue;
    }

    const QString tag = release.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty()) {
      continue;
    }

    const QString normalized = normalizeVersion(tag);
    if (info.latestVersion.isEmpty() ||
        compareVersions(normalized, info.latestVersion) > 0) {
      info.latestVersion = normalized;
      info.releaseName = release.value(QStringLiteral("name")).toString();
      const QString htmlUrl = release.value(QStringLiteral("html_url")).toString();
      info.releaseUrl =
          htmlUrl.isEmpty()
              ? QUrl(QString::fromLatin1(kReleasePageBase) +
                     QString::fromLatin1(QUrl::toPercentEncoding(tag)))
              : QUrl(htmlUrl);
    }
  }

  if (info.latestVersion.isEmpty()) {
    Q_EMIT failed(tr("The update server returned no releases"));
    return;
  }

  info.available = compareVersions(info.latestVersion, current) > 0;
  if (!info.available && info.releaseName.isEmpty()) {
    info.releaseName = info.latestVersion;
  }
  Q_EMIT finished(info);
}

} // namespace lufus
