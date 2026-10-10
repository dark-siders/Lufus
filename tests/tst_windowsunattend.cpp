#include <QtTest>

#include <QRegularExpression>
#include <QXmlStreamReader>

#include "core/windows/WindowsUnattend.h"

using namespace lufsus;

class TestWindowsUnattend : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() {}

    void validateEmptyUsername()
    {
        UnattendOptions opts;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "";
        QString error;
        QVERIFY(!WindowsUnattend::validate(opts, &error));
        QVERIFY(error.contains("empty"));
    }

    void validateValidUsername()
    {
        UnattendOptions opts;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "TestUser";
        opts.localPassword = "pass123";
        QString error;
        QVERIFY(WindowsUnattend::validate(opts, &error));
        QVERIFY(error.isEmpty());
    }

    void validateForbiddenCharsInUsername()
    {
        UnattendOptions opts;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "User/Name";
        QString error;
        QVERIFY(!WindowsUnattend::validate(opts, &error));
        QVERIFY(error.contains("forbidden"));
    }

    void generateBasic()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = true;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "TestUser";
        opts.localPassword = "Secret123";
        opts.disableTelemetry = true;
        opts.applySkuSiPolicy = true;
        opts.systemLocale = "ru-RU";

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        QString xmlStr = QString::fromUtf8(xml);
        QVERIFY(xmlStr.contains("<?xml version=\"1.0\" encoding=\"utf-8\"?>"));
        //--- Корневой элемент несёт два пространства имён: основное и wcm.
        //    Проверяем по отдельности, а не строкой целиком: раньше wcm не был
        //    объявлен вовсе, и unattend не проходил схему ---
        QVERIFY(xmlStr.contains("<unattend xmlns=\"urn:schemas-microsoft-com:unattend\""));
        QVERIFY(xmlStr.contains("xmlns:wcm=\"http://schemas.microsoft.com/WMIConfig/2002/State\""));
        QVERIFY(xmlStr.contains("</unattend>"));
    }

    void generateHardwareBypassOnly()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = true;
        opts.bypassOnlineAccount = false;
        opts.disableTelemetry = false;
        opts.applySkuSiPolicy = false;

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        const QString xmlStr = QString::fromUtf8(xml);
        //--- Обход требований по железу делается офлайн-правкой SYSTEM в boot.wim
        //    (как у Rufus), а НЕ через specialize. RunSynchronousCommand в этом
        //    проходе роняет установку на Windows 11 24H2 («компьютер неожиданно
        //    перезагрузился»), поэтому в unattend его быть не должно ---
        QVERIFY(!xmlStr.contains("BypassTPMCheck"));
        QVERIFY(!xmlStr.contains("RunSynchronousCommand"));
        QVERIFY(!xmlStr.contains("specialize"));
        QVERIFY(!xmlStr.contains("LocalAccounts"));
        QVERIFY(xmlStr.contains("<unattend"));
    }

    void generateOnlineAccountBypassOnly()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = false;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "LocalUser";
        opts.localPassword = "pass";
        opts.disableTelemetry = true;
        opts.applySkuSiPolicy = false;

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        QString xmlStr = QString::fromUtf8(xml);
        QVERIFY(xmlStr.contains("HideOnlineAccountScreens"));
        QVERIFY(xmlStr.contains("LocalAccounts"));
        QVERIFY(xmlStr.contains("LocalUser"));
        QVERIFY(xmlStr.contains("ProtectYourPC"));
        QVERIFY(xmlStr.contains("3"));
    }

    void generateSkuSiPolicyOnly()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = false;
        opts.bypassOnlineAccount = false;
        opts.disableTelemetry = false;
        opts.applySkuSiPolicy = true;

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        QString xmlStr = QString::fromUtf8(xml);
        QVERIFY(xmlStr.contains("SkuSiPolicy"));
        QVERIFY(xmlStr.contains("mountvol"));
        QVERIFY(xmlStr.contains("SecureBootUpdates"));
    }

    void xmlEscaping()
    {
        UnattendOptions opts;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "User&Name";
        opts.localPassword = "Pass\"word";
        opts.disableTelemetry = false;

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        QString xmlStr = QString::fromUtf8(xml);
        //--- Экранирует сам QXmlStreamWriter. Раньше поверх него стояла ручная
        //    замена сущностей, и получалось User&amp;amp;Name — Windows получил
        //    бы имя «User&amp;Name» вместо «User&Name» ---
        QVERIFY(xmlStr.contains("User&amp;Name"));
        // Кавычка в текстовом узле — законная сущность &quot;
        QVERIFY(xmlStr.contains("Pass&quot;word"));
        // Двойного экранирования быть не должно
        QVERIFY(!xmlStr.contains("User&amp;amp;Name"));
        QVERIFY(!xmlStr.contains("&amp;quot;"));
        // Сырой & в тексте недопустим
        QVERIFY(!xmlStr.contains("User&Name"));
    }

    void xmlIsWellFormed()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = true;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "User&Name";
        opts.localPassword = "p\"a&ss<word>";
        opts.disableTelemetry = true;
        opts.applySkuSiPolicy = true;

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        //--- Разбираем результат обратно: раньше XML-декларация писалась
        //    дважды (writeStartDocument + ручная префиксация), и документ
        //    не проходил даже простой разбор ---
        QXmlStreamReader reader(xml);
        QString errMsg;
        int line = 0, col = 0;
        while (!reader.atEnd()) {
            reader.readNext();
            if (reader.hasError()) {
                errMsg = reader.errorString();
                line = reader.lineNumber();
                col = reader.columnNumber();
                break;
            }
        }
        QVERIFY2(!reader.hasError(), qPrintable(errMsg));
        QVERIFY2(errMsg.isEmpty(), qPrintable(errMsg));
        Q_UNUSED(line)
        Q_UNUSED(col)

        // Ровно одна декларация
        const QString xmlStr = QString::fromUtf8(xml);
        QCOMPARE(xmlStr.count(QStringLiteral("<?xml")), 1);
        // Пространство имён wcm объявлено — иначе wcm:action невалиден
        QVERIFY(xmlStr.contains(QStringLiteral("xmlns:wcm")));
    }

    void xmlStructure()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = true;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "User";
        opts.localPassword = "pass";

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));

        QString xmlStr = QString::fromUtf8(xml);
        int posPE = xmlStr.indexOf("windowsPE");
        int posSpec = xmlStr.indexOf("specialize");
        int posOobe = xmlStr.indexOf("oobeSystem");
        QVERIFY(posPE >= 0);
        QVERIFY(posSpec >= 0);
        QVERIFY(posOobe >= 0);
        QVERIFY(posPE < posSpec);
        QVERIFY(posSpec < posOobe);
    }

    //--- Регрессия фикса oobeSystem (2026-10-08): локали обязаны жить в
    //    отдельном компоненте Microsoft-Windows-International-Core, а не в
    //    Shell-Setup; элементы, которых нет в схеме Win11, — не должны
    //    встречаться вовсе; windowsPE обязан нести пустой <Key />. ---
    void localeComponentStructure()
    {
        UnattendOptions opts;
        opts.bypassHardwareChecks = true;
        opts.bypassOnlineAccount = true;
        opts.localUsername = "User";
        opts.localPassword = "pass";
        opts.disableTelemetry = true;
        opts.systemLocale = "ru-RU";
        opts.systemUILanguage = "ru-RU";

        QString error;
        QByteArray xml = WindowsUnattend::generate(opts, &error);
        QVERIFY2(xml.size() > 0, qPrintable(error));
        const QString xmlStr = QString::fromUtf8(xml);

        // Отсутствуют в схеме Win11 / вне паритета с Rufus
        QVERIFY(!xmlStr.contains("InputPreferences"));
        QVERIFY(!xmlStr.contains("StartPanelOff"));
        QVERIFY(!xmlStr.contains("HideLocalAccountScreen"));

        // windowsPE: пустой ключ обязателен, иначе WinPE показывает окно ввода
        QVERIFY(xmlStr.contains(QRegularExpression("<Key\\s*/>")));

        // Разбираем проход oobeSystem
        const int oobeStart = xmlStr.indexOf("oobeSystem");
        QVERIFY(oobeStart >= 0);
        const int oobeEnd = xmlStr.indexOf("</settings>", oobeStart);
        QVERIFY(oobeEnd > oobeStart);
        const QString oobe = xmlStr.mid(oobeStart, oobeEnd - oobeStart);

        const int shell = oobe.indexOf("Microsoft-Windows-Shell-Setup");
        const int intl = oobe.indexOf("Microsoft-Windows-International-Core");
        QVERIFY(shell >= 0);
        QVERIFY(intl > shell);

        // Локалей не должно быть в пределах Shell-Setup (до International-Core)
        const QString shellSection = oobe.mid(shell, intl - shell);
        QVERIFY(!shellSection.contains("<InputLocale>"));
        QVERIFY(!shellSection.contains("<SystemLocale>"));
        QVERIFY(!shellSection.contains("<UserLocale>"));
        QVERIFY(!shellSection.contains("<UILanguage>"));

        // А в International-Core — должны быть все четыре
        const QString intlSection = oobe.mid(intl);
        QVERIFY(intlSection.contains("<InputLocale>ru-RU</InputLocale>"));
        QVERIFY(intlSection.contains("<SystemLocale>ru-RU</SystemLocale>"));
        QVERIFY(intlSection.contains("<UserLocale>ru-RU</UserLocale>"));
        QVERIFY(intlSection.contains("<UILanguage>ru-RU</UILanguage>"));
    }
};

QTEST_MAIN(TestWindowsUnattend)
#include "tst_windowsunattend.moc"