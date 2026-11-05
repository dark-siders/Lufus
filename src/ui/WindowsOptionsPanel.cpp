#include "ui/WindowsOptionsPanel.h"

#include <QFormLayout>
#include <QMessageBox>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include "core/windows/WindowsUnattend.h"

namespace lufus {

WindowsOptionsPanel::WindowsOptionsPanel(const UnattendOptions& options, QWidget* parent,
                                         bool windowsToGo)
    : QDialog(parent)
    , initialOptions_(options)
{
    setWindowTitle(tr("Customize Windows installation?"));
    setMinimumWidth(480);
    setModal(true);

    setupUi();
    applyOptionsToUi();
    updateUiState();

    //--- Windows To Go не запускает Windows Setup: обход проверок TPM/Secure
    //    Boot/RAM (LabConfig в boot.wim) и SkuSiPolicy к применённому образу
    //    неприменимы — оставляем только учётную запись и телеметрию. ---
    if (windowsToGo) {
        setWindowTitle(tr("Windows To Go: first start"));
        hardwareGroup_->setVisible(false);
        skuGroup_->setVisible(false);
    }
}

UnattendOptions WindowsOptionsPanel::options() const
{
    return collectOptions();
}

void WindowsOptionsPanel::setupUi()
{
    auto* mainLayout = new QVBoxLayout(this);

    //--- Обход проверок оборудования: три подчинённых пункта ---
    hardwareGroup_ = new QGroupBox(tr("Remove requirements"), this);
    hardwareGroup_->setObjectName(QStringLiteral("hardwareGroup"));
    auto* hardwareLayout = new QVBoxLayout(hardwareGroup_);

    bypassHardwareChecksBox_ = new QCheckBox(tr("Remove TPM / Secure Boot / RAM requirements"), hardwareGroup_);
    bypassHardwareChecksBox_->setObjectName(QStringLiteral("bypassHardwareChecks"));
    hardwareLayout->addWidget(bypassHardwareChecksBox_);

    bypassTpmCheckBox_ = new QCheckBox(tr("Remove TPM 2.0 check"), hardwareGroup_);
    bypassTpmCheckBox_->setObjectName(QStringLiteral("bypassTpmCheck"));
    bypassTpmCheckBox_->setContentsMargins(20, 0, 0, 0);
    hardwareLayout->addWidget(bypassTpmCheckBox_);

    bypassSecureBootCheckBox_ = new QCheckBox(tr("Remove Secure Boot check"), hardwareGroup_);
    bypassSecureBootCheckBox_->setObjectName(QStringLiteral("bypassSecureBootCheck"));
    bypassSecureBootCheckBox_->setContentsMargins(20, 0, 0, 0);
    hardwareLayout->addWidget(bypassSecureBootCheckBox_);

    bypassRamCheckBox_ = new QCheckBox(tr("Remove 4GB+ RAM requirement"), hardwareGroup_);
    bypassRamCheckBox_->setObjectName(QStringLiteral("bypassRamCheck"));
    bypassRamCheckBox_->setContentsMargins(20, 0, 0, 0);
    hardwareLayout->addWidget(bypassRamCheckBox_);

    mainLayout->addWidget(hardwareGroup_);

    //--- Локальная учётная запись вместо учётной записи Microsoft ---
    accountGroup_ = new QGroupBox(tr("Create local account"), this);
    accountGroup_->setObjectName(QStringLiteral("accountGroup"));
    auto* accountLayout = new QVBoxLayout(accountGroup_);

    bypassOnlineAccountBox_ = new QCheckBox(tr("Skip online account requirement (OOBE)"), accountGroup_);
    bypassOnlineAccountBox_->setObjectName(QStringLiteral("bypassOnlineAccount"));
    accountLayout->addWidget(bypassOnlineAccountBox_);

    auto* formLayout = new QFormLayout;
    usernameLabel_ = new QLabel(tr("Username:"), accountGroup_);
    localUsernameEdit_ = new QLineEdit(accountGroup_);
    localUsernameEdit_->setObjectName(QStringLiteral("localUsername"));
    localUsernameEdit_->setPlaceholderText(tr("Username"));
    localUsernameEdit_->setMaxLength(20);
    // Только буквы, цифры, пробел, дефис и подчёркивание — этого же ждёт
    // WindowsUnattend::validate, дублирую правило ради живого отказа в UI.
    //--- Якоря обязательны: QRegularExpressionValidator проверяет частичное
    //    совпадение, и без них «User/Name» прошло бы как содержащее «User» ---
    localUsernameEdit_->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[\\w\\s\\-]{1,20}$")), localUsernameEdit_));

    passwordLabel_ = new QLabel(tr("Password:"), accountGroup_);
    localPasswordEdit_ = new QLineEdit(accountGroup_);
    localPasswordEdit_->setObjectName(QStringLiteral("localPassword"));
    localPasswordEdit_->setPlaceholderText(tr("Password (optional)"));
    localPasswordEdit_->setEchoMode(QLineEdit::Password);
    localPasswordEdit_->setMaxLength(127);

    formLayout->addRow(usernameLabel_, localUsernameEdit_);
    formLayout->addRow(passwordLabel_, localPasswordEdit_);
    accountLayout->addLayout(formLayout);

    mainLayout->addWidget(accountGroup_);

    //--- Телеметрия ---
    telemetryGroup_ = new QGroupBox(tr("Privacy & Telemetry"), this);
    telemetryGroup_->setObjectName(QStringLiteral("telemetryGroup"));
    auto* telemetryLayout = new QVBoxLayout(telemetryGroup_);

    disableTelemetryBox_ = new QCheckBox(tr("Disable data collection (ProtectYourPC=3)"), telemetryGroup_);
    disableTelemetryBox_->setObjectName(QStringLiteral("disableTelemetry"));
    telemetryLayout->addWidget(disableTelemetryBox_);

    mainLayout->addWidget(telemetryGroup_);

    //--- SkuSiPolicy ---
    skuGroup_ = new QGroupBox(tr("Secure Boot policy"), this);
    skuGroup_->setObjectName(QStringLiteral("skuGroup"));
    auto* skuLayout = new QVBoxLayout(skuGroup_);

    applySkuSiPolicyBox_ = new QCheckBox(tr("Apply SkuSiPolicy.p7b at first logon (KB5042562)"), skuGroup_);
    applySkuSiPolicyBox_->setObjectName(QStringLiteral("applySkuSiPolicy"));
    skuLayout->addWidget(applySkuSiPolicyBox_);

    mainLayout->addWidget(skuGroup_);

    //--- Кнопки ---
    buttonBox_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    okButton_ = buttonBox_->button(QDialogButtonBox::Ok);
    okButton_->setObjectName(QStringLiteral("okButton"));
    okButton_->setText(tr("OK"));
    buttonBox_->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    mainLayout->addWidget(buttonBox_);

    connect(bypassHardwareChecksBox_, &QCheckBox::toggled,
            this, &WindowsOptionsPanel::onBypassHardwareChecksToggled);
    connect(bypassOnlineAccountBox_, &QCheckBox::toggled,
            this, &WindowsOptionsPanel::onBypassOnlineAccountToggled);
    connect(localUsernameEdit_, &QLineEdit::textChanged, this, &WindowsOptionsPanel::onAnyFieldChanged);
    connect(localPasswordEdit_, &QLineEdit::textChanged, this, &WindowsOptionsPanel::onAnyFieldChanged);
    connect(buttonBox_, &QDialogButtonBox::accepted, this, &WindowsOptionsPanel::onAccepted);
    connect(buttonBox_, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void WindowsOptionsPanel::applyOptionsToUi()
{
    const UnattendOptions opts = initialOptions_;

    //--- Чекбоксы выставляем блоком сигналов: updateUiState поднимет их
    //    по главному флагу и сам включит/выключит, а лишние сигналы
    //    на каждом setChecked не нужны ---
    const QList<QWidget*> all = {bypassHardwareChecksBox_, bypassTpmCheckBox_,
                                 bypassSecureBootCheckBox_, bypassRamCheckBox_,
                                 bypassOnlineAccountBox_, disableTelemetryBox_,
                                 applySkuSiPolicyBox_};
    for (QWidget* w : all) {
        w->blockSignals(true);
    }

    bypassHardwareChecksBox_->setChecked(opts.bypassHardwareChecks);
    //--- Подчинённые чекбоксы отражают общий флаг обхода: отдельного значения
    //    у них нет, Rufus тоже пишет три ключа LabConfig вместе ---
    bypassTpmCheckBox_->setChecked(opts.bypassHardwareChecks);
    bypassSecureBootCheckBox_->setChecked(opts.bypassHardwareChecks);
    bypassRamCheckBox_->setChecked(opts.bypassHardwareChecks);

    bypassOnlineAccountBox_->setChecked(opts.bypassOnlineAccount);
    disableTelemetryBox_->setChecked(opts.disableTelemetry);
    applySkuSiPolicyBox_->setChecked(opts.applySkuSiPolicy);
    localUsernameEdit_->setText(opts.localUsername);
    localPasswordEdit_->setText(opts.localPassword);

    for (QWidget* w : all) {
        w->blockSignals(false);
    }
}

void WindowsOptionsPanel::onBypassHardwareChecksToggled(bool checked)
{
    Q_UNUSED(checked)
    updateUiState();
}

void WindowsOptionsPanel::onBypassOnlineAccountToggled(bool checked)
{
    Q_UNUSED(checked)
    updateUiState();
}

void WindowsOptionsPanel::onAnyFieldChanged()
{
    updateUiState();
}

void WindowsOptionsPanel::updateUiState()
{
    const bool hardware = bypassHardwareChecksBox_->isChecked();

    //--- Подчинённые чекбоксы ходят строем, но только когда выбран обход.
    //    Синхронизация с blockSignals: иначе каждый переход шлёт сигналы
    //    и вызывает updateUiState рекурсивно. ---
    const QList<QCheckBox*> subChecks = {bypassTpmCheckBox_, bypassSecureBootCheckBox_, bypassRamCheckBox_};
    for (QCheckBox* box : subChecks) {
        box->blockSignals(true);
        box->setChecked(hardware);
        box->setEnabled(hardware);
        box->blockSignals(false);
    }

    const bool account = bypassOnlineAccountBox_->isChecked();
    localUsernameEdit_->setEnabled(account);
    localPasswordEdit_->setEnabled(account);
    usernameLabel_->setEnabled(account);
    passwordLabel_->setEnabled(account);

    //--- Кнопка OK выключена, пока ввод невалиден: Rufus так же не даёт
    //    продолжить с некорректным именем пользователя ---
    QString error;
    okButton_->setEnabled(validateInputs(&error));
}

UnattendOptions WindowsOptionsPanel::collectOptions() const
{
    UnattendOptions opts;
    opts.bypassHardwareChecks = bypassHardwareChecksBox_->isChecked();
    opts.bypassOnlineAccount = bypassOnlineAccountBox_->isChecked();
    opts.localUsername = localUsernameEdit_->text().trimmed();
    opts.localPassword = localPasswordEdit_->text();
    opts.disableTelemetry = disableTelemetryBox_->isChecked();
    opts.applySkuSiPolicy = applySkuSiPolicyBox_->isChecked();
    return opts;
}

bool WindowsOptionsPanel::validateInputs(QString* error) const
{
    // Локальная учётная запись проверяется только если обход включён
    if (bypassOnlineAccountBox_->isChecked()) {
        if (localUsernameEdit_->text().trimmed().isEmpty()) {
            if (error) *error = tr("Username cannot be empty");
            return false;
        }
        if (!localUsernameEdit_->hasAcceptableInput()) {
            if (error) *error = tr("Username may contain only letters, digits, spaces, hyphen and underscore");
            return false;
        }
    }
    return true;
}

void WindowsOptionsPanel::onAccepted()
{
    QString error;
    if (!validateInputs(&error)) {
        QMessageBox::warning(this, tr("Invalid input"), error);
        return;
    }

    const UnattendOptions opts = collectOptions();
    if (!WindowsUnattend::validate(opts, &error)) {
        QMessageBox::warning(this, tr("Invalid options"), error);
        return;
    }

    accept();
}

} // namespace lufus
