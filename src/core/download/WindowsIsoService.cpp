#include "core/download/WindowsIsoService.h"

#include <QDateTime>
#include <QLocale>
#include <QUuid>

#include <memory>

namespace lufsus {

WindowsIsoService::WindowsIsoService(HttpClient* client, QObject* parent)
    : QObject(parent)
    , client_(client)
{
}

QList<WindowsLanguage> WindowsIsoService::mergeLanguages(
    const QList<QList<WindowsLanguage>>& lists) const
{
  QList<WindowsLanguage> merged;
  for (const QList<WindowsLanguage>& list : lists) {
    for (const WindowsLanguage& lang : list) {
      int found = -1;
      for (int i = 0; i < merged.size(); ++i) {
        if (merged.at(i).name == lang.name) {
          found = i;
          break;
        }
      }
      if (found < 0) {
        merged.append(lang);
      } else {
        merged[found].skus += lang.skus;
      }
    }
  }
  return merged;
}

int WindowsIsoService::suggestLanguageIndex(const QList<WindowsLanguage>& languages) const
{
  const QString sysName = QLocale::languageToString(QLocale::system().language());
  if (sysName.isEmpty()) {
    return 0;
  }
  int partial = -1;
  for (int i = 0; i < languages.size(); ++i) {
    const QString name = languages.at(i).name;
    if (name.compare(sysName, Qt::CaseInsensitive) == 0) {
      return i;
    }
    if (partial < 0 && name.contains(sysName, Qt::CaseInsensitive)) {
      partial = i;
    }
  }
  return partial >= 0 ? partial : 0;
}

int WindowsIsoService::suggestArchIndex(const QList<DownloadLink>& links) const
{
  const QString host = windows_iso::archForHost();
  if (!host.isEmpty()) {
    for (int i = 0; i < links.size(); ++i) {
      if (links.at(i).arch == host) {
        return i;
      }
    }
  }
  return 0;
}

void WindowsIsoService::checkLocale(const std::function<void(const QString&)>& done)
{
  if (localeChecked_) {
    done(locale_);
    return;
  }
  const QString sys = windows_iso::localeForSystem();
  client_->get(windows_iso::localeCheckUrl(sys), QByteArray(), /*noRedirect=*/true,
               [this, done, sys](const HttpResponse& r) {
                 localeChecked_ = true;
                 //--- Как в Fido: любой не-2xx (включая редирект) — локаль
                 //    недоступна, откатываемся на en-US ---
                 const bool ok = r.error.isEmpty() && r.status >= 200 && r.status < 300;
                 locale_ = ok ? sys : windows_iso::defaultLocale();
                 done(locale_);
               });
}

void WindowsIsoService::requestLanguages(const CatalogProduct& product,
                                         const CatalogRelease& release,
                                         const CatalogEdition& edition)
{
  Q_UNUSED(release);

  //--- UEFI Shell: язык всегда один, сеть не нужна ---
  if (product.kind == IsoProductKind::UefiShell) {
    WindowsLanguage english;
    english.name = QStringLiteral("English");
    english.displayName = QStringLiteral("English (US)");
    const QList<WindowsLanguage> list{english};
    Q_EMIT languagesReady(list, 0);
    return;
  }

  sessions_.clear();
  const QList<int> ids = edition.productEditionIds;

  checkLocale([this, ids](const QString& locale) {
    auto lists = std::make_shared<QList<QList<WindowsLanguage>>>();
    auto step = std::make_shared<std::function<void(int)>>();
    *step = [this, ids, locale, lists, step](int index) {
      if (index >= ids.size()) {
        const QList<WindowsLanguage> merged = mergeLanguages(*lists);
        Q_EMIT languagesReady(merged, suggestLanguageIndex(merged));
        return;
      }
      const int sessionIndex = index;
      const QString sessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
      sessions_.append(sessionId);

      //--- 1) whitelist сессии, 2) ov-df-рукопожатие, 3) список SKU ---
      client_->get(windows_iso::vlscppeUrl(sessionId), QByteArray(), false,
                   [this, ids, locale, lists, step, index, sessionIndex,
                    sessionId](const HttpResponse& wl) {
                     if (!wl.error.isEmpty()) {
                       Q_EMIT failed(wl.error);
                       return;
                     }
                     client_->get(
                         windows_iso::ovDfMdtUrl(sessionId), QByteArray(), false,
                         [this, ids, locale, lists, step, index, sessionIndex,
                          sessionId](const HttpResponse& mdt) {
                           QString w;
                           QString rticks;
                           if (!windows_iso::extractOvDfParams(mdt.body, &w, &rticks)) {
                             Q_EMIT failed(tr("Could not retrieve ov-df data"));
                             return;
                           }
                           const QUrl reply = windows_iso::ovDfReplyUrl(
                               sessionId, windows_iso::instanceId(), w, rticks,
                               QDateTime::currentMSecsSinceEpoch());
                           client_->get(
                               reply, QByteArray(), false,
                               [this, ids, locale, lists, step, index, sessionIndex,
                                sessionId](const HttpResponse&) {
                                 client_->get(
                                     windows_iso::skuInfoUrl(ids.at(index), locale, sessionId),
                                     QByteArray(), false,
                                     [this, lists, step, index,
                                      sessionIndex](const HttpResponse& info) {
                                       if (!info.error.isEmpty()) {
                                         Q_EMIT failed(info.error);
                                         return;
                                       }
                                       QString error;
                                       QList<WindowsLanguage> langs =
                                           windows_iso::parseSkus(info.body, &error);
                                       if (langs.isEmpty()) {
                                         Q_EMIT failed(error.isEmpty()
                                                           ? tr("Could not parse languages")
                                                           : error);
                                         return;
                                       }
                                       for (WindowsLanguage& lang : langs) {
                                         for (WindowsLanguage::Sku& sku : lang.skus) {
                                           sku.sessionIndex = sessionIndex;
                                         }
                                       }
                                       lists->append(langs);
                                       (*step)(index + 1);
                                     });
                               });
                         });
                   });
    };
    (*step)(0);
  });
}

void WindowsIsoService::requestLinks(const CatalogProduct& product,
                                     const CatalogRelease& release,
                                     const CatalogEdition& edition,
                                     const WindowsLanguage& language)
{
  //--- UEFI Shell: один универсальный ISO, архитектуры читаем из Version.xml ---
  if (product.kind == IsoProductKind::UefiShell) {
    const bool debug = edition.name.compare(QStringLiteral("Debug"), Qt::CaseInsensitive) == 0;
    const QString tag = release.tag;
    const QString version = windows_iso::shellVersion(product);
    const QString isoUrl = windows_iso::uefiShellIsoUrl(tag, version, debug).toString();
    client_->get(windows_iso::uefiShellVersionXmlUrl(tag), QByteArray(), false,
                 [this, isoUrl](const HttpResponse& r) {
                   QString arch;
                   if (r.error.isEmpty() && !r.body.isEmpty()) {
                     const QStringList archs = windows_iso::parseUefiShellArchs(r.body);
                     if (!archs.isEmpty()) {
                       arch = archs.join(QStringLiteral(", "));
                     }
                   }
                   const QList<DownloadLink> links{DownloadLink{arch, isoUrl}};
                   Q_EMIT linksReady(links, 0);
                 });
    return;
  }

  const QList<WindowsLanguage::Sku> skus = language.skus;
  if (skus.isEmpty()) {
    Q_EMIT failed(tr("No SKUs available for the selected language"));
    return;
  }

  const QByteArray referer =
      windows_iso::skuLinksReferer().toString(QUrl::FullyEncoded).toUtf8();
  const QString locale = locale_;
  auto links = std::make_shared<QList<DownloadLink>>();
  auto remaining = std::make_shared<int>(skus.size());
  auto aborted = std::make_shared<bool>(false);

  for (const WindowsLanguage::Sku& sku : skus) {
    const QString session =
        (sku.sessionIndex >= 0 && sku.sessionIndex < sessions_.size())
            ? sessions_.at(sku.sessionIndex)
            : QString();
    client_->get(windows_iso::skuLinksUrl(sku.skuId, locale, session), referer, false,
                 [this, links, remaining, aborted](const HttpResponse& r) {
                   if (*aborted) {
                     return;
                   }
                   --(*remaining);
                   if (!r.error.isEmpty()) {
                     *aborted = true;
                     Q_EMIT failed(r.error);
                     return;
                   }
                   QString error;
                   const QList<DownloadLink> got = windows_iso::parseDownloadLinks(r.body, &error);
                   if (got.isEmpty()) {
                     *aborted = true;
                     Q_EMIT failed(error.isEmpty()
                                       ? tr("Could not retrieve ISO download links")
                                       : error);
                     return;
                   }
                   links->append(got);
                   if (*remaining == 0) {
                     Q_EMIT linksReady(*links, suggestArchIndex(*links));
                   }
                 });
  }
}

} // namespace lufsus
