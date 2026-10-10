#include <QtTest>

#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WindowsUnattend.h"

using namespace lufsus;

class TestWindowsCustomizer : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() {}

    void buildPlanBasic()
    {
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassHardwareChecks = true;
        input.unattendOpts.bypassOnlineAccount = true;
        input.unattendOpts.localUsername = "TestUser";
        input.unattendOpts.localPassword = "pass123";
        input.unattendOpts.disableTelemetry = true;
        input.unattendOpts.applySkuSiPolicy = true;
        input.isoSize = 5LL * 1024 * 1024 * 1024; // 5 GB
        input.targetMediaSize = 8LL * 1024 * 1024 * 1024; // 8 GB

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = true;
        imgInfo.build = 22631;
        input.imageInfo = imgInfo;

        QString error;
        TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
        QVERIFY2(plan.actions.size() > 0, qPrintable(error));

        //--- Правка SYSTEM описывается отдельным действием PatchRegistry с
        //    полями wimPath/hivePath/hiveKeyPath: hive правит привилегированный
        //    воркер, а план лишь сообщает ему намерение ---
        const TransformAction* labConfig = nullptr;
        const TransformAction* unattend = nullptr;
        const TransformAction* appraiserRename = nullptr;
        const TransformAction* appraiserEmpty = nullptr;

        for (const auto& action : plan.actions) {
            if (action.type == TransformAction::Type::PatchRegistry) {
                labConfig = &action;
            } else if (action.type == TransformAction::Type::InjectUnattend) {
                unattend = &action;
            } else if (action.type == TransformAction::Type::RenameFile
                       && action.targetPath.contains(QLatin1String("appraiserres.dll"))) {
                appraiserRename = &action;
            } else if (action.type == TransformAction::Type::InjectFile
                       && action.targetPath.contains(QLatin1String("appraiserres.dll"))) {
                appraiserEmpty = &action;
            }
        }

        QVERIFY(labConfig != nullptr);
        QCOMPARE(labConfig->wimPath, QString("sources/boot.wim"));
        QVERIFY(labConfig->hivePath.contains(QLatin1String("SYSTEM")));
        QVERIFY(labConfig->hiveKeyPath.contains(QLatin1String("LabConfig")));
        // 5 ключей LabConfig: TPM, SecureBoot, RAM + CPU, Storage (для 24H2+)
        QCOMPARE(labConfig->values.size(), 5);
        QStringList names;
        for (const RegistryDword& v : labConfig->values) {
            names << v.name;
            QCOMPARE(v.value, 1u);
        }
        QVERIFY(names.contains(QStringLiteral("BypassTPMCheck")));
        QVERIFY(names.contains(QStringLiteral("BypassSecureBootCheck")));
        QVERIFY(names.contains(QStringLiteral("BypassRAMCheck")));
        QVERIFY(names.contains(QStringLiteral("BypassCPUCheck")));
        QVERIFY(names.contains(QStringLiteral("BypassStorageCheck")));

        QVERIFY(unattend != nullptr);
        QVERIFY(!unattend->content.isEmpty());
        // С секцией WindowsPE и наличием boot.wim — в корень boot.wim
        QVERIFY(unattend->targetPath.contains(QLatin1String("Autounattend.xml")) || unattend->targetPath.contains(QLatin1String("autounattend.xml")));

        // appraiserres.dll переименовывается, и на его месте создаётся пустой файл
        QVERIFY(appraiserRename != nullptr);
        QCOMPARE(appraiserRename->newName, QString("sources/appraiserres.bak"));
        QVERIFY(appraiserEmpty != nullptr);
        QVERIFY(appraiserEmpty->content.isEmpty());
    }

    void unattendGeneratedOnlyOnce()
    {
        //--- Раньше на каждый пункт OOBE добавлялось отдельное действие
        //    InjectUnattend с ПУСТЫМ содержимым. При применении пустой файл
        //    затёр бы готовый autounattend.xml — установка пошла бы без
        //    модификаций. unattend должен собираться ровно один раз ---
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassHardwareChecks = true;
        input.unattendOpts.bypassOnlineAccount = true;
        input.unattendOpts.localUsername = "TestUser";
        input.unattendOpts.disableTelemetry = true;
        input.unattendOpts.applySkuSiPolicy = true;
        input.isoSize = 1024;

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = true;
        input.imageInfo = imgInfo;

        TransformPlan plan = WindowsCustomizer::buildPlan(input);

        int unattendCount = 0;
        for (const auto& action : plan.actions) {
            if (action.type == TransformAction::Type::InjectUnattend) {
                ++unattendCount;
                QVERIFY2(!action.content.isEmpty(), "unattend must never be injected empty");
            }
        }
        QCOMPARE(unattendCount, 1);
    }

    void noUnattendWhenNothingEnabled()
    {
        WindowsCustomizer::Input input;
        input.isoSize = 1024;

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = true;
        input.imageInfo = imgInfo;

        TransformPlan plan = WindowsCustomizer::buildPlan(input);
        for (const auto& action : plan.actions) {
            QVERIFY(action.type != TransformAction::Type::InjectUnattend);
            QVERIFY(action.type != TransformAction::Type::PatchRegistry);
        }
    }

    void invalidOptionsFailPlan()
    {
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassOnlineAccount = true;
        input.unattendOpts.localUsername = QStringLiteral("User/Name");
        input.isoSize = 1024;

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        input.imageInfo = imgInfo;

        QString error;
        TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
        QVERIFY(plan.actions.isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void labConfigSkippedWithoutBootWim()
    {
        //--- Править SYSTEM негде: без boot.wim офлайн-правка невозможна.
        //    Вместо тихой подмены пустым файлом — предупреждение в плане ---
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassHardwareChecks = true;
        input.isoSize = 1024;

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = false;
        input.imageInfo = imgInfo;

        TransformPlan plan = WindowsCustomizer::buildPlan(input);
        for (const auto& action : plan.actions) {
            QVERIFY(action.type != TransformAction::Type::PatchRegistry);
        }

        bool warned = false;
        for (const QString& w : plan.warnings) {
            if (w.contains(QLatin1String("boot.wim"))) warned = true;
        }
        QVERIFY(warned);
    }

    void buildPlanNoBootWimWarning()
    {
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassHardwareChecks = true;
        input.isoSize = 5LL * 1024 * 1024 * 1024;

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = false; // нет boot.wim
        input.imageInfo = imgInfo;

        QString error;
        TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
        QVERIFY(plan.warnings.size() > 0);
        QVERIFY(plan.warnings[0].contains("boot.wim"));
    }

    void buildPlanSizeExceededWarning()
    {
        WindowsCustomizer::Input input;
        input.unattendOpts.bypassHardwareChecks = true;
        input.isoSize = 7LL * 1024 * 1024 * 1024; // 7 GB
        input.targetMediaSize = 4LL * 1024 * 1024 * 1024; // 4 GB носитель

        WindowsImageInfo imgInfo;
        imgInfo.valid = true;
        imgInfo.hasInstallWim = true;
        imgInfo.hasBootWim = true;
        input.imageInfo = imgInfo;

        QString error;
        TransformPlan plan = WindowsCustomizer::buildPlan(input, &error);
        bool warned = false;
        for (const QString& w : plan.warnings) {
            if (w.contains(QLatin1String("exceeds target media size"))) warned = true;
        }
        QVERIFY(warned);
    }

    void estimateActionSize()
    {
        TransformAction action;
        action.type = TransformAction::Type::InjectFile;
        action.content = QByteArray(100, 'x');
        QCOMPARE(WindowsCustomizer::estimateActionSize(action), 100 + 4096);

        action.type = TransformAction::Type::RenameFile;
        QCOMPARE(WindowsCustomizer::estimateActionSize(action), 0);

        action.type = TransformAction::Type::DeleteFile;
        QCOMPARE(WindowsCustomizer::estimateActionSize(action), -4096);
    }
};

QTEST_MAIN(TestWindowsCustomizer)
#include "tst_windowscustomizer.moc"