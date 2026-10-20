#include "core/UpdateChecker.h"

#include "core/VersionCompare.h"
#include "lufus/LufusVersion.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace lufus {

namespace {

/// Проект на gitlab.com. Identifier URL-кодируется как namespace%2Fproject.
const char kReleasesApiUrl[] =
    "https://gitlab.com/api/v4/projects/dark_siders%2Flufus/releases?per_page=20";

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

  //--- Список релизов уже отсортирован по released_at (свежие сверху), но
  //    надёжнее явно найти максимальную версию: имена и теги могли расходиться ---
  const QJsonArray releases = doc.array();
  for (const QJsonValue& value : releases) {
    const QJsonObject release = value.toObject();
    const QString tag = release.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty()) {
      continue;
    }

    const QString normalized = normalizeVersion(tag);
    if (info.latestVersion.isEmpty() ||
        compareVersions(normalized, info.latestVersion) > 0) {
      info.latestVersion = normalized;
      info.releaseName = release.value(QStringLiteral("name")).toString();
      const QString self =
          release.value(QStringLiteral("_links")).toObject().value(QStringLiteral("self")).toString();
      info.releaseUrl = self.isEmpty()
                            ? QUrl(QStringLiteral("https://gitlab.com/dark_siders/lufus/-/releases/") + tag)
                            : QUrl(self);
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
