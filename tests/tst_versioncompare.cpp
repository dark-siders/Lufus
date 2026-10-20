#include <QtTest>

#include "core/VersionCompare.h"

using namespace lufus;

class TestVersionCompare : public QObject
{
    Q_OBJECT

private slots:
    void normalizeStripsVPrefix()
    {
        QCOMPARE(normalizeVersion(QStringLiteral("v1.2.3")), QStringLiteral("1.2.3"));
        QCOMPARE(normalizeVersion(QStringLiteral("V1.2.3")), QStringLiteral("1.2.3"));
        QCOMPARE(normalizeVersion(QStringLiteral(" 1.2.3 ")), QStringLiteral("1.2.3"));
        QCOMPARE(normalizeVersion(QStringLiteral("1.2.3")), QStringLiteral("1.2.3"));
    }

    void equalVersions()
    {
        QCOMPARE(compareVersions(QStringLiteral("1.1.2"), QStringLiteral("1.1.2")), 0);
        QCOMPARE(compareVersions(QStringLiteral("v1.1.2"), QStringLiteral("1.1.2")), 0);
        QCOMPARE(compareVersions(QStringLiteral("1.2"), QStringLiteral("1.2.0")), 0);
    }

    void ordering()
    {
        QVERIFY(compareVersions(QStringLiteral("1.2.0"), QStringLiteral("1.1.2")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.1.2"), QStringLiteral("1.2.0")) < 0);
        QVERIFY(compareVersions(QStringLiteral("2.0.0"), QStringLiteral("1.9.9")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.1.10"), QStringLiteral("1.1.9")) > 0);
    }

    void differentSegmentCounts()
    {
        QVERIFY(compareVersions(QStringLiteral("1.2.0.1"), QStringLiteral("1.2")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.2"), QStringLiteral("1.2.0.1")) < 0);
        QVERIFY(compareVersions(QStringLiteral("1"), QStringLiteral("1.0.0")) == 0);
    }

    void suffixIgnored()
    {
        QCOMPARE(compareVersions(QStringLiteral("1.2.3-rc1"), QStringLiteral("1.2.3")), 0);
        QCOMPARE(compareVersions(QStringLiteral("1.2.3+build5"), QStringLiteral("1.2.3")), 0);
    }
};

QTEST_MAIN(TestVersionCompare)
#include "tst_versioncompare.moc"
