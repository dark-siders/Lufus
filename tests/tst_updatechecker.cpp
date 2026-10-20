#include <QtTest>

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QUrl>

#include "core/UpdateChecker.h"
#include "lufus/LufusVersion.h"

using namespace lufus;

//--- Синхронный фейк сети: отдаёт заранее заданный ответ без реального HTTP ---
class FakeHttp : public HttpClient
{
public:
    QUrl lastUrl;
    HttpResponse response;
    bool called = false;

    void get(const QUrl& url, const QByteArray& referer, bool noRedirect,
             HttpCallback callback) override
    {
        Q_UNUSED(referer);
        Q_UNUSED(noRedirect);
        called = true;
        lastUrl = url;
        callback(response);
    }

    void setJson(const QByteArray& body)
    {
        response.status = 200;
        response.error.clear();
        response.body = body;
    }
};

class TestUpdateChecker : public QObject
{
    Q_OBJECT

private:
    static QByteArray releasesJson(const QByteArray& entries)
    {
        return QByteArrayLiteral("[") + entries + QByteArrayLiteral("]");
    }

    static QByteArray release(const QByteArray& tag, const QByteArray& name)
    {
        return QByteArrayLiteral("{\"tag_name\":\"") + tag + QByteArrayLiteral("\",\"name\":\"") +
               name + QByteArrayLiteral("\",\"_links\":{\"self\":\"https://gitlab.com/dark_siders/lufus/-/releases/") +
               tag + QByteArrayLiteral("\"}}");
    }

private slots:
    void newerVersionIsReportedAvailable()
    {
        FakeHttp http;
        http.setJson(releasesJson(release("v99.0.0", "Lufus 99.0.0") +
                                  QByteArrayLiteral(",") +
                                  release("v1.0.0", "Lufus 1.0.0")));

        UpdateChecker checker(&http);
        QSignalSpy finished(&checker, &UpdateChecker::finished);
        QSignalSpy failed(&checker, &UpdateChecker::failed);

        checker.check();

        QCOMPARE(failed.count(), 0);
        QCOMPARE(finished.count(), 1);
        const UpdateInfo info =
            qvariant_cast<UpdateInfo>(finished.takeFirst().at(0));
        QVERIFY(info.available);
        QCOMPARE(info.latestVersion, QStringLiteral("99.0.0"));
        QCOMPARE(info.currentVersion, QStringLiteral(LUFUS_VERSION_STRING));
        QVERIFY(info.releaseUrl.toString().contains(QStringLiteral("v99.0.0")));
    }

    void currentVersionIsNotAnUpdate()
    {
        FakeHttp http;
        http.setJson(releasesJson(release("v1.0.0", "Lufus 1.0.0") +
                                  QByteArrayLiteral(",") +
                                  release("v0.9.0", "Lufus 0.9.0")));

        UpdateChecker checker(&http);
        QSignalSpy finished(&checker, &UpdateChecker::finished);
        checker.check();

        QCOMPARE(finished.count(), 1);
        const UpdateInfo info = qvariant_cast<UpdateInfo>(finished.takeFirst().at(0));
        QVERIFY(!info.available);
        QCOMPARE(info.latestVersion, QStringLiteral("1.0.0"));
    }

    void picksHighestVersionNotFirst()
    {
        FakeHttp http;
        // Первый элемент списка не самый новый — проверяем, что берём максимум.
        http.setJson(releasesJson(release("v1.1.0", "a") + QByteArrayLiteral(",") +
                                  release("v2.0.0", "b") + QByteArrayLiteral(",") +
                                  release("v1.5.0", "c")));

        UpdateChecker checker(&http);
        QSignalSpy finished(&checker, &UpdateChecker::finished);
        checker.check();

        const UpdateInfo info = qvariant_cast<UpdateInfo>(finished.takeFirst().at(0));
        QCOMPARE(info.latestVersion, QStringLiteral("2.0.0"));
    }

    void networkErrorEmitsFailed()
    {
        FakeHttp http;
        http.response.status = 0;
        http.response.error = QStringLiteral("Connection refused");

        UpdateChecker checker(&http);
        QSignalSpy finished(&checker, &UpdateChecker::finished);
        QSignalSpy failed(&checker, &UpdateChecker::failed);
        checker.check();

        QCOMPARE(finished.count(), 0);
        QCOMPARE(failed.count(), 1);
    }

    void httpErrorEmitsFailed()
    {
        FakeHttp http;
        http.response.status = 500;
        http.response.body = QByteArrayLiteral("{}");

        UpdateChecker checker(&http);
        QSignalSpy failed(&checker, &UpdateChecker::failed);
        checker.check();

        QCOMPARE(failed.count(), 1);
    }

    void malformedJsonEmitsFailed()
    {
        FakeHttp http;
        http.setJson(QByteArrayLiteral("not json at all"));

        UpdateChecker checker(&http);
        QSignalSpy failed(&checker, &UpdateChecker::failed);
        checker.check();

        QCOMPARE(failed.count(), 1);
    }

    void emptyReleasesEmitsFailed()
    {
        FakeHttp http;
        http.setJson(QByteArrayLiteral("[]"));

        UpdateChecker checker(&http);
        QSignalSpy failed(&checker, &UpdateChecker::failed);
        checker.check();

        QCOMPARE(failed.count(), 1);
    }

    void requestsExpectedApiUrl()
    {
        FakeHttp http;
        http.setJson(releasesJson(release("v1.0.0", "a")));

        UpdateChecker checker(&http);
        checker.check();

        QVERIFY(http.called);
        QVERIFY(http.lastUrl.toString().contains(QStringLiteral("/releases")));
        QVERIFY(http.lastUrl.toString().contains(QStringLiteral("dark_siders")));
    }
};

QTEST_MAIN(TestUpdateChecker)
#include "tst_updatechecker.moc"
