//--- План разметки носителя для ISO-режима: разделы, размеры, предупреждения ---
#pragma once

#include "core/Persistence.h"
#include "core/Types.h"
#include "core/IsoImage.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace lufus {

/// Один раздел в плане: куда писать разметку и какую ФС создавать
struct PlannedPartition {
  QString name;                 ///< «ESP», «Основной»
  FileSystemKind kind = FileSystemKind::Fat32;
  quint64 firstLba = 0;
  quint64 sectors = 0;
  quint64 offsetBytes = 0;      ///< Смещение на носителе в байтах
  quint64 sizeBytes = 0;
  bool bootable = false;        ///< Активный раздел в MBR
  bool isEsp = false;           ///< Раздел с загрузчиками UEFI
  bool wholeContent = false;    ///< Раздел несёт весь образ (Windows один том); isEsp,
                                ///< но в GPT — Basic Data, а не ESP
  bool extractContent = true;   ///< Сюда распаковывается содержимое образа
  bool rawImage = false;        ///< Раздел получает готовый образ байтами (UEFI:NTFS), без mkfs
  QString label;

  QString devicePath;           ///< Заполняется при применении плана: /dev/sdb1
};

/// Итог расчёта: разделы плюс пояснения и предупреждения
struct IsoLayout {
  PartitionScheme scheme = PartitionScheme::Gpt;
  TargetSystem target = TargetSystem::Uefi;
  QVector<PlannedPartition> partitions;
  QStringList notes;
  QStringList warnings;
  bool biosBootGuaranteed = false;
  bool hybridMbrAvailable = false;
  quint64 diskSectors = 0;

  bool ok() const { return !partitions.isEmpty(); }
  quint64 usedBytes() const;
  QString describe() const;
};

class IsoLayoutPlanner {
public:
  /// Расчёт плана под образ, схему и целевую систему
  /// diskBytes — реальный размер носителя; isoBytes — объём содержимого образа
  /// isoInfo — информация об образе (для предупреждений о squashfs > 4 ГБ и т.д.)
  static IsoLayout plan(const PartitionScheme scheme,
                        const TargetSystem target,
                        const FileSystemKind mainFs,
                        quint32 mainClusterSize,
                        quint64 diskBytes,
                        quint64 isoBytes,
                        bool isoBootable,
                        bool isoHybrid,
                        const IsoImageInfo &isoInfo = IsoImageInfo());

  static IsoLayout plan(const PartitionScheme scheme,
                        const TargetSystem target,
                        const FileSystemKind mainFs,
                        quint32 mainClusterSize,
                        quint64 diskBytes,
                        quint64 isoBytes,
                        bool isoBootable,
                        bool isoHybrid,
                        quint64 extraReserveBytes,
                        const QString &volumeLabel = QString(),
                        bool windowsIso = false,
                        bool linuxIso = false,
                        quint64 persistenceBytes = 0,
                        bool windowsInstallExceeds4GiB = false,
                        PersistenceKind persistenceKind = PersistenceKind::None,
                        const IsoImageInfo &isoInfo = IsoImageInfo());

  /// Сколько байт отдать разделу с содержимым: содержимое плюс запас
  /// Объём раздела с содержимым образа: сам образ, запас под ФС и хвост носителя
  static quint64 contentPartitionBytes(quint64 isoBytes, quint64 diskBytes);
  static quint64 contentPartitionBytes(quint64 isoBytes, quint64 diskBytes, quint64 extraReserveBytes);

  /// План для режима «Non bootable»: один раздел на весь диск под выбранную ФС,
  /// без образа, ESP и загрузчика. target жёстко UEFI — иначе сборка таблицы
  /// попыталась бы вписать гибридный MBR.
  static IsoLayout planFormat(const PartitionScheme scheme,
                              const FileSystemKind mainFs,
                              const quint32 mainClusterSize,
                              const quint64 diskBytes,
                              const QString &volumeLabel);

  /// Размер ESP под загрузчики: как в Rufus, 512 МиБ с округлением вниз
  static constexpr quint64 kEspBytes = 512ull * 1024ull * 1024ull;

  /// Размер FAT-раздела с загрузчиком UEFI:NTFS: ровно образ uefi-ntfs.img (1 МиБ)
  static constexpr quint64 kUefiNtfsBytes = 1ull * 1024ull * 1024ull;

  /// Минимальный резерв под Windows-трансформации (appraiserres + unattend + hive)
  static constexpr quint64 kMinTransformReserveBytes = 256ull * 1024ull * 1024ull;

  /// Выравнивание начала раздела под 1 МиБ
  static constexpr quint64 kAlignment = 1024ull * 1024ull;
};

} // namespace lufus