//--- Таблица разделов: MBR с четырьмя primary и GPT с служебными разделами ---
#pragma once

#include "core/Types.h"

#include <QByteArray>
#include <QVector>

namespace lufsus {

/// Запись раздела в MBR: primary, без расширенной разметки
struct MbrPartition {
  bool bootable = false;
  quint8 type = 0x83;
  quint64 firstLba = 0;
  quint64 sectors = 0;
};

/// Запись раздела в GPT: LBA включительно, имя в UTF-16LE до 36 символов
struct GptPartition {
  QByteArray typeGuid = QByteArray(16, '\0');
  QByteArray uniqueGuid = QByteArray(16, '\0');
  quint64 firstLba = 0;
  quint64 lastLba = 0;          ///< Включительно
  quint64 attributes = 0;
  QString name;

  quint64 sectors() const { return lastLba >= firstLba ? lastLba - firstLba + 1 : 0; }
};

/// Смещение служебных структур GPT на носителе
struct GptLayout {
  static constexpr quint64 kEntryCount = 128;
  static constexpr quint64 kEntrySize = 128;
  static constexpr quint64 kFirstUsableLba = 34;   ///< 1 MBR + 1 заголовок + 32 сектора массива
  static constexpr quint64 kSectorSize = 512;

  /// Размер заголовка GPT по спецификации (UEFI 2.10, поля 0..91).
  /// CRC заголовка считается именно по этим байтам, а не по всему сектору.
  static constexpr quint32 kHeaderSize = 92;

  static constexpr quint64 kEntryArraySectors = kEntryCount * kEntrySize / kSectorSize;
  static constexpr quint64 kBackupSectors = kEntryArraySectors + 1;  ///< Массив записей и заголовок

  static constexpr quint64 headerBytes() { return kSectorSize; }
  static constexpr quint64 entriesBytes() { return kEntryCount * kEntrySize; }
  static constexpr quint64 totalBytes() { return kFirstUsableLba * kSectorSize; }
  static constexpr quint64 backupBytes() { return kBackupSectors * kSectorSize; }

  /// Последний сектор, отданный под данные.
  /// Резервная копия занимает секторы [diskSectors - kBackupSectors .. diskSectors - 1],
  /// поэтому последний используемый — на сектор раньше начала этого диапазона.
  static constexpr quint64 lastUsableLba(quint64 diskSectors)
  {
    return diskSectors > kFirstUsableLba + kBackupSectors
               ? diskSectors - kBackupSectors - 1
               : kFirstUsableLba;
  }
};

class PartitionTable {
public:
  /// MBR на 512 байт; protective = защитная запись 0xEE для GPT
  static QByteArray buildMbr(const QVector<MbrPartition> &parts, bool protective = false);

  /// Полный образ GPT: MBR, заголовок и массив записей (17408 байт)
  static QByteArray buildGpt(const QVector<GptPartition> &parts,
                             quint64 diskSectors,
                             const QByteArray &diskGuid = QByteArray());

  /// Резервная копия GPT: те же записи и заголовок в конце носителя (33 сектора)
  static QByteArray buildGptBackup(const QVector<GptPartition> &parts,
                                   quint64 diskSectors,
                                   const QByteArray &diskGuid = QByteArray());

  /// Разбор образа GPT: проверяем сигнатуру, CRC заголовка и CRC массива записей
  static bool parseGpt(const QByteArray &image,
                       quint64 *diskSectors,
                       QVector<GptPartition> *parts,
                       QString *error);

  /// Разбор резервной копии GPT из хвоста носителя: CRC, LBA и границы разделов
  static bool parseGptBackup(const QByteArray &image,
                             quint64 expectedDiskSectors,
                             QVector<GptPartition> *parts,
                             QString *error);

  /// Загрузочная запись El Torito для BIOS: гибридный MBR копируется на носитель
  static QByteArray hybridMbrFrom(const QString &imagePath, QString *error);

  static QByteArray uuidV4();
  static QByteArray fromString(const QString &guid);

  static quint8 mbrTypeFor(FileSystemKind kind);
  /// Тип GPT-раздела по роли (isEsp) и ФС. Только настоящий ESP получает
  /// ESP-типа: Windows Setup перечисляет лишь Basic Data — см. .cpp ---
  static QByteArray gptTypeGuidFor(FileSystemKind kind, bool isEsp = false);

  static QByteArray espGuid();
  static QByteArray basicDataGuid();
  static QByteArray linuxFilesystemGuid();
  static QByteArray biosBootGuid();

  static quint64 alignUp(quint64 value, quint64 alignment);
  static quint64 alignDown(quint64 value, quint64 alignment);
  static quint64 sectorsForBytes(quint64 bytes);

  /// Человекочитаемый вывод разметки для журнала
  static QString describe(const QVector<MbrPartition> &parts);
};

} // namespace lufsus