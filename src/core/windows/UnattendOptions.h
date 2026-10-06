#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

//--- Q_DECLARE_METATYPE определён в <QMetaType>, а QString/QStringList его
//    не подтягивают. Без этого макрос остаётся нераскрытым, и компилятор
//    читает Q_DECLARE_METATYPE(T) как объявление функции — с последующей
//    ошибкой «expected constructor, destructor, or type conversion» ---
#include <QMetaType>

namespace lufsus {

/// Параметры для генерации autounattend.xml
struct UnattendOptions
{
    bool bypassHardwareChecks = false;
    bool bypassOnlineAccount = false;
    QString localUsername = "User";
    QString localPassword;
    bool disableTelemetry = false;
    bool applySkuSiPolicy = false;
    QString systemLocale = "ru-RU";
    QString systemGeoID = "203";
    QString systemUILanguage = "ru-RU";

    bool operator==(const UnattendOptions& other) const
    {
        return bypassHardwareChecks == other.bypassHardwareChecks
            && bypassOnlineAccount == other.bypassOnlineAccount
            && localUsername == other.localUsername
            && localPassword == other.localPassword
            && disableTelemetry == other.disableTelemetry
            && applySkuSiPolicy == other.applySkuSiPolicy
            && systemLocale == other.systemLocale
            && systemGeoID == other.systemGeoID
            && systemUILanguage == other.systemUILanguage;
    }

    /// Прочитать опции из настроек приложения. Пароль не сохраняется и
    /// не читается — после перезапуска его придётся ввести заново.
    static UnattendOptions loadSettings();

    /// Сохранить опции в настройках приложения. Пароль не пишется.
    void saveSettings() const;
};

} // namespace lufsus

Q_DECLARE_METATYPE(lufsus::UnattendOptions)