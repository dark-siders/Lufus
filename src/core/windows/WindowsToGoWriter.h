//--- Windows To Go: GPT (ESP + NTFS), apply WIM на raw-раздел, собственный BCD ---
#pragma once

#include "core/Job.h"
#include "core/Progress.h"
#include "core/Types.h"
#include "core/windows/UnattendOptions.h"
#include "core/windows/WindowsImage.h"
#include "core/windows/WimTool.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace lufus {

/// Раздел плана Windows To Go
struct WtgPartition {
  QString name;
  FileSystemKind kind = FileSystemKind::Fat32;
  quint64 firstLba = 0;
  quint64 sectors = 0;
  quint64 offsetBytes = 0;
  quint64 sizeBytes = 0;
  bool isEsp = false;
  QString label;
  QByteArray uniqueGuid;   ///< GUID в порядке GPT (mixed-endian, 16 байт)
};

/// План разметки WTG: ровно два раздела — ESP и NTFS с Windows
struct WtgLayout {
  QByteArray diskGuid;     ///< GUID диска в порядке GPT
  quint64 diskSectors = 0;
  QVector<WtgPartition> partitions;
  QStringList notes;
  QStringList warnings;

  bool ok() const { return partitions.size() == 2; }
  const WtgPartition *esp() const;
  const WtgPartition *windows() const;
  quint64 usedBytes() const;
  QString describe() const;
};

/// Запись Windows To Go.
///
/// Порядок: проверки и разметка GPT → mkfs.vfat (ESP) и mkfs.ntfs (Windows) →
/// `wimlib-imagex apply` прямо на несмонтированный NTFS-раздел → монтирование
/// и копирование загрузчика на ESP → сборка BCD через hivexsh → проверка.
///
/// Apply на raw-устройство принципиален: при применении в смонтированный каталог
/// теряются ACL и junctions, и установка Windows уходит в бесконечный OOBE.
class WindowsToGoWriter {
public:
  struct Result {
    bool ok = false;
    bool cancelled = false;
    QString error;
    WtgLayout layout;
    quint64 bytesWritten = 0;
    bool verified = false;
    QStringList log;
    QStringList warnings;
  };

  using ProgressFn = std::function<void(const Progress &progress)>;
  using CancelFn = std::function<bool()>;
  using LogFn = std::function<void(const QString &line)>;

  /// Минимальный носитель для Windows To Go
  static constexpr quint64 kMinDeviceBytes = 32ull * 1024ull * 1024ull * 1024ull;
  /// ESP фиксированного размера, как в плане
  static constexpr quint64 kEspBytes = 300ull * 1024ull * 1024ull;
  /// Запас под загрузчик, метаданные NTFS и выравнивание
  static constexpr quint64 kWindowsReserveBytes = 512ull * 1024ull * 1024ull;
  /// Кластер для ESP и Windows. 4 КиБ — минимум для 4Kn-сектора и одновременно
  /// даёт 76800 кластеров на 300-МиБ ESP (FAT32 требует не меньше 65525).
  static constexpr quint32 kFormatClusterBytes = 4096;

  /// Кластер форматирования для WTG: не меньше логического сектора и 4 КиБ.
  static quint32 clusterSizeFor(quint32 sectorSize);

  /// Хватает ли разделу кластеров для валидного FAT32.
  static bool fat32HasEnoughClusters(quint64 partitionBytes, quint32 clusterSize);

  /// План разметки: ни одного раздела, если носитель меньше 32 ГиБ или
  /// содержимое образа не помещается (warnings объясняют причину).
  static WtgLayout planLayout(quint64 diskBytes, quint64 contentBytes);

  /// Подготовленный GUI-процессом WIM принимается только при совпадении размера
  /// и владельца каталога (PKEXEC_UID): непривилегированный процесс не должен
  /// подсунуть root-воркеру произвольный файл. Публичная — для тестов.
  static bool isTrustedStagedWim(const QString &wimPath, quint64 expectedBytes);

  /// Язык загрузчика для элемента BCD 12000005 (и `/l` у bcdboot).
  ///
  /// Берётся из WIM (`<LANGUAGES>`), а не жёстко: winload грузит *.mui
  /// по этой локали, и при несовпадении с языком образа экран ошибки
  /// остаётся пустым (классический «голубой экран без текста»). Кандидат
  /// принимается, только если он 7-bit ASCII (ограничение `hivexsh string:`)
  /// и в применённом образе есть `Windows/Boot/EFI/<locale>`.
  /// windowsRoot — точка монтирования NTFS-раздела; пустая — проверка
  /// каталогов пропускается. Публичная — для тестов.
  static QString bootLocaleFor(const QString &windowsRoot, const WimImageInfo &image);

  /// Содержимое `Windows\System32\Sysprep\unattend.xml` — ответный файл первого
  /// запуска для Windows To Go.
  ///
  /// Делает две вещи:
  /// 1. Отключает Windows RE. Без этого `WinRE-RecoveryAgent` в проходе
  ///    oobeSystem пытается развернуть `Winre.wim` на съёмный носитель без
  ///    раздела восстановления, и setup.exe падает с 0x8007001F ещё до OOBE
  ///    («Компьютер неожиданно перезагрузился или возникла непредвиденная
  ///    ошибка»). Rufus решает то же через `bcdedit /set {default}
  ///    recoveryenabled no`, Microsoft в гайде «Deploy Windows To Go» — этим
  ///    файлом.
  /// 2. При `bypassOnlineAccount` создаёт локальную учётную запись и скрывает
  ///    экраны онлайн-учётки в OOBE — как `autounattend.xml` в ISO-режиме
  ///    (см. WindowsUnattend). Без этого Windows 10 на съёмном носителе падает
  ///    с ошибкой OOBESETTINGS сразу после создания пользователя.
  ///
  /// Публичная — для тестов.
  static QString sysprepUnattendXml(const UnattendOptions &options = UnattendOptions{});

  /// Полный цикл записи. imageInfo — результат WindowsImage::inspectIso.
  static Result run(const WriteJob &job, const WindowsImageInfo &imageInfo,
                    const ProgressFn &progress = {}, const CancelFn &cancelled = {},
                    const LogFn &logLine = {});
};

}  // namespace lufus
