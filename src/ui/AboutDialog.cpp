#include "ui/AboutDialog.h"

#include "lufus/LufusVersion.h"

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

namespace lufsus {

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
  setWindowTitle(tr("About"));
  setObjectName(QStringLiteral("aboutDialog"));

  auto *title = new QLabel(this);
  title->setObjectName(QStringLiteral("aboutTitle"));
  title->setText(QStringLiteral("<b style=\"font-size:15pt;\">%1 %2</b>")
                     .arg(QLatin1String(LUFUS_DISPLAY_NAME),
                          QLatin1String(LUFUS_VERSION_STRING)));

  auto *description = new QLabel(this);
  description->setWordWrap(true);
  description->setText(tr("Native Linux utility: writes ISO and IMG images to USB drives, lets you pick "
                          "an MBR or GPT partition scheme, a BIOS or UEFI target system, a FAT32, NTFS, "
                          "ext4 or exFAT filesystem, and can also check a drive for bad blocks."));

  auto *details = new QGroupBox(tr("Details"), this);
  auto *detailsLayout = new QVBoxLayout(details);
  detailsLayout->setSpacing(2);
  detailsLayout->addWidget(new QLabel(tr("Version: %1").arg(QLatin1String(LUFUS_VERSION_STRING)), details));
  detailsLayout->addWidget(new QLabel(tr("Build: Qt %1").arg(QLatin1String(qVersion())), details));
  detailsLayout->addWidget(new QLabel(tr("License: GPL-3.0-or-later"), details));

  auto *notice = new QLabel(this);
  notice->setWordWrap(true);
  notice->setText(tr("UI layout matches Rufus, but project is not affiliated with Rufus, logo and name are original."));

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