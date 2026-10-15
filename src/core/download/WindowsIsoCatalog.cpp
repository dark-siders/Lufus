#include "core/download/WindowsIsoCatalog.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QSysInfo>
#include <QUrlQuery>
#include <QXmlStreamReader>

namespace lufsus {

namespace {

//--- Константы Microsoft software-download (из Fido v1.71) ---
const char kOrgId[] = "y6jn8c31";
const char kProfileId[] = "606624d44113";
const char kInstanceId[] = "560dc9f3-1aa5-4a2f-b63c-9e18f8d0e175";
const char kApiBase[] = "https://www.microsoft.com/software-download-connector/api";
const char kOvfBase[] = "https://ov-df.microsoft.com";

CatalogEdition edition(const QString& name, int id)
{
  return CatalogEdition{name, QList<int>{id}};
}

CatalogEdition edition(const QString& name, int id1, int id2)
{
  return CatalogEdition{name, QList<int>{id1, id2}};
}

QList<CatalogEdition> uefiEditions()
{
  return QList<CatalogEdition>{edition(QStringLiteral("Release"), 0),
                               edition(QStringLiteral("Debug"), 1)};
}

} // namespace

QList<CatalogProduct> WindowsIsoCatalog::products()
{
  QList<CatalogProduct> list;

  //--- Windows 11 (26H2). ID для ARM64 отличается от x64, поэтому у издания
  //    Home/Pro/Edu два идентификатора. ---
  CatalogProduct win11;
  win11.name = QStringLiteral("Windows 11");
  win11.pageType = QStringLiteral("windows11");
  win11.kind = IsoProductKind::Windows;
  win11.releases = {
      CatalogRelease{QStringLiteral("26H2 (Build 26300.9457 - 2026.09)"), QString(),
                     {edition(QStringLiteral("Windows 11 Home/Pro/Edu"), 3813, 3816),
                      edition(QStringLiteral("Windows 11 Home China"), 3814, 3817),
                      edition(QStringLiteral("Windows 11 Pro China"), 3815, 3818)}},
  };
  list.append(win11);

  //--- Windows 10 (22H2 v1) ---
  CatalogProduct win10;
  win10.name = QStringLiteral("Windows 10");
  win10.pageType = QStringLiteral("Windows10ISO");
  win10.kind = IsoProductKind::Windows;
  win10.releases = {
      CatalogRelease{QStringLiteral("22H2 v1 (Build 19045.2965 - 2023.05)"), QString(),
                     {edition(QStringLiteral("Windows 10 Home/Pro/Edu"), 2618),
                      edition(QStringLiteral("Windows 10 Home China"), 2378)}},
  };
  list.append(win10);

  //--- UEFI Shell 2.2 ---
  CatalogProduct shell22;
  shell22.name = QStringLiteral("UEFI Shell 2.2");
  shell22.pageType = QStringLiteral("UEFI_SHELL 2.2");
  shell22.kind = IsoProductKind::UefiShell;
  const QList<QPair<QString, QString>> shellReleases = {
      {QStringLiteral("26H1 (edk2-stable202602)"), QStringLiteral("26H1")},
      {QStringLiteral("25H2 (edk2-stable202511)"), QStringLiteral("25H2")},
      {QStringLiteral("25H1 (edk2-stable202505)"), QStringLiteral("25H1")},
      {QStringLiteral("24H2 (edk2-stable202411)"), QStringLiteral("24H2")},
      {QStringLiteral("24H1 (edk2-stable202405)"), QStringLiteral("24H1")},
      {QStringLiteral("23H2 (edk2-stable202311)"), QStringLiteral("23H2")},
      {QStringLiteral("23H1 (edk2-stable202305)"), QStringLiteral("23H1")},
      {QStringLiteral("22H2 (edk2-stable202211)"), QStringLiteral("22H2")},
      {QStringLiteral("22H1 (edk2-stable202205)"), QStringLiteral("22H1")},
      {QStringLiteral("21H2 (edk2-stable202108)"), QStringLiteral("21H2")},
      {QStringLiteral("21H1 (edk2-stable202105)"), QStringLiteral("21H1")},
      {QStringLiteral("20H2 (edk2-stable202011)"), QStringLiteral("20H2")},
  };
  for (const auto& rel : shellReleases) {
    shell22.releases.append(CatalogRelease{rel.first, rel.second, uefiEditions()});
  }
  list.append(shell22);

  //--- UEFI Shell 2.0 ---
  CatalogProduct shell20;
  shell20.name = QStringLiteral("UEFI Shell 2.0");
  shell20.pageType = QStringLiteral("UEFI_SHELL 2.0");
  shell20.kind = IsoProductKind::UefiShell;
  shell20.releases = {
      CatalogRelease{QStringLiteral("4.632 [20100426]"), QStringLiteral("4.632"),
                     {edition(QStringLiteral("Release"), 0)}},
  };
  list.append(shell20);

  return list;
}

namespace windows_iso {

QString orgId()
{
  return QString::fromLatin1(kOrgId);
}

QString profileId()
{
  return QString::fromLatin1(kProfileId);
}

QString instanceId()
{
  return QString::fromLatin1(kInstanceId);
}

QString defaultLocale()
{
  return QStringLiteral("en-US");
}

QString localeForSystem()
{
  const QString name = QLocale::system().name(); // «ru_RU»
  const QStringList parts = name.split(QLatin1Char('_'));
  if (parts.size() < 2 || parts.at(0).isEmpty() || parts.at(1).isEmpty()) {
    return defaultLocale();
  }
  return parts.at(0).toLower() + QLatin1Char('-') + parts.at(1).toUpper();
}

QString archForHost()
{
  const QString arch = QSysInfo::currentCpuArchitecture();
  if (arch == QLatin1String("x86_64") || arch == QLatin1String("amd64")) {
    return QStringLiteral("x64");
  }
  if (arch == QLatin1String("i386") || arch == QLatin1String("i486") ||
      arch == QLatin1String("i586") || arch == QLatin1String("i686")) {
    return QStringLiteral("x86");
  }
  if (arch.startsWith(QLatin1String("arm")) || arch.startsWith(QLatin1String("aarch"))) {
    return QStringLiteral("ARM64");
  }
  return QString();
}

QString archFromDownloadType(int type)
{
  switch (type) {
  case 0:
    return QStringLiteral("x86");
  case 1:
    return QStringLiteral("x64");
  case 2:
    return QStringLiteral("ARM64");
  default:
    return QString();
  }
}

QUrl localeCheckUrl(const QString& locale)
{
  return QUrl(QStringLiteral("https://www.microsoft.com/%1/software-download/windows11").arg(locale));
}

QUrl vlscppeUrl(const QString& sessionId)
{
  QUrl url(QStringLiteral("https://vlscppe.microsoft.com/tags"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("org_id"), orgId());
  query.addQueryItem(QStringLiteral("session_id"), sessionId);
  url.setQuery(query);
  return url;
}

QUrl ovDfMdtUrl(const QString& sessionId)
{
  QUrl url(QString::fromLatin1(kOvfBase) + QStringLiteral("/mdt.js"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("instanceId"), instanceId());
  query.addQueryItem(QStringLiteral("PageId"), QStringLiteral("si"));
  query.addQueryItem(QStringLiteral("session_id"), sessionId);
  url.setQuery(query);
  return url;
}

QUrl ovDfReplyUrl(const QString& sessionId, const QString& customerId, const QString& w,
                  const QString& rticks, qint64 epochMs)
{
  QUrl url(QString::fromLatin1(kOvfBase) + QStringLiteral("/"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("session_id"), sessionId);
  query.addQueryItem(QStringLiteral("CustomerId"), customerId);
  query.addQueryItem(QStringLiteral("PageId"), QStringLiteral("si"));
  query.addQueryItem(QStringLiteral("w"), w);
  query.addQueryItem(QStringLiteral("mdt"), QString::number(epochMs));
  query.addQueryItem(QStringLiteral("rticks"), rticks);
  url.setQuery(query);
  return url;
}

QUrl skuInfoUrl(int productEditionId, const QString& locale, const QString& sessionId)
{
  QUrl url(QString::fromLatin1(kApiBase) +
           QStringLiteral("/getskuinformationbyproductedition"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("profile"), profileId());
  query.addQueryItem(QStringLiteral("productEditionId"), QString::number(productEditionId));
  query.addQueryItem(QStringLiteral("SKU"), QStringLiteral("undefined"));
  query.addQueryItem(QStringLiteral("friendlyFileName"), QStringLiteral("undefined"));
  query.addQueryItem(QStringLiteral("Locale"), locale);
  query.addQueryItem(QStringLiteral("sessionID"), sessionId);
  url.setQuery(query);
  return url;
}

QUrl skuLinksUrl(const QString& skuId, const QString& locale, const QString& sessionId)
{
  QUrl url(QString::fromLatin1(kApiBase) +
           QStringLiteral("/GetProductDownloadLinksBySku"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("profile"), profileId());
  query.addQueryItem(QStringLiteral("productEditionId"), QStringLiteral("undefined"));
  query.addQueryItem(QStringLiteral("SKU"), skuId);
  query.addQueryItem(QStringLiteral("friendlyFileName"), QStringLiteral("undefined"));
  query.addQueryItem(QStringLiteral("Locale"), locale);
  query.addQueryItem(QStringLiteral("sessionID"), sessionId);
  url.setQuery(query);
  return url;
}

QUrl skuLinksReferer()
{
  return QUrl(QStringLiteral("https://www.microsoft.com/software-download/windows11"));
}

QUrl uefiShellIsoUrl(const QString& tag, const QString& shellVersionValue, bool debug)
{
  //--- Пример: https://github.com/pbatard/UEFI-Shell/releases/download/26H1/
  //            UEFI-Shell-2.2-26H1-RELEASE.iso ---
  const QString dir =
      QStringLiteral("https://github.com/pbatard/UEFI-Shell/releases/download/%1").arg(tag);
  const QString suffix = debug ? QStringLiteral("DEBUG") : QStringLiteral("RELEASE");
  return QUrl(QStringLiteral("%1/UEFI-Shell-%2-%3-%4.iso")
                  .arg(dir, shellVersionValue, tag, suffix));
}

QUrl uefiShellVersionXmlUrl(const QString& tag)
{
  return QUrl(QStringLiteral("https://github.com/pbatard/UEFI-Shell/releases/download/%1/Version.xml")
                  .arg(tag));
}

QString shellVersion(const CatalogProduct& product)
{
  const QStringList parts = product.pageType.split(QLatin1Char(' '));
  return parts.size() >= 2 ? parts.at(1) : QString();
}

bool extractOvDfParams(const QByteArray& mdtJs, QString* w, QString* rticks)
{
  const QString text = QString::fromLatin1(mdtJs);
  const QRegularExpression wRe(QStringLiteral("[?&]w=([A-Fa-f0-9]+)"));
  const QRegularExpression rticksRe(QStringLiteral("rticks\\=\"\\+?(\\d+)"));
  const QRegularExpressionMatch wMatch = wRe.match(text);
  const QRegularExpressionMatch rticksMatch = rticksRe.match(text);
  if (!wMatch.hasMatch() || !rticksMatch.hasMatch()) {
    return false;
  }
  if (w) *w = wMatch.captured(1);
  if (rticks) *rticks = rticksMatch.captured(1);
  return true;
}

QList<WindowsLanguage> parseSkus(const QByteArray& json, QString* error)
{
  QList<WindowsLanguage> languages;
  const QJsonDocument doc = QJsonDocument::fromJson(json);
  if (!doc.isObject()) {
    if (error) *error = QStringLiteral("Could not parse the Skus response");
    return languages;
  }
  const QJsonObject root = doc.object();
  const QJsonArray skus = root.value(QStringLiteral("Skus")).toArray();
  if (skus.isEmpty()) {
    //--- Ошибки сервера приходят в field Errors ---
    const QJsonArray errors = root.value(QStringLiteral("Errors")).toArray();
    if (!errors.isEmpty()) {
      if (error) {
        *error = errors.first().toObject().value(QStringLiteral("Value")).toString();
      }
    } else if (error) {
      *error = QStringLiteral("Could not parse languages");
    }
    return languages;
  }

  for (const QJsonValue& value : skus) {
    const QJsonObject sku = value.toObject();
    const QString name = sku.value(QStringLiteral("Language")).toString();
    const QString display = sku.value(QStringLiteral("LocalizedLanguage")).toString();
    const QString id = sku.value(QStringLiteral("Id")).toString();
    if (name.isEmpty() || id.isEmpty()) {
      continue;
    }
    int found = -1;
    for (int i = 0; i < languages.size(); ++i) {
      if (languages.at(i).name == name) {
        found = i;
        break;
      }
    }
    if (found < 0) {
      WindowsLanguage lang;
      lang.name = name;
      lang.displayName = display.isEmpty() ? name : display;
      languages.append(lang);
      found = languages.size() - 1;
    }
    languages[found].skus.append(WindowsLanguage::Sku{0, id});
  }
  return languages;
}

QList<DownloadLink> parseDownloadLinks(const QByteArray& json, QString* error)
{
  QList<DownloadLink> links;
  const QJsonDocument doc = QJsonDocument::fromJson(json);
  if (!doc.isObject()) {
    if (error) *error = QStringLiteral("Could not parse the download links response");
    return links;
  }
  const QJsonObject root = doc.object();

  const QJsonArray errors = root.value(QStringLiteral("Errors")).toArray();
  if (!errors.isEmpty()) {
    const QJsonObject first = errors.first().toObject();
    const int type = first.value(QStringLiteral("Type")).toInt();
    if (type == 9) {
      //--- Microsoft заблокировал IP: код 715-123130 (как в Fido) ---
      if (error) {
        *error = QStringLiteral("Your IP address has been banned by Microsoft for issuing too many "
                                "ISO download requests, or for belonging to a restricted region. "
                                "Please try again later (message code 715-123130).");
      }
    } else if (error) {
      *error = first.value(QStringLiteral("Value")).toString();
    }
    return links;
  }

  const QJsonArray options = root.value(QStringLiteral("ProductDownloadOptions")).toArray();
  for (const QJsonValue& value : options) {
    const QJsonObject option = value.toObject();
    const QString uri = option.value(QStringLiteral("Uri")).toString();
    const int type = option.value(QStringLiteral("DownloadType")).toInt();
    if (uri.isEmpty()) {
      continue;
    }
    links.append(DownloadLink{archFromDownloadType(type), uri});
  }
  if (links.isEmpty() && error) {
    *error = QStringLiteral("Could not retrieve ISO download links");
  }
  return links;
}

QStringList parseUefiShellArchs(const QByteArray& xml)
{
  QStringList archs;
  QXmlStreamReader reader(xml);
  while (!reader.atEnd()) {
    reader.readNext();
    if (reader.isStartElement() && reader.name() == QLatin1String("arch")) {
      const QString arch = reader.readElementText().trimmed();
      if (!arch.isEmpty()) {
        archs.append(arch);
      }
    }
  }
  return archs;
}

QString fileNameFromUrl(const QUrl& url)
{
  const QString name = QFileInfo(url.path()).fileName();
  return name.isEmpty() ? QStringLiteral("image.iso") : name;
}

} // namespace windows_iso

} // namespace lufsus
