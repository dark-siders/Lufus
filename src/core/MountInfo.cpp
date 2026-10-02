#include "core/MountInfo.h"

#include <QFile>
#include <QStringList>

namespace lufsus {
namespace {

//--- Псевдо-ФС, которые нельзя перезаписать без разрушения томов ---
bool isVolumeManagerFs(const QString &fsType)
{
  static const QStringList blocked = {
      QStringLiteral("lvm2"),   QStringLiteral("crypto_LUKS"), QStringLiteral("swap"),
      QStringLiteral("md"),     QStringLiteral("raid"),       QStringLiteral("LVM2_member"),
      QStringLiteral("isw_raid_member"), QStringLiteral("zfs_member"),
  };
  return blocked.contains(fsType, Qt::CaseInsensitive);
}

/// Псевдо-ФС, которые встречаются и на обычных носителях, но требуют осторожности
bool isPseudofs(const QString &fsType)
{
  static const QStringList pseudo = {
      QStringLiteral("squashfs"), QStringLiteral("overlay"), QStringLiteral("tmpfs"),
      QStringLiteral("efivarfs"), QStringLiteral("bpf"),       QStringLiteral("ramfs"),
      QStringLiteral("autofs"),   QStringLiteral("fuse.*"),    QStringLiteral("nfs"),
      QStringLiteral("nfs4"),    QStringLiteral("cifs"),      QStringLiteral("sshfs"),
  };
  for (const QString &entry : pseudo) {
    if (entry.contains(QLatin1Char('*'))
            ? fsType.startsWith(entry.left(entry.indexOf(QLatin1Char('*'))), Qt::CaseInsensitive)
            : fsType.compare(entry, Qt::CaseInsensitive) == 0) {
      return true;
    }
  }
  return false;
}

} // namespace

const QStringList &protectedMountPoints()
{
  //--- Только каталоги системы: флешка в /media или /mnt — это «занято», а не «система» ---
  static const QStringList points = {
      QStringLiteral("/"),           QStringLiteral("/boot"),
      QStringLiteral("/boot/efi"),   QStringLiteral("/efi"),
      QStringLiteral("/home"),       QStringLiteral("/root"),
      QStringLiteral("/etc"),        QStringLiteral("/usr"),
      QStringLiteral("/usr/local"),  QStringLiteral("/usr/lib"),
      QStringLiteral("/usr/bin"),    QStringLiteral("/usr/sbin"),
      QStringLiteral("/usr/share"),  QStringLiteral("/var"),
      QStringLiteral("/var/lib"),    QStringLiteral("/var/log"),
      QStringLiteral("/srv"),        QStringLiteral("/opt"),
      QStringLiteral("/nix"),        QStringLiteral("/nix/store"),
      QStringLiteral("/snap"),       QStringLiteral("/proc"),
      QStringLiteral("/sys"),
  };
  return points;
}

bool MountEntry::isSystemMountPoint() const
{
  return protectedMountPoints().contains(mountPoint);
}

bool MountEntry::isVolumeManagerOrCrypto() const
{
  return isVolumeManagerFs(fsType) || isPseudofs(fsType);
}

QString MountInfo::unescape(const QString &value)
{
  QString result;
  result.reserve(value.size());

  for (int i = 0; i < value.size(); ++i) {
    if (value.at(i) != QLatin1Char('\\') || i + 3 >= value.size()) {
      result.append(value.at(i));
      continue;
    }
    const QString octal = value.mid(i + 1, 3);
    bool ok = false;
    const uint code = octal.toUInt(&ok, 8);
    if (ok) {
      result.append(QChar(QLatin1Char(static_cast<char>(code))));
      i += 3;
    } else {
      result.append(value.at(i));
    }
  }
  return result;
}

QList<MountEntry> MountInfo::parse(const QByteArray &text)
{
  QList<MountEntry> entries;
  const QStringList lines = QString::fromUtf8(text).split(QLatin1Char('\n'), Qt::SkipEmptyParts);

  for (const QString &rawLine : lines) {
    const QStringList fields = rawLine.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    //--- До разделителя «-» идёт обязательная часть: 6 полей и ноль или больше
    //--- необязательных, после «-» — тип ФС, источник и опции суперблока ---
    const int separator = fields.indexOf(QStringLiteral("-"));
    if (separator < 6 || fields.size() < separator + 4) {
      continue;
    }

    MountEntry entry;
    bool ok = false;
    entry.id = fields.at(0).toInt(&ok);
    if (!ok) {
      continue;
    }
    entry.parentId = fields.at(1).toInt();
    entry.majorMinor = fields.at(2);
    entry.root = unescape(fields.at(3));
    entry.mountPoint = unescape(fields.at(4));
    entry.options = fields.at(5);
    entry.fsType = fields.at(separator + 1);
    entry.source = unescape(fields.at(separator + 2));
    entry.superOptions = fields.at(separator + 3);
    entry.readOnly = entry.options.contains(QLatin1String("ro"));

    //--- btrfs и подобные пишут источник как /dev/sda[/@]: оставляем устройство ---
    const int bracket = entry.source.indexOf(QLatin1Char('['));
    entry.blockDevice = bracket >= 0 ? entry.source.left(bracket) : entry.source;

    entries.append(entry);
  }

  return entries;
}

QList<MountEntry> MountInfo::read()
{
  QFile file(QStringLiteral("/proc/self/mountinfo"));
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return {};
  }
  return parse(file.readAll());
}

} // namespace lufsus