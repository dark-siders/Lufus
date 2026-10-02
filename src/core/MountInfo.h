//--- Таблица монтирований: разбор /proc/self/mountinfo ---
//--- Нужна, чтобы знать, что и где смонтировано, и не дать записать на системный носитель ---
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace lufsus {

struct MountEntry {
  int id = 0;
  int parentId = 0;
  QString majorMinor;   ///< «8:1»
  QString root;         ///< подкаталог внутри файловой системы
  QString mountPoint;   ///< «/boot/efi»
  QString fsType;       ///< vfat, ext4, swap, squashfs…
  QString source;       ///< как в ядре: «/dev/sda1» или «/dev/sda[/@]»
  QString blockDevice;  ///< только блочное устройство без «[/подтом]»
  QString options;      ///< rw,relatime,nosuid…
  QString superOptions; ///< опции самой ФС
  bool readOnly = false;

  /// Точка монтирования принадлежит системе: /, /boot, /home…
  bool isSystemMountPoint() const;
  /// ФС означает, что носитель занят менеджером томов или шифрованием
  bool isVolumeManagerOrCrypto() const;
};

class MountInfo {
public:
  /// Разбор текстового формата mountinfo; битые строки пропускаются молча
  static QList<MountEntry> parse(const QByteArray &text);

  /// Текущая таблица монтирований процесса
  static QList<MountEntry> read();

  /// Раскрытие восьмеричных последовательностей ядра: \040, \011, \012, \134
  static QString unescape(const QString &value);
};

/// Все точки монтирования, запись на которые запрещена безусловно
const QStringList &protectedMountPoints();

} // namespace lufsus