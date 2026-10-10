#include "core/windows/WindowsCustomizer.h"
#include "core/windows/WindowsUnattend.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/RegistryHive.h"

#include <QCoreApplication>

namespace lufsus {

TransformPlan WindowsCustomizer::buildPlan(const Input& input, QString* error)
{
    TransformPlan plan;

    // Валидация входных данных
    if (!WindowsUnattend::validate(input.unattendOpts, error)) {
        return plan;
    }

    if (!input.imageInfo.hasInstallWim && input.isoSize == 0) {
        if (error) *error = "ISO path or size must be provided";
        return plan;
    }

    // unattend собирается один раз, со всеми включёнными пунктами.
    // Раньше здесь добавлялись три отдельных «маркерных» действия с пустым
    // содержимым: при применении они затирали бы готовый файл пустым.
    //--- Обход требований по железу (LabConfig) в unattend НЕ выражается:
    //    его делает офлайн-правка SYSTEM в boot.wim. Иначе hardware-only
    //    привёл бы к пустому autounattend.xml ---
    const bool needUnattend = input.unattendOpts.bypassOnlineAccount
        || input.unattendOpts.disableTelemetry
        || input.unattendOpts.applySkuSiPolicy;

    // 1. LabConfig (обход TPM/Secure Boot/RAM) — офлайн-правка SYSTEM в boot.wim
    if (input.unattendOpts.bypassHardwareChecks && input.imageInfo.hasBootWim) {
        addLabConfigActions(plan);
    } else if (input.unattendOpts.bypassHardwareChecks && !input.imageInfo.hasBootWim) {
        plan.warnings.append(
            QCoreApplication::translate("lufsus::WindowsCustomizer",
                "boot.wim not found: TPM/Secure Boot/RAM requirements cannot be bypassed offline"));
    }

    // 2. appraiserres.dll — всегда, как у Rufus: он отключает проверки целиком
    addAppraiserActions(plan);

    // 3. unattend со всеми пунктами OOBE/LocalAccounts/ProtectYourPC/SkuSiPolicy
    if (needUnattend) {
        addUnattendInjectionActions(plan, input.unattendOpts, input.imageInfo);
    }

    // Подсчёт общего прироста размера
    for (const TransformAction& action : plan.actions) {
        plan.estimatedSizeIncrease += estimateActionSize(action);
    }

    // Проверка размера носителя
    if (input.targetMediaSize > 0) {
        const qint64 required = input.isoSize + plan.estimatedSizeIncrease;
        if (required > input.targetMediaSize) {
            plan.warnings.append(
                QCoreApplication::translate("lufsus::WindowsCustomizer",
                    "Estimated size (%1 bytes) exceeds target media size (%2 bytes)")
                    .arg(required).arg(input.targetMediaSize));
        }
    }

    return plan;
}

void WindowsCustomizer::addLabConfigActions(TransformPlan& plan)
{
    //--- Правка выполняется привилегированным воркером на месте в boot.wim.
    //    План описывает намерение: какой WIM, какой hive, какой ключ и значения.
    //    Содержимое hive здесь не строится — это задача RegistryHive. ---
    TransformAction action;
    action.type = TransformAction::Type::PatchRegistry;
    action.wimPath = QStringLiteral("sources/boot.wim");
    action.hivePath = RegistryHive::systemHivePathInWim();
    action.hivePrefix = RegistryHive::defaultPrefix();
    action.hiveKeyPath = RegistryHive::labConfigPath();
    for (const QString& name : RegistryHive::hardwareBypassNames()) {
        RegistryDword value;
        value.name = name;
        value.value = 1;
        action.values.append(value);
    }
    plan.actions.append(action);
}

void WindowsCustomizer::addAppraiserActions(TransformPlan& plan)
{
    //--- Как у Rufus: appraiserres.dll переименовывается в .bak, а на его месте
    //    создаётся пустой файл. Иначе setup.exe распакует свой и проверки
    //    снова заработают. ---
    TransformAction renameAction;
    renameAction.type = TransformAction::Type::RenameFile;
    renameAction.targetPath = QStringLiteral("sources/appraiserres.dll");
    renameAction.newName = QStringLiteral("sources/appraiserres.bak");
    plan.actions.append(renameAction);

    TransformAction emptyAction;
    emptyAction.type = TransformAction::Type::InjectFile;
    emptyAction.targetPath = QStringLiteral("sources/appraiserres.dll");
    emptyAction.content = QByteArray();
    plan.actions.append(emptyAction);
}

void WindowsCustomizer::addUnattendInjectionActions(TransformPlan& plan,
                                                    const UnattendOptions& opts,
                                                    const WindowsImageInfo& info)
{
    QString error;
    const QByteArray unattendXml = WindowsUnattend::generate(opts, &error);
    if (unattendXml.isEmpty()) {
        plan.warnings.append(
            QCoreApplication::translate("lufsus::WindowsCustomizer",
                "Cannot generate autounattend.xml: %1").arg(error));
        return;
    }

    TransformAction action;
    action.type = TransformAction::Type::InjectUnattend;

    const bool hasPe = WindowsUnattend::hasWindowsPESection(unattendXml);
    if (info.hasBootWim && hasPe) {
        action.injectIntoBootWim = true;
        action.targetPath = QStringLiteral("Autounattend.xml"); // в корень boot.wim
        //--- Путь к WIM обязателен: unattend кладётся внутрь образа, и правку
        //    выполняет привилегированный воркер уже после распаковки ---
        action.wimPath = QStringLiteral("sources/boot.wim");
    } else {
        action.injectIntoBootWim = false;
        action.targetPath = QStringLiteral("sources/$OEM$/$$/Panther/unattend.xml");
        if (!hasPe) {
            plan.warnings.append(
                QCoreApplication::translate("lufsus::WindowsCustomizer",
                    "autounattend.xml has no <WindowsPE> section: placing in Panther folder"));
        } else if (!info.hasBootWim) {
            plan.warnings.append(
                QCoreApplication::translate("lufsus::WindowsCustomizer",
                    "boot.wim not found: autounattend.xml will be placed on the media as "
                    "sources/$OEM$/$$/Panther/unattend.xml"));
        }
    }
    action.content = unattendXml;

    plan.actions.append(action);
}

qint64 WindowsCustomizer::estimateActionSize(const TransformAction& action)
{
    switch (action.type) {
    case TransformAction::Type::InjectFile:
    case TransformAction::Type::ReplaceFile:
    case TransformAction::Type::InjectUnattend:
        return action.content.size() + 4096; // файл + overhead FS
    case TransformAction::Type::RenameFile:
        return 0; // переименование не меняет размер
    case TransformAction::Type::DeleteFile:
        return -4096; // освобождаем место (приблизительно)
    case TransformAction::Type::PatchRegistry:
        //--- Правка SYSTEM на месте почти не меняет объём: wimlib переписывает
        //    затронутые блоки. Кластер FAT32 — 32 КиБ, но берём с запасом. ---
        return 64 * 1024;
    }
    return 0;
}

quint64 WindowsCustomizer::reserveBytesFor(const QList<TransformAction>& actions)
{
    qint64 increase = 0;
    for (const TransformAction& action : actions) {
        increase += estimateActionSize(action);
    }
    if (increase <= 0) {
        return 0;
    }
    return static_cast<quint64>(increase);
}

bool WindowsCustomizer::needsWimTools(const QList<TransformAction>& actions)
{
    for (const TransformAction& action : actions) {
        if (action.type == TransformAction::Type::PatchRegistry) {
            return true;
        }
        if (action.type == TransformAction::Type::InjectUnattend && action.injectIntoBootWim) {
            return true;
        }
    }
    return false;
}

} // namespace lufsus