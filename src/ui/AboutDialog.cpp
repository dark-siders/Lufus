#include "ui/AboutDialog.h"

#include "lufsus/LufusVersion.h"

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

namespace lufsus {

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
  setWindowTitle(tr("О программе"));
  setObjectName(QStringLiteral("aboutDialog"));

  auto *title = new QLabel(this);
  title->setObjectName(QStringLiteral("aboutTitle"));
  title->setText(QStringLiteral("<b style=\"font-size:15pt;\">%1 %2</b>")
                     .arg(QLatin1String(LUFUS_DISPLAY_NAME),
                          QLatin1String(LUFUS_VERSION_STRING)));

  auto *description = new QLabel(this);
  description->setWordWrap(true);
  description->setText(tr("Нативная утилита для Linux: запись ISO и IMG-образов на "
                          "USB-накопители, выбор схемы разделов MBR или GPT, целевой "
                          "системы BIOS или UEFI, файловой системы FAT32, NTFS, ext4 "
                          "или exFAT, а также проверка носителя на битые блоки."));

  auto *details = new QGroupBox(tr("Сведения"), this);
  auto *detailsLayout = new QVBoxLayout(details);
  detailsLayout->setSpacing(2);
  detailsLayout->addWidget(new QLabel(tr("Версия: %1").arg(QLatin1String(LUFUS_VERSION_STRING)), details));
  detailsLayout->addWidget(new QLabel(tr("Сборка: Qt %1").arg(QLatin1String(qVersion())), details));
  detailsLayout->addWidget(new QLabel(tr("Лицензия: GPL-3.0-or-later"), details));

  auto *notice = new QLabel(this);
  notice->setWordWrap(true);
  notice->setText(tr("Компоновка интерфейса повторяет Rufus, но проект не связан с Rufus, "
                     "логотип и название собственные."));

  auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
  connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::accept);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(title);
  layout->addWidget(description);
  layout->addWidget(details);
  layout->addWidget(notice);
  layout->addStretch(1);
  layout->addWidget(buttonBox);

  setMinimumWidth(460);
}

} // namespace lufsus