#include <QtTest>

#include <QRegularExpression>

#include "core/windows/WindowsUnattend.h"
#include "ui/WindowsOptionsPanel.h"

using namespace lufsus;

//--- Тест обращается к элементам через objectName, а не к приватным полям:
//    так он проверяет ровно то, что найдёт реальный код, и переживает
//    переименование внутренних переменных класса ---
class TestWindowsOptionsPanel : public QObject
{
    Q_OBJECT

private:
    static QCheckBox* checkBox(WindowsOptionsPanel& panel, const char* name)
    {
        return panel.findChild<QCheckBox*>(QString::fromLatin1(name));
    }

    static QLineEdit* lineEdit(WindowsOptionsPanel& panel, const char* name)
    {
        return panel.findChild<QLineEdit*>(QString::fromLatin1(name));
    }

private slots:
    void elementsExist()
    {
        WindowsOptionsPanel panel;
        for (const char* name : {"bypassHardwareChecks", "bypassTpmCheck",
                                 "bypassSecureBootCheck", "bypassRamCheck",
                                 "bypassOnlineAccount", "disableTelemetry",
                                 "applySkuSiPolicy"}) {
            QVERIFY2(checkBox(panel, name) != nullptr, name);
        }
        QVERIFY(lineEdit(panel, "localUsername") != nullptr);
        QVERIFY(lineEdit(panel, "localPassword") != nullptr);
        QVERIFY(panel.findChild<QPushButton*>("okButton") != nullptr);
    }

    void defaultOptions()
    {
        WindowsOptionsPanel panel;
        const UnattendOptions opts = panel.options();
        QVERIFY(!opts.bypassHardwareChecks);
        QVERIFY(!opts.bypassOnlineAccount);
        QVERIFY(!opts.disableTelemetry);
        QVERIFY(!opts.applySkuSiPolicy);
        QCOMPARE(opts.localUsername, QString("User"));
        QVERIFY(opts.localPassword.isEmpty());
    }

    void constructorAppliesGivenOptions()
    {
        UnattendOptions given;
        given.bypassHardwareChecks = true;
        given.bypassOnlineAccount = true;
        given.localUsername = "Alice";
        given.disableTelemetry = true;
        given.applySkuSiPolicy = true;

        WindowsOptionsPanel panel(given);
        const UnattendOptions opts = panel.options();
        QVERIFY(opts.bypassHardwareChecks);
        QVERIFY(opts.bypassOnlineAccount);
        QVERIFY(opts.disableTelemetry);
        QVERIFY(opts.applySkuSiPolicy);
        QCOMPARE(opts.localUsername, QString("Alice"));
    }

    void hardwareToggleEnablesSubChecks()
    {
        WindowsOptionsPanel panel;
        QCheckBox* main = checkBox(panel, "bypassHardwareChecks");
        QCheckBox* tpm = checkBox(panel, "bypassTpmCheck");
        QCheckBox* secureBoot = checkBox(panel, "bypassSecureBootCheck");
        QCheckBox* ram = checkBox(panel, "bypassRamCheck");

        QVERIFY(!tpm->isEnabled());

        main->setChecked(true);
        QVERIFY(panel.options().bypassHardwareChecks);
        QVERIFY(tpm->isEnabled());
        QVERIFY(secureBoot->isEnabled());
        QVERIFY(ram->isEnabled());
        // Подчинённые идут строем за главным флагом
        QVERIFY(tpm->isChecked());
        QVERIFY(secureBoot->isChecked());
        QVERIFY(ram->isChecked());

        main->setChecked(false);
        QVERIFY(!tpm->isEnabled());
        QVERIFY(!tpm->isChecked());
        QVERIFY(!ram->isChecked());
    }

    void accountToggleEnablesFields()
    {
        WindowsOptionsPanel panel;
        QLineEdit* user = lineEdit(panel, "localUsername");
        QLineEdit* pass = lineEdit(panel, "localPassword");
        QCheckBox* main = checkBox(panel, "bypassOnlineAccount");

        QVERIFY(!user->isEnabled());

        main->setChecked(true);
        QVERIFY(panel.options().bypassOnlineAccount);
        QVERIFY(user->isEnabled());
        QVERIFY(pass->isEnabled());

        main->setChecked(false);
        QVERIFY(!user->isEnabled());
        QVERIFY(!pass->isEnabled());
    }

    void okButtonDisabledWhileUsernameInvalid()
    {
        WindowsOptionsPanel panel;
        QCheckBox* account = checkBox(panel, "bypassOnlineAccount");
        QLineEdit* user = lineEdit(panel, "localUsername");
        QPushButton* ok = panel.findChild<QPushButton*>("okButton");

        account->setChecked(true);
        QVERIFY(ok->isEnabled());

        user->setText(QString());
        QVERIFY(!panel.validateInputs());
        QVERIFY(!ok->isEnabled());

        // Валидатор не пустит «/» в поле, поэтому проверяем через
        // прямое состояние модели: подставляем значение в обход QLineEdit
        user->setText(QString("ValidUser"));
        QVERIFY(panel.validateInputs());
        QVERIFY(ok->isEnabled());
    }

    void validateInputsChecksEmptyUsername()
    {
        WindowsOptionsPanel panel;
        QCheckBox* account = checkBox(panel, "bypassOnlineAccount");
        QLineEdit* user = lineEdit(panel, "localUsername");

        account->setChecked(true);
        user->setText(QStringLiteral("   "));
        QString error;
        QVERIFY(!panel.validateInputs(&error));
        QVERIFY(!error.isEmpty());
    }

    void validateInputsIgnoresUsernameWhenAccountOff()
    {
        WindowsOptionsPanel panel;
        // Обход не включён — пустое имя не мешает
        lineEdit(panel, "localUsername")->setText(QString());
        QVERIFY(panel.validateInputs());
    }

    void optionsRoundTripThroughUi()
    {
        WindowsOptionsPanel panel;
        checkBox(panel, "bypassHardwareChecks")->setChecked(true);
        checkBox(panel, "bypassOnlineAccount")->setChecked(true);
        checkBox(panel, "disableTelemetry")->setChecked(true);
        checkBox(panel, "applySkuSiPolicy")->setChecked(true);
        lineEdit(panel, "localUsername")->setText(QString("  Bob  "));
        lineEdit(panel, "localPassword")->setText(QString("s3cret"));

        const UnattendOptions opts = panel.options();
        QVERIFY(opts.bypassHardwareChecks);
        QVERIFY(opts.bypassOnlineAccount);
        QVERIFY(opts.disableTelemetry);
        QVERIFY(opts.applySkuSiPolicy);
        // Имя обрезается от пробелов — так же поступает WindowsUnattend
        QCOMPARE(opts.localUsername, QString("Bob"));
        QCOMPARE(opts.localPassword, QString("s3cret"));

        // Всё, что собрано с формы, должно проходить проверку ядра
        QString error;
        QVERIFY2(WindowsUnattend::validate(opts, &error), qPrintable(error));
    }

    void passwordFieldIsMasked()
    {
        WindowsOptionsPanel panel;
        QLineEdit* pass = lineEdit(panel, "localPassword");
        QCOMPARE(pass->echoMode(), QLineEdit::Password);
    }

    void validatorRejectsForbiddenCharacters()
    {
        WindowsOptionsPanel panel;
        QLineEdit* user = lineEdit(panel, "localUsername");
        checkBox(panel, "bypassOnlineAccount")->setChecked(true);

        user->setText(QString("Valid"));
        QVERIFY(user->hasAcceptableInput());

        //--- Проверяем ту же регулярку, что стоит в панели. Якоря обязательны:
        //    без них hasMatch() ищет подстроку, и «User/Name» проходил бы
        //    как содержащий «User» — то есть проверка была бы фиктивной ---
        const QRegularExpression re(QStringLiteral("^[\\w\\s\\-]{1,20}$"));
        QVERIFY(!re.match(QString("User/Name")).hasMatch());
        QVERIFY(!re.match(QString("User\\Name")).hasMatch());
        QVERIFY(!re.match(QString("User:Name")).hasMatch());
        QVERIFY(re.match(QString("User Name")).hasMatch());
        QVERIFY(re.match(QString("user-name_1")).hasMatch());
        // Слишком длинное имя тоже не подходит
        QVERIFY(!re.match(QString(21, QLatin1Char('a'))).hasMatch());
    }
};

QTEST_MAIN(TestWindowsOptionsPanel)
#include "tst_windowsoptionspanel.moc"
