//--- Каталог загрузок Windows/UEFI Shell и чистые помощники ---
//--- Данные и разбор ответов повторяют Fido v1.71 (Pete Batard, GPLv3):
//    Microsoft software-download для Windows + релизы pbatard/UEFI-Shell. ---
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace lufsus {

//--- Канал загрузки: Windows-образы идут через Microsoft software-download,
//    UEFI Shell — через релизы GitHub pbatard/UEFI-Shell ---
enum class IsoProductKind { Windows, UefiShell };

//--- Издание внутри релиза. productEditionIds — один или несколько ID:
//    Microsoft выдаёт x64 и ARM64 под разными ID, и Fido опрашивает их
//    отдельными сессиями, объединяя потом списки языков. ---
struct CatalogEdition {
  QString name;
  QList<int> productEditionIds;
};

struct CatalogRelease {
  QString name;
  QString tag; ///< Для UEFI Shell — тег релиза edk2 (например «26H1»)
  QList<CatalogEdition> editions;
};

struct CatalogProduct {
  QString name;
  QString pageType; ///< «windows11», «Windows10ISO», «UEFI_SHELL 2.2»
  IsoProductKind kind = IsoProductKind::Windows;
  QList<CatalogRelease> releases;
};

/// Ссылка на скачивание: подпись архитектуры и прямой (подписанный, временный) URL
struct DownloadLink {
  QString arch;
  QString url;
};

/// Язык из ответа getskuinformationbyproductedition. На один язык может
/// приходиться несколько SKU (по одному на каждый productEditionId).
struct WindowsLanguage {
  struct Sku {
    int sessionIndex = 0;
    QString skuId;
  };
  QString name;        ///< системное имя (Language) — для авто-выбора под локаль
  QString displayName; ///< подпись в UI (LocalizedLanguage)
  QList<Sku> skus;
};

class WindowsIsoCatalog {
 public:
  /// Каталог, соответствующий Fido v1.71 (Windows 11/10 и UEFI Shell 2.2/2.0)
  static QList<CatalogProduct> products();
};

/// Чистые функции без сети: сборка URL, разбор ответов, авто-подбор.
namespace windows_iso {

//--- Константы Microsoft (как в Fido): организация whitelist, профиль API,
//    InstanceId для ov-df-рукопожатия ---
QString orgId();
QString profileId();
QString instanceId();

QString defaultLocale();   ///< «en-US»
QString localeForSystem(); ///< ru_RU -> ru-RU, при неудаче — en-US
QString archForHost();     ///< x64 / x86 / ARM64 (пустая строка при неуверенности)
QString archFromDownloadType(int type); ///< 0=x86, 1=x64, 2=ARM64

QUrl localeCheckUrl(const QString& locale);
QUrl vlscppeUrl(const QString& sessionId);
QUrl ovDfMdtUrl(const QString& sessionId);
QUrl ovDfReplyUrl(const QString& sessionId, const QString& customerId,
                  const QString& w, const QString& rticks, qint64 epochMs);
QUrl skuInfoUrl(int productEditionId, const QString& locale, const QString& sessionId);
QUrl skuLinksUrl(const QString& skuId, const QString& locale, const QString& sessionId);
QUrl skuLinksReferer();

QUrl uefiShellIsoUrl(const QString& tag, const QString& shellVersion, bool debug);
QUrl uefiShellVersionXmlUrl(const QString& tag);
QString shellVersion(const CatalogProduct& product); ///< «UEFI_SHELL 2.2» -> «2.2»

/// Достаёт параметры w и rticks из ответа ov-df mdt.js
bool extractOvDfParams(const QByteArray& mdtJs, QString* w, QString* rticks);

/// Разбор ответа getskuinformationbyproductedition
QList<WindowsLanguage> parseSkus(const QByteArray& json, QString* error);

/// Разбор ответа GetProductDownloadLinksBySku. При Errors[0].Type == 9
/// (бан IP, код 715-123130) в error кладётся понятное сообщение.
QList<DownloadLink> parseDownloadLinks(const QByteArray& json, QString* error);

/// Читает supported_archs/arch из Version.xml релиза UEFI Shell
QStringList parseUefiShellArchs(const QByteArray& xml);

/// Имя файла из URL (без учёта query-параметров)
QString fileNameFromUrl(const QUrl& url);

} // namespace windows_iso

} // namespace lufsus
