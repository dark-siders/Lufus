//--- Сохранение опций Windows-модификаций в настройках приложения ---
#include "core/windows/UnattendOptions.h"

#include <QSettings>

namespace lufsus {

namespace {

/// Ключи хранятся в общей группе настроек lufus. Пароль сюда не пишется
/// никогда: он живёт только в памяти до конца записи, иначе он остался бы
/// в конфиге на диске.
constexpr const char *kGroup = "windows";

constexpr const char *kBypassHardware = "bypassHardwareChecks";
constexpr const char *kBypassAccount = "bypassOnlineAccount";
constexpr const char *kUsername = "localUsername";
constexpr const char *kDisableTelemetry = "disableTelemetry";
constexpr const char *kSkuSiPolicy = "applySkuSiPolicy";
constexpr const char *kLocale = "systemLocale";
constexpr const char *kGeoId = "systemGeoID";
constexpr const char *kUiLanguage = "systemUILanguage";

}  // namespace

UnattendOptions UnattendOptions::loadSettings()
{
    UnattendOptions options;
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kGroup));

    options.bypassHardwareChecks = settings.value(QLatin1String(kBypassHardware), options.bypassHardwareChecks).toBool();
    options.bypassOnlineAccount = settings.value(QLatin1String(kBypassAccount), options.bypassOnlineAccount).toBool();
    options.disableTelemetry = settings.value(QLatin1String(kDisableTelemetry), options.disableTelemetry).toBool();
    options.applySkuSiPolicy = settings.value(QLatin1String(kSkuSiPolicy), options.applySkuSiPolicy).toBool();
    options.localUsername = settings.value(QLatin1String(kUsername), options.localUsername).toString();
    options.systemLocale = settings.value(QLatin1String(kLocale), options.systemLocale).toString();
    options.systemGeoID = settings.value(QLatin1String(kGeoId), options.systemGeoID).toString();
    options.systemUILanguage = settings.value(QLatin1String(kUiLanguage), options.systemUILanguage).toString();

    settings.endGroup();
    //--- localPassword намеренно не читается: см. kGroup ---
    options.localPassword.clear();
    return options;
}

void UnattendOptions::saveSettings() const
{
    QSettings settings;
    settings.beginGroup(QString::fromLatin1(kGroup));

    settings.setValue(QLatin1String(kBypassHardware), bypassHardwareChecks);
    settings.setValue(QLatin1String(kBypassAccount), bypassOnlineAccount);
    settings.setValue(QLatin1String(kDisableTelemetry), disableTelemetry);
    settings.setValue(QLatin1String(kSkuSiPolicy), applySkuSiPolicy);
    settings.setValue(QLatin1String(kUsername), localUsername);
    settings.setValue(QLatin1String(kLocale), systemLocale);
    settings.setValue(QLatin1String(kGeoId), systemGeoID);
    settings.setValue(QLatin1String(kUiLanguage), systemUILanguage);

    settings.endGroup();
    //--- Пароль не сохраняем: только на время записи ---
}

}  // namespace lufsus
