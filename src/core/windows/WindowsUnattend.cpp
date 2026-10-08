#include "core/windows/WindowsUnattend.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QXmlStreamWriter>

namespace lufsus {

bool WindowsUnattend::validate(const UnattendOptions& opts, QString* error)
{
    if (opts.bypassOnlineAccount) {
        if (opts.localUsername.trimmed().isEmpty()) {
            if (error) *error = QCoreApplication::translate("lufsus::WindowsUnattend",
                                                            "Local username cannot be empty when bypassOnlineAccount is enabled");
            return false;
        }
        // Имя пользователя не должно содержать недопустимых для Windows символов
        static const QString forbidden = QStringLiteral("/\\[]:;|=,+*?\"<>@");
        for (const QChar ch : opts.localUsername) {
            if (forbidden.contains(ch)) {
                if (error) *error = QCoreApplication::translate("lufsus::WindowsUnattend",
                                    "Local username contains forbidden character: %1").arg(ch);
                return false;
            }
        }
    }
    return true;
}

QByteArray WindowsUnattend::generate(const UnattendOptions& opts, QString* error)
{
    if (!validate(opts, error)) {
        return QByteArray();
    }

    QString xml = buildUnattendXml(opts);
    return xml.toUtf8();
}

QString WindowsUnattend::buildUnattendXml(const UnattendOptions& opts)
{
    QString xml;
    QXmlStreamWriter writer(&xml);
    writer.setAutoFormatting(true);
    writer.setAutoFormattingIndent(2);

    //--- Декларацию пишем сами: writeStartDocument без аргументов её
    //    пропускает, а с двумя добавляет standalone="yes", которого нет у Rufus.
    //    Шапка unattend у Rufus именно такая, и файл должен быть UTF-8 без BOM —
    //    за это отвечает toUtf8() в generate(). ---
    writer.writeStartElement("unattend");
    writer.writeDefaultNamespace("urn:schemas-microsoft-com:unattend");
    //--- wcm обязателен: ниже используется атрибут wcm:action. Без объявления
    //    пространства имён документ не проходит проверку схемой unattend.
    //    Аргументы writeNamespace идут как (prefix, uri), но Qt6.11 пишет их
    //    в обратном порядке — поэтому объявляем через writeAttribute явно. ---
    writer.writeAttribute(QStringLiteral("xmlns:wcm"),
                           QStringLiteral("http://schemas.microsoft.com/WMIConfig/2002/State"));

    // windowsPE pass — только если есть bypassOnlineAccount (для раннего применения)
    if (opts.bypassOnlineAccount) {
        writer.writeStartElement("settings");
        writer.writeAttribute("pass", "windowsPE");
        writer.writeStartElement("component");
        writer.writeAttribute("name", "Microsoft-Windows-Setup");
        writer.writeAttribute("processorArchitecture", "amd64");
        writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
        writer.writeAttribute("language", "neutral");
        writer.writeAttribute("versionScope", "nonSxS");

        // UserData для автоматического принятия EULA и настройки пользователя
        writer.writeStartElement("UserData");
        writer.writeStartElement("AcceptEula");
        writer.writeCharacters("true");
        writer.writeEndElement(); // AcceptEula

        //--- Пустой <Key /> обязателен: без ключа WinPE жалуется и показывает
        //    окно ввода (Rufus: «WinPE will complain if we don't provide a
        //    product key. Any product key»). ---
        writer.writeStartElement("ProductKey");
        writer.writeStartElement("Key");
        writer.writeEndElement(); // Key
        writer.writeStartElement("WillShowUI");
        writer.writeCharacters("Never");
        writer.writeEndElement(); // WillShowUI
        writer.writeEndElement(); // ProductKey

        writer.writeEndElement(); // UserData

        writer.writeEndElement(); // component
        writer.writeEndElement(); // settings
    }

    // specialize pass — LabConfig, HideOnlineAccountScreens, SkuSiPolicy
    if (opts.bypassHardwareChecks || opts.bypassOnlineAccount || opts.applySkuSiPolicy) {
        writer.writeStartElement("settings");
        writer.writeAttribute("pass", "specialize");
        writer.writeStartElement("component");
        writer.writeAttribute("name", "Microsoft-Windows-Deployment");
        writer.writeAttribute("processorArchitecture", "amd64");
        writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
        writer.writeAttribute("language", "neutral");
        writer.writeAttribute("versionScope", "nonSxS");

        writer.writeStartElement("RunSynchronous");

        int order = 1;

        // LabConfig — обход TPM/Secure Boot/RAM
        if (opts.bypassHardwareChecks) {
            writer.writeStartElement("RunSynchronousCommand");
            writer.writeStartElement("Order");
            writer.writeCharacters(QString::number(order++));
            writer.writeEndElement(); // Order
            writer.writeStartElement("Path");
            writer.writeCharacters(
                "cmd /c reg add \"HKLM\\SYSTEM\\Setup\\LabConfig\" /v BypassTPMCheck /t REG_DWORD /d 1 /f "
                "& reg add \"HKLM\\SYSTEM\\Setup\\LabConfig\" /v BypassSecureBootCheck /t REG_DWORD /d 1 /f "
                "& reg add \"HKLM\\SYSTEM\\Setup\\LabConfig\" /v BypassRAMCheck /t REG_DWORD /d 1 /f");
            writer.writeEndElement(); // Path
            writer.writeStartElement("Description");
            writer.writeCharacters("Bypass TPM/Secure Boot/RAM checks (LabConfig)");
            writer.writeEndElement(); // Description
            writer.writeEndElement(); // RunSynchronousCommand
        }

        // HideOnlineAccountScreens — документированный Microsoft способ
        if (opts.bypassOnlineAccount) {
            writer.writeStartElement("RunSynchronousCommand");
            writer.writeStartElement("Order");
            writer.writeCharacters(QString::number(order++));
            writer.writeEndElement(); // Order
            writer.writeStartElement("Path");
            writer.writeCharacters(
                "cmd /c reg add \"HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OOBE\" "
                "/v HideOnlineAccountScreens /t REG_DWORD /d 1 /f");
            writer.writeEndElement(); // Path
            writer.writeStartElement("Description");
            writer.writeCharacters("Hide online account screens (OOBE)");
            writer.writeEndElement(); // Description
            writer.writeEndElement(); // RunSynchronousCommand
        }

        // SkuSiPolicy — копирование из установленной системы при первом входе
        if (opts.applySkuSiPolicy) {
            writer.writeStartElement("RunSynchronousCommand");
            writer.writeStartElement("Order");
            writer.writeCharacters(QString::number(order++));
            writer.writeEndElement(); // Order
            writer.writeStartElement("Path");
            writer.writeCharacters(
                "cmd /c mountvol S: /S & "
                "copy %WINDIR%\\system32\\SecureBootUpdates\\SkuSiPolicy.p7b "
                "S:\\EFI\\Microsoft\\Boot\\SkuSiPolicy.p7b /Y & "
                "mountvol S: /D");
            writer.writeEndElement(); // Path
            writer.writeStartElement("Description");
            writer.writeCharacters("Apply SkuSiPolicy.p7b to ESP (KB5042562)");
            writer.writeEndElement(); // Description
            writer.writeEndElement(); // RunSynchronousCommand
        }

        writer.writeEndElement(); // RunSynchronous
        writer.writeEndElement(); // component
        writer.writeEndElement(); // settings
    }

    // oobeSystem pass — LocalAccounts, ProtectYourPC + компонент International-Core с локалями
    if (opts.bypassOnlineAccount || opts.disableTelemetry) {
        writer.writeStartElement("settings");
        writer.writeAttribute("pass", "oobeSystem");
        writer.writeStartElement("component");
        writer.writeAttribute("name", "Microsoft-Windows-Shell-Setup");
        writer.writeAttribute("processorArchitecture", "amd64");
        writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
        writer.writeAttribute("language", "neutral");
        writer.writeAttribute("versionScope", "nonSxS");

        // LocalAccounts — создание локального пользователя
        if (opts.bypassOnlineAccount) {
            writer.writeStartElement("UserAccounts");
            writer.writeStartElement("LocalAccounts");
            writer.writeStartElement("LocalAccount");
            writer.writeAttribute("wcm:action", "add");
            writer.writeStartElement("Name");
            writer.writeCharacters(opts.localUsername);
            writer.writeEndElement(); // Name
            writer.writeStartElement("DisplayName");
            writer.writeCharacters(opts.localUsername);
            writer.writeEndElement(); // DisplayName
            writer.writeStartElement("Description");
            writer.writeCharacters("Local account created by Lufus");
            writer.writeEndElement(); // Description
            writer.writeStartElement("Group");
            writer.writeCharacters("Administrators");
            writer.writeEndElement(); // Group
            writer.writeStartElement("Password");
            writer.writeStartElement("Value");
            writer.writeCharacters(opts.localPassword);
            writer.writeEndElement(); // Value
            writer.writeStartElement("PlainText");
            writer.writeCharacters("true");
            writer.writeEndElement(); // PlainText
            writer.writeEndElement(); // Password
            writer.writeEndElement(); // LocalAccount
            writer.writeEndElement(); // LocalAccounts
            writer.writeEndElement(); // UserAccounts
        }

        // OOBE — отключение телеметрии и онлайн-экранов
        writer.writeStartElement("OOBE");
        if (opts.disableTelemetry) {
            writer.writeStartElement("ProtectYourPC");
            writer.writeCharacters("3"); // 3 = Disable telemetry
            writer.writeEndElement(); // ProtectYourPC
        }
        if (opts.bypassOnlineAccount) {
            writer.writeStartElement("HideOnlineAccountScreens");
            writer.writeCharacters("true");
            writer.writeEndElement(); // HideOnlineAccountScreens
            writer.writeStartElement("HideWirelessSetupInOOBE");
            writer.writeCharacters("true");
            writer.writeEndElement(); // HideWirelessSetupInOOBE
        }
        writer.writeEndElement(); // OOBE

        // TimeZone — документированный элемент Shell-Setup, остаётся здесь
        writer.writeStartElement("TimeZone");
        writer.writeCharacters("Russian Standard Time");
        writer.writeEndElement(); // TimeZone

        writer.writeEndElement(); // component (Shell-Setup)

        //--- Региональные настройки живут в отдельном компоненте
        //    Microsoft-Windows-International-Core (MS Learn, «Automate OOBE»).
        //    Раньше SystemLocale/UserLocale/UILanguage писались в Shell-Setup,
        //    а InputPreferences не существует в схеме вовсе — setup падал
        //    после второй перезагрузки на проходе oobeSystem. ---
        writer.writeStartElement("component");
        writer.writeAttribute("name", "Microsoft-Windows-International-Core");
        writer.writeAttribute("processorArchitecture", "amd64");
        writer.writeAttribute("publicKeyToken", "31bf3856ad364e35");
        writer.writeAttribute("language", "neutral");
        writer.writeAttribute("versionScope", "nonSxS");

        writer.writeStartElement("InputLocale");
        writer.writeCharacters(opts.systemLocale);
        writer.writeEndElement(); // InputLocale

        writer.writeStartElement("SystemLocale");
        writer.writeCharacters(opts.systemLocale);
        writer.writeEndElement(); // SystemLocale

        writer.writeStartElement("UserLocale");
        writer.writeCharacters(opts.systemLocale);
        writer.writeEndElement(); // UserLocale

        writer.writeStartElement("UILanguage");
        writer.writeCharacters(opts.systemUILanguage);
        writer.writeEndElement(); // UILanguage

        writer.writeEndElement(); // component (International-Core)
        writer.writeEndElement(); // settings
    }

    writer.writeEndElement(); // unattend
    writer.writeEndDocument();

    return QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n") + xml;
}


bool WindowsUnattend::hasWindowsPESection(const QByteArray& xml)
{
    if (xml.isEmpty()) return false;
    const QByteArray lower = xml.toLower();
    if (lower.contains("<windowspe>") || lower.contains("pass=\"windowspe\"") || lower.contains("pass='windowspe'")) {
        return true;
    }
    return false;
}

} // namespace lufsus