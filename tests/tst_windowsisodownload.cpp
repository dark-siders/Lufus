#include <QtTest>

#include <QUrl>
#include <QUrlQuery>

#include "core/download/WindowsIsoCatalog.h"
#include "core/download/WindowsIsoService.h"

using namespace lufsus;

//--- Синхронный фейк сети: отвечает по пути запроса, без реального HTTP ---
class FakeHttp : public HttpClient
{
public:
    QStringList requested;

    void get(const QUrl& url, const QByteArray& referer, bool noRedirect,
             HttpCallback callback) override
    {
        Q_UNUSED(referer);
        Q_UNUSED(noRedirect);
        requested << url.toString();

        HttpResponse r;
        r.status = 200;
        const QString path = url.path();

        if (path.contains(QStringLiteral("mdt.js"))) {
            r.body = QByteArrayLiteral("var u=\"?w=ABCDEF1234&x\"; rticks=\"678\";");
        } else if (path.contains(QStringLiteral("getskuinformationbyproductedition"))) {
            r.body = QByteArrayLiteral(
                "{\"Skus\":["
                "{\"Language\":\"English\",\"LocalizedLanguage\":\"English (United States)\",\"Id\":\"SKU-EN\"},"
                "{\"Language\":\"English\",\"LocalizedLanguage\":\"English (United States)\",\"Id\":\"SKU-EN2\"},"
                "{\"Language\":\"Russian\",\"LocalizedLanguage\":\"\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9\",\"Id\":\"SKU-RU\"}]}");
        } else if (path.contains(QStringLiteral("GetProductDownloadLinksBySku"))) {
            r.body = QByteArrayLiteral(
                "{\"ProductDownloadOptions\":["
                "{\"Uri\":\"https://software.download.prss.microsoft.com/x86.iso\",\"DownloadType\":0},"
                "{\"Uri\":\"https://software.download.prss.microsoft.com/x64.iso\",\"DownloadType\":1}]}");
        } else if (path.contains(QStringLiteral("Version.xml"))) {
            r.body = QByteArrayLiteral(
                "<release><supported_archs><arch>x64</arch><arch>ia32</arch>"
                "</supported_archs></release>");
        } else {
            r.body = QByteArrayLiteral("{}");
        }
        callback(r);
    }
};

class TestWindowsIsoDownload : public QObject
{
    Q_OBJECT

private:
    static const CatalogProduct* findProduct(const QString& name)
    {
        static const QList<CatalogProduct> products = WindowsIsoCatalog::products();
        for (const CatalogProduct& product : products) {
            if (product.name == name) {
                return &product;
            }
        }
        return nullptr;
    }

private slots:
    void catalogContainsExpectedProducts()
    {
        const QList<CatalogProduct> products = WindowsIsoCatalog::products();
        QVERIFY(findProduct(QStringLiteral("Windows 11")) != nullptr);
        QVERIFY(findProduct(QStringLiteral("Windows 10")) != nullptr);
        QVERIFY(findProduct(QStringLiteral("UEFI Shell 2.2")) != nullptr);
        QVERIFY(findProduct(QStringLiteral("UEFI Shell 2.0")) != nullptr);

        const CatalogProduct* win11 = findProduct(QStringLiteral("Windows 11"));
        QCOMPARE(win11->kind, IsoProductKind::Windows);
        QCOMPARE(win11->releases.size(), 1);
        QCOMPARE(win11->releases.first().editions.first().productEditionIds,
                 QList<int>({3813, 3816}));
    }

    void archMapping()
    {
        QCOMPARE(windows_iso::archFromDownloadType(0), QStringLiteral("x86"));
        QCOMPARE(windows_iso::archFromDownloadType(1), QStringLiteral("x64"));
        QCOMPARE(windows_iso::archFromDownloadType(2), QStringLiteral("ARM64"));
    }

    void buildsWindowsUrls()
    {
        const QUrl info = windows_iso::skuInfoUrl(2618, QStringLiteral("en-US"), QStringLiteral("SESS"));
        QVERIFY(info.toString().contains(QStringLiteral("productEditionId=2618")));
        QVERIFY(info.toString().contains(QStringLiteral("sessionID=SESS")));
        QVERIFY(info.toString().contains(QStringLiteral("/getskuinformationbyproductedition")));

        const QUrl links =
            windows_iso::skuLinksUrl(QStringLiteral("SKU-1"), QStringLiteral("en-US"), QStringLiteral("SESS"));
        QVERIFY(links.toString().contains(QStringLiteral("SKU=SKU-1")));
        QVERIFY(links.toString().contains(QStringLiteral("/GetProductDownloadLinksBySku")));
    }

    void buildsUefiShellUrls()
    {
        const QUrl iso = windows_iso::uefiShellIsoUrl(QStringLiteral("26H1"), QStringLiteral("2.2"), false);
        QCOMPARE(iso.toString(),
                 QStringLiteral("https://github.com/pbatard/UEFI-Shell/releases/download/26H1/"
                                "UEFI-Shell-2.2-26H1-RELEASE.iso"));
        const QUrl debug = windows_iso::uefiShellIsoUrl(QStringLiteral("20H2"), QStringLiteral("2.2"), true);
        QVERIFY(debug.toString().endsWith(QStringLiteral("-DEBUG.iso")));
    }

    void extractsOvDfParams()
    {
        QString w;
        QString rticks;
        QVERIFY(windows_iso::extractOvDfParams(
            QByteArrayLiteral("foo\"?w=DEADBEEF&bar\" rticks=\"42\""), &w, &rticks));
        QCOMPARE(w, QStringLiteral("DEADBEEF"));
        QCOMPARE(rticks, QStringLiteral("42"));
        QVERIFY(!windows_iso::extractOvDfParams(QByteArrayLiteral("no data"), &w, &rticks));
    }

    void parsesSkus()
    {
        const QByteArray json = QByteArrayLiteral(
            "{\"Skus\":["
            "{\"Language\":\"English\",\"LocalizedLanguage\":\"English (United States)\",\"Id\":\"A\"},"
            "{\"Language\":\"English\",\"LocalizedLanguage\":\"English (United States)\",\"Id\":\"B\"},"
            "{\"Language\":\"Russian\",\"LocalizedLanguage\":\"\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9\",\"Id\":\"C\"}]}");
        QString error;
        const QList<WindowsLanguage> langs = windows_iso::parseSkus(json, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(langs.size(), 2);
        QCOMPARE(langs.at(0).name, QStringLiteral("English"));
        QCOMPARE(langs.at(0).skus.size(), 2);
        QCOMPARE(langs.at(1).displayName, QString::fromUtf8("\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9"));
    }

    void parsesDownloadLinks()
    {
        const QByteArray json = QByteArrayLiteral(
            "{\"ProductDownloadOptions\":["
            "{\"Uri\":\"u0\",\"DownloadType\":0},{\"Uri\":\"u1\",\"DownloadType\":1}]}");
        QString error;
        const QList<DownloadLink> links = windows_iso::parseDownloadLinks(json, &error);
        QVERIFY(error.isEmpty());
        QCOMPARE(links.size(), 2);
        QCOMPARE(links.at(0).arch, QStringLiteral("x86"));
        QCOMPARE(links.at(1).arch, QStringLiteral("x64"));
    }

    void detectsBannedIp()
    {
        const QByteArray json = QByteArrayLiteral("{\"Errors\":[{\"Type\":9,\"Value\":\"nope\"}]}");
        QString error;
        const QList<DownloadLink> links = windows_iso::parseDownloadLinks(json, &error);
        QVERIFY(links.isEmpty());
        QVERIFY(error.contains(QStringLiteral("715-123130")));
    }

    void parsesUefiShellArchs()
    {
        const QByteArray xml = QByteArrayLiteral(
            "<release><supported_archs><arch>x64</arch><arch>ia32</arch>"
            "</supported_archs></release>");
        const QStringList archs = windows_iso::parseUefiShellArchs(xml);
        QCOMPARE(archs, QStringList({QStringLiteral("x64"), QStringLiteral("ia32")}));
    }

    void fileNameFromUrlIgnoresQuery()
    {
        QCOMPARE(windows_iso::fileNameFromUrl(
                     QUrl(QStringLiteral("https://host/path/Win11_x64.iso?t=abc"))),
                 QStringLiteral("Win11_x64.iso"));
    }

    void windowsServiceFlow()
    {
        FakeHttp fake;
        WindowsIsoService service(&fake);

        QList<WindowsLanguage> languages;
        int langIndex = -1;
        connect(&service, &WindowsIsoService::languagesReady, this,
                [&](const QList<WindowsLanguage>& l, int i) { languages = l; langIndex = i; });

        const CatalogProduct* product = findProduct(QStringLiteral("Windows 11"));
        QVERIFY(product != nullptr);
        const CatalogRelease release = product->releases.first();
        const CatalogEdition edition = release.editions.first();

        service.requestLanguages(*product, release, edition);
        QCOMPARE(languages.size(), 2);
        // Фейк отдаёт по 2 SKU на каждый из двух productEditionId -> 4 у языка
        QCOMPARE(languages.at(0).skus.size(), 4);
        QVERIFY(langIndex >= 0);

        int russian = -1;
        for (int i = 0; i < languages.size(); ++i) {
            if (languages.at(i).name == QStringLiteral("Russian")) {
                russian = i;
            }
        }
        QVERIFY(russian >= 0);

        QList<DownloadLink> links;
        connect(&service, &WindowsIsoService::linksReady, this,
                [&](const QList<DownloadLink>& l, int) { links = l; });
        service.requestLinks(*product, release, edition, languages.at(russian));
        // Русский собрал по 1 SKU из каждой из двух сессий -> 2 SKU -> 2x2 варианта
        QCOMPARE(links.size(), 4);
        QCOMPARE(links.at(0).arch, QStringLiteral("x86"));
    }

    void uefiShellServiceFlow()
    {
        FakeHttp fake;
        WindowsIsoService service(&fake);

        QList<WindowsLanguage> languages;
        connect(&service, &WindowsIsoService::languagesReady, this,
                [&](const QList<WindowsLanguage>& l, int) { languages = l; });

        const CatalogProduct* product = findProduct(QStringLiteral("UEFI Shell 2.2"));
        QVERIFY(product != nullptr);
        const CatalogRelease release = product->releases.first();
        const CatalogEdition edition = release.editions.first();

        service.requestLanguages(*product, release, edition);
        QCOMPARE(languages.size(), 1);
        QCOMPARE(languages.at(0).name, QStringLiteral("English"));
        QVERIFY(fake.requested.isEmpty()); // UEFI Shell языки не требуют сети

        QList<DownloadLink> links;
        connect(&service, &WindowsIsoService::linksReady, this,
                [&](const QList<DownloadLink>& l, int) { links = l; });
        service.requestLinks(*product, release, edition, languages.at(0));
        QCOMPARE(links.size(), 1);
        QCOMPARE(links.at(0).arch, QStringLiteral("x64, ia32"));
        QVERIFY(links.at(0).url.endsWith(QStringLiteral("UEFI-Shell-2.2-26H1-RELEASE.iso")));
    }
};

QTEST_MAIN(TestWindowsIsoDownload)
#include "tst_windowsisodownload.moc"
