//--- Разбор образа ISO9660: PVD, объём содержимого и загрузочность (El Torito) ---
#pragma once

#include <QString>

namespace lufsus {

struct IsoImageInfo {
  bool valid = false;
  bool bootable = false;         ///< El Torito с валидной записью каталога загрузки
  bool hybrid = false;           ///< В образе есть гибридная MBR (isohybrid/xorriso)
  bool hasElTorito = false;
  int elToritoPlatform = -1;     ///< 0 — загрузка не предусмотрена
  quint32 logicalBlockSize = 0;
  quint32 volumeSpaceSize = 0;   ///< Секторов по PVD
  quint64 contentSize = 0;       ///< Байт по PVD
  quint64 fileSize = 0;          ///< Реальный размер файла
  quint64 bootCatalogLba = 0;
  QString volumeLabel;
  QString systemId;
  QString publisher;
  QString applicationId;
  QString creationDate;
  bool isLive = false;           ///< Linux Live-образ (Fedora, Ubuntu, openSUSE, Arch и др.)
  QString distroId;              ///< Семейство дистрибутива: fedora, ubuntu, arch, opensuse, nixos…
  QString bootloader;            ///< Найденный загрузчик: isolinux, syslinux, grub
};

/// Результат сканирования образа на признаки Linux Live и его загрузчика
struct LiveImageInfo {
  bool isLive = false;
  QString distroId;
  QString bootloader;
  QString syslinuxVersion;       ///< Версия Syslinux/isolinux, если читается из образа
};

class IsoImage {
public:
  /// Чтение PVD и записи El Torito; error — пустая строка при успехе
  static IsoImageInfo inspect(const QString &imagePath, QString *error = nullptr);

  /// Подходит ли образ для режима ISO: содержимое можно распаковать libarchive
  static bool looksLikeIso(const QString &imagePath);

  /// Объём содержимого для оценки места: учитываем и PVD, и реальный размер файла
  static quint64 contentBytes(const IsoImageInfo &info);

  /// Детект Linux Live-образа: LiveOS/, casper/, root=live: в конфигах.
  /// Оставлен ради совместимости: результат совпадает с detectLive().isLive.
  static bool detectLinuxLive(const QString &imagePath);

  /// Детект Linux Live-образа вместе с семейством дистрибутива и загрузчиком
  static LiveImageInfo detectLive(const QString &imagePath);
};

} // namespace lufsus