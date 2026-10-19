#include "core/AutorunFiles.h"

#include <QCoreApplication>
#include <QFile>

namespace lufus {

namespace {

bool writeFile(const QString &path, const QByteArray &data, QString *error)
{
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (error != nullptr) {
      *error = file.errorString();
    }
    return false;
  }
  if (file.write(data) != data.size()) {
    if (error != nullptr) {
      *error = file.errorString();
    }
    return false;
  }
  return true;
}

} // namespace

QString AutorunFiles::iconFileName()
{
  return QStringLiteral("autorun.ico");
}

QByteArray AutorunFiles::infContents(const QString &volumeLabel)
{
  QByteArray out = "[autorun]\r\n";
  if (!volumeLabel.isEmpty()) {
    out += "label=";
    out += volumeLabel.toUtf8();
    out += "\r\n";
  }
  out += "icon=";
  out += iconFileName().toUtf8();
  out += "\r\n";
  return out;
}

bool AutorunFiles::write(const QString &mountPoint, const QString &volumeLabel, QString *error)
{
  QFile icon(QStringLiteral(":/autorun/autorun.ico"));
  if (!icon.open(QIODevice::ReadOnly)) {
    if (error != nullptr) {
      *error = QCoreApplication::translate("lufus::AutorunFiles",
                                           "icon resource is missing");
    }
    return false;
  }
  return writeFiles(mountPoint, volumeLabel, icon.readAll(), error);
}

bool AutorunFiles::writeFiles(const QString &mountPoint, const QString &volumeLabel,
                              const QByteArray &iconData, QString *error)
{
  const QString root = mountPoint.endsWith(QLatin1Char('/')) ? mountPoint
                                                             : mountPoint + QLatin1Char('/');
  if (!writeFile(root + iconFileName(), iconData, error)) {
    return false;
  }
  return writeFile(root + QStringLiteral("autorun.inf"), infContents(volumeLabel), error);
}

} // namespace lufus
