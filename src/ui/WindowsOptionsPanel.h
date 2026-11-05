#pragma once

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "core/windows/UnattendOptions.h"

namespace lufus {

/// Панель опций Windows — аналог диалога Rufus «Customize Windows installation?».
///
/// Панель ничего не хранит сама: она показывает переданные опции и отдаёт
/// изменённые через options(). QSettings — забота вызывающего кода (MainWindow),
/// поэтому тесты панели не зависят от пользовательских настроек.
class WindowsOptionsPanel : public QDialog
{
    Q_OBJECT

public:
    /// windowsToGo — режим Windows To Go: панель показывает только то, что
    /// применимо к уже применённому образу (учётная запись и телеметрия).
    /// Обход проверок TPM/Secure Boot/RAM и SkuSiPolicy относятся к Windows
    /// Setup и в WTG не имеют смысла, поэтому их группы скрыты.
    explicit WindowsOptionsPanel(const UnattendOptions& options = UnattendOptions(),
                                 QWidget* parent = nullptr, bool windowsToGo = false);
    ~WindowsOptionsPanel() override = default;

    /// Текущие опции, снятые с элементов формы
    UnattendOptions options() const;

    /// Применимы ли введённые значения. Ошибка — в error.
    bool validateInputs(QString* error = nullptr) const;

private slots:
    void onBypassHardwareChecksToggled(bool checked);
    void onBypassOnlineAccountToggled(bool checked);
    void onAnyFieldChanged();
    void onAccepted();

private:
    void setupUi();
    void applyOptionsToUi();
    UnattendOptions collectOptions() const;
    void updateUiState();

    QGroupBox* hardwareGroup_ = nullptr;
    QCheckBox* bypassHardwareChecksBox_ = nullptr;
    QCheckBox* bypassTpmCheckBox_ = nullptr;
    QCheckBox* bypassSecureBootCheckBox_ = nullptr;
    QCheckBox* bypassRamCheckBox_ = nullptr;

    QGroupBox* accountGroup_ = nullptr;
    QCheckBox* bypassOnlineAccountBox_ = nullptr;
    QLabel* usernameLabel_ = nullptr;
    QLineEdit* localUsernameEdit_ = nullptr;
    QLabel* passwordLabel_ = nullptr;
    QLineEdit* localPasswordEdit_ = nullptr;

    QGroupBox* telemetryGroup_ = nullptr;
    QCheckBox* disableTelemetryBox_ = nullptr;

    QGroupBox* skuGroup_ = nullptr;
    QCheckBox* applySkuSiPolicyBox_ = nullptr;

    QDialogButtonBox* buttonBox_ = nullptr;
    QPushButton* okButton_ = nullptr;

    /// Опции, с которыми панель создана. Нужны, чтобы заполнить форму до
    /// первого пересчёта состояния.
    UnattendOptions initialOptions_;
};

} // namespace lufus
