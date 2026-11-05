#include "core/PartitionTable.h"

#include "core/Crc32.h"

#include <QCoreApplication>
#include <QFile>
#include <QUuid>

#include <cstring>

namespace lufus {

namespace {
constexpr int kSectorSize = 512;

void put32(QByteArray &data, int offset, quint32 value)
{
  for (int i = 0; i < 4; ++i) {
    data[offset + i] = char((value >> (8 * i)) & 0xFF);
  }
}

void put64(QByteArray &data, int offset, quint64 value)
{
  for (int i = 0; i < 8; ++i) {
    data[offset + i] = char((value >> (8 * i)) & 0xFF);
  }
}

quint32 get32(const QByteArray &data, int offset)
{
  quint32 value = 0;
  for (int i = 0; i < 4; ++i) {
    value |= quint32(quint8(data[offset + i])) << (8 * i);
  }
  return value;
}

quint64 get64(const QByteArray &data, int offset)
{
  quint64 value = 0;
  for (int i = 0; i < 8; ++i) {
    value |= quint64(quint8(data[offset + i])) << (8 * i);
  }
  return value;
}

/// Имя раздела в UTF-16LE: байты собираем явно, без приведения типов
QByteArray toUtf16Le(const QString &text)
{
  QByteArray result;
  result.reserve(text.size() * 2);
  for (const QChar &symbol : text) {
    const char16_t code = symbol.unicode();
    result.append(char(code & 0xFF));
    result.append(char((code >> 8) & 0xFF));
  }
  return result;
}

/// CHS для LBA в классической геометрии 63 сектора / 255 головок (как sgdisk и Windows).
/// Если LBA не помещается в 1023 цилиндра — пишем «максимум» (FE FF FF).
void writeChs(QByteArray &data, int offset, quint64 lba)
{
  constexpr quint64 kSectorsPerTrack = 63;
  constexpr quint64 kHeads = 255;
  constexpr quint64 kMaxCylinder = 1023;

  const quint64 cylinder = lba / (kSectorsPerTrack * kHeads);
  if (cylinder > kMaxCylinder) {
    data[offset] = char(0xFE);
    data[offset + 1] = char(0xFF);
    data[offset + 2] = char(0xFF);
    return;
  }

  const quint64 head = (lba / kSectorsPerTrack) % kHeads;
  const quint64 sector = (lba % kSectorsPerTrack) + 1;
  data[offset] = char(quint8(head));
  data[offset + 1] = char(quint8(((cylinder >> 2) & 0xC0) | (sector & 0x3F)));
  data[offset + 2] = char(quint8(cylinder & 0xFF));
}

/// Массив записей GPT: 128 записей по 128 байт, неиспользуемые обнулены
QByteArray gptEntriesArray(const QVector<GptPartition> &parts)
{
  QByteArray entries(int(GptLayout::entriesBytes()), '\0');
  const int count = qMin(parts.size(), int(GptLayout::kEntryCount));
  for (int i = 0; i < count; ++i) {
    const GptPartition &part = parts.at(i);
    const int offset = i * int(GptLayout::kEntrySize);

    //--- Поле GUID всегда ровно 16 байт: иначе размер записи уедет и сломается CRC ---
    QByteArray typeGuid = part.typeGuid.size() == 16 ? part.typeGuid : PartitionTable::basicDataGuid();
    entries.replace(offset, 16, typeGuid);

    const QByteArray uniqueGuid = part.uniqueGuid.size() == 16 ? part.uniqueGuid : PartitionTable::uuidV4();
    entries.replace(offset + 16, 16, uniqueGuid);

    for (int b = 0; b < 8; ++b) {
      entries[offset + 32 + b] = char((part.firstLba >> (8 * b)) & 0xFF);
      entries[offset + 40 + b] = char((part.lastLba >> (8 * b)) & 0xFF);
      entries[offset + 48 + b] = char((part.attributes >> (8 * b)) & 0xFF);
    }

    //--- Имя раздела хранится в UTF-16LE, остаток записи заполнен нулями ---
    const QByteArray utf16 = toUtf16Le(part.name);
    entries.replace(offset + 56, qMin(utf16.size(), 72), utf16.left(72));
  }
  return entries;
}

/// Разбор массива записей GPT в список разделов: неиспользуемые записи пропускаются
void readGptEntries(const QByteArray &entries, quint64 entryCount, quint32 entrySize,
                    QVector<GptPartition> *parts)
{
  if (parts == nullptr) {
    return;
  }

  parts->clear();
  const int limit = qMin<quint64>(entryCount, GptLayout::kEntryCount);
  for (int i = 0; i < limit; ++i) {
    const int offset = i * int(entrySize);
    const QByteArray typeGuid = entries.mid(offset, 16);
    if (typeGuid == QByteArray(16, '\0')) {
      continue;   // неиспользуемая запись
    }

    GptPartition part;
    part.typeGuid = typeGuid;
    part.uniqueGuid = entries.mid(offset + 16, 16);
    part.firstLba = get64(entries, offset + 32);
    part.lastLba = get64(entries, offset + 40);
    part.attributes = get64(entries, offset + 48);

    //--- Имя: до 36 символов UTF-16LE, обрывается первым нулевым символом ---
    const QStringView name(reinterpret_cast<const char16_t *>(entries.constData() + offset + 56), 36);
    int length = 0;
    while (length < 36 && name.at(length) != QLatin1Char('\0')) {
      length += 1;
    }
    part.name = name.left(length).toString();

    parts->append(part);
  }
}

/// Заголовок GPT: отличается от первичного только LBA этого заголовка и массива записей
QByteArray gptHeaderBytes(quint32 entriesCrc, quint64 diskSectors, const QByteArray &diskGuid,
                          quint64 headerLba, quint64 alternateLba, quint64 entriesLba)
{
  QByteArray header(kSectorSize, '\0');
  header.replace(0, 8, QByteArrayLiteral("EFI PART"));
  put32(header, 8, 0x00010000u);            // версия 1.0
  put32(header, 12, GptLayout::kHeaderSize);// размер заголовка (92 байта)
  put32(header, 16, 0);                     // CRC считается при нулевом поле
  put32(header, 20, 0);                     // зарезервировано
  put64(header, 24, headerLba);             // LBA этого заголовка
  put64(header, 32, alternateLba);             // LBA второй копии
  put64(header, 40, GptLayout::kFirstUsableLba);
  put64(header, 48, GptLayout::lastUsableLba(diskSectors));
  header.replace(56, 16, diskGuid.size() == 16 ? diskGuid : PartitionTable::uuidV4());
  put64(header, 72, entriesLba);            // массив записей
  put32(header, 80, quint32(GptLayout::kEntryCount));  // число записей (UINT32)
  put32(header, 84, quint32(GptLayout::kEntrySize));
  put32(header, 88, entriesCrc);

  //--- CRC по спецификации считается только по HeaderSize байтам, а не по сектору целиком ---
  put32(header, 16, crc32WithZeroedField(header.left(int(GptLayout::kHeaderSize)), 16, 4));
  return header;
}

} // namespace

//--- GUID в том виде, как они лежат в GPT: первые три поля little-endian ---
QByteArray PartitionTable::espGuid()
{
  return QByteArray::fromHex("28732ac11ff8d211ba4b00a0c93ec93b");   // C12A7328-F81F-11D2-BA4B-00A0C93EC93B
}

QByteArray PartitionTable::basicDataGuid()
{
  return QByteArray::fromHex("a2a0d0ebe5b9334487c068b6b72699c7");  // EBD0A0A2-B9E5-4433-87C0-68B6B72699C7
}

QByteArray PartitionTable::linuxFilesystemGuid()
{
  return QByteArray::fromHex("af3dc60f838472478e793d69d8477de4");  // 0FC63DAF-8483-4772-8E79-3D69D8477DE4
}

QByteArray PartitionTable::biosBootGuid()
{
  return QByteArray::fromHex("4861682149646f6e744e656564454649");   // 21686148-6449-6E6F-744E-656564454649
}

QByteArray PartitionTable::uuidV4()
{
  return fromString(QUuid::createUuid().toString(QUuid::WithoutBraces));
}

QByteArray PartitionTable::fromString(const QString &guid)
{
  //--- Qt отдаёт байты GUID в сетевом порядке, а GPT хранит их в смешанном: ---
  //--- первые три поля little-endian, последние восемь байт как есть ---
  const QUuid uuid(guid);
  if (uuid.isNull()) {
    //--- Мусорный текст и nil-GUID в разметке недопустимы ---
    return QByteArray();
  }

  const QByteArray network = uuid.toRfc4122();
  if (network.size() != 16) {
    return QByteArray();
  }

  QByteArray mixed = network;
  mixed[0] = network[3];
  mixed[1] = network[2];
  mixed[2] = network[1];
  mixed[3] = network[0];
  mixed[4] = network[5];
  mixed[5] = network[4];
  mixed[6] = network[7];
  mixed[7] = network[6];
  return mixed;
}

quint8 PartitionTable::mbrTypeFor(FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    return 0x0B;   // FAT32 LBA
  case FileSystemKind::Ntfs:
  case FileSystemKind::Exfat:
    return 0x07;   // NTFS/exFAT: Windows читает этот тип без описания
  case FileSystemKind::Ext4:
    return 0x83;
  }
  return 0x83;
}

QByteArray PartitionTable::gptTypeGuidFor(FileSystemKind kind, bool isEsp)
{
  //--- Тип GPT определяется ролью раздела, а не файловой системой. Windows Setup
  //    перечисляет тома только для Microsoft Basic Data (FindFirstVolume), ESP-том
  //    для него невидим: нет буквы → нет источника → ошибка 0x80300001 ещё до
  //    экрана выбора языка. Rufus после своего issue #461 пришёл к тому же:
  //    раздел носителя — Basic Data, ESP — только у настоящего ESP. ---
  if (isEsp) {
    return espGuid();
  }
  switch (kind) {
  case FileSystemKind::Fat32:
  case FileSystemKind::Ntfs:
  case FileSystemKind::Exfat:
    return basicDataGuid();
  case FileSystemKind::Ext4:
    return linuxFilesystemGuid();
  }
  return basicDataGuid();
}

quint64 PartitionTable::alignUp(quint64 value, quint64 alignment)
{
  if (alignment <= 1) {
    return value;
  }
  const quint64 rest = value % alignment;
  return rest == 0 ? value : value + (alignment - rest);
}

quint64 PartitionTable::alignDown(quint64 value, quint64 alignment)
{
  if (alignment <= 1) {
    return value;
  }
  return value - (value % alignment);
}

quint64 PartitionTable::sectorsForBytes(quint64 bytes)
{
  return bytes / kSectorSize;
}

QByteArray PartitionTable::buildMbr(const QVector<MbrPartition> &parts, bool protective)
{
  QByteArray mbr(kSectorSize, '\0');

  //--- Загрузчик всегда смотрит на последние два байта диска ---
  mbr[510] = char(0x55);
  mbr[511] = char(0xAA);

  const int count = qMin(parts.size(), 4);
  for (int i = 0; i < count; ++i) {
    const MbrPartition &part = parts.at(i);
    const int offset = 446 + i * 16;

    mbr[offset] = char(part.bootable ? 0x80 : 0x00);
    writeChs(mbr, offset + 1, part.firstLba);
    mbr[offset + 4] = char(part.type);
    writeChs(mbr, offset + 5, part.firstLba + (part.sectors > 0 ? part.sectors - 1 : 0));
    put32(mbr, offset + 8, quint32(part.firstLba & 0xFFFFFFFFu));
    put32(mbr, offset + 12, quint32(part.sectors & 0xFFFFFFFFu));
  }

  if (protective) {
    //--- Защитная запись 0xEE: Windows и Linux видят GPT, не путают её с разметкой ---
    mbr[446] = char(0x00);
    writeChs(mbr, 447, 1);
    mbr[450] = char(0xEE);
    writeChs(mbr, 451, qMax<quint64>(1, parts.isEmpty() ? 1 : parts.first().firstLba + parts.first().sectors - 1));
    put32(mbr, 454, 1);
    put32(mbr, 458, 0xFFFFFFFFu);
  }

  return mbr;
}

QByteArray PartitionTable::buildGpt(const QVector<GptPartition> &parts,
                                    quint64 diskSectors,
                                    const QByteArray &diskGuid)
{
  QByteArray image(int(GptLayout::totalBytes()), '\0');

  //--- Защитная MBR перед GPT ---
  MbrPartition guard;
  guard.bootable = false;
  guard.type = 0xEE;
  guard.firstLba = 1;
  guard.sectors = diskSectors > 0 ? diskSectors - 1 : GptLayout::kFirstUsableLba;
  image.replace(0, kSectorSize, buildMbr({guard}, false));

  const QByteArray entries = gptEntriesArray(parts);
  const QByteArray header = gptHeaderBytes(crc32(entries), diskSectors, diskGuid, 1,
                                          diskSectors > 1 ? diskSectors - 1 : 1, 2);

  image.replace(kSectorSize, kSectorSize, header);
  image.replace(2 * kSectorSize, entries.size(), entries);

  return image;
}

QByteArray PartitionTable::buildGptBackup(const QVector<GptPartition> &parts,
                                          quint64 diskSectors,
                                          const QByteArray &diskGuid)
{
  //--- Резервная копия занимает последние 33 сектора: массив записей и заголовок ---
  if (diskSectors <= GptLayout::kFirstUsableLba + GptLayout::kBackupSectors + 8) {
    return QByteArray();
  }

  const QByteArray entries = gptEntriesArray(parts);
  const QByteArray header = gptHeaderBytes(crc32(entries), diskSectors, diskGuid,
                                          diskSectors - 1, 1,
                                          diskSectors - GptLayout::kBackupSectors);

  QByteArray block(int(GptLayout::backupBytes()), '\0');
  block.replace(0, entries.size(), entries);
  block.replace(entries.size(), kSectorSize, header);
  return block;
}

bool PartitionTable::parseGpt(const QByteArray &image,
                              quint64 *diskSectors,
                              QVector<GptPartition> *parts,
                              QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };

  if (image.size() < int(GptLayout::totalBytes())) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "image is smaller than the GPT metadata area"));
  }

  const QByteArray header = image.mid(kSectorSize, kSectorSize);
  if (header.left(8) != QByteArrayLiteral("EFI PART")) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "no GPT signature"));
  }
  if (quint32(quint8(header[12])) != GptLayout::kHeaderSize) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "unexpected GPT header size"));
  }

  const QByteArray entries = image.mid(2 * kSectorSize, int(GptLayout::entriesBytes()));
  if (crc32(entries) != get32(header, 88)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT entry array CRC mismatch"));
  }
  if (crc32WithZeroedField(header.left(int(GptLayout::kHeaderSize)), 16, 4) != get32(header, 16)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT header CRC mismatch"));
  }

  if (diskSectors != nullptr) {
    *diskSectors = get64(header, 32) + 1;
  }

  readGptEntries(entries, get32(header, 80), get32(header, 84), parts);

  if (error != nullptr) {
    error->clear();
  }
  return true;
}

bool PartitionTable::parseGptBackup(const QByteArray &image,
                                    quint64 expectedDiskSectors,
                                    QVector<GptPartition> *parts,
                                    QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return false;
  };

  if (image.size() != int(GptLayout::backupBytes())) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup size does not match the expected value"));
  }

  //--- В резервной копии сначала идёт массив записей, заголовок замыкает носитель ---
  const int entriesSize = int(GptLayout::entriesBytes());
  const QByteArray entries = image.left(entriesSize);
  const QByteArray header = image.mid(entriesSize, kSectorSize);

  if (header.left(8) != QByteArrayLiteral("EFI PART")) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "no GPT signature in the backup header"));
  }
  if (quint32(quint8(header[12])) != GptLayout::kHeaderSize) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "unexpected GPT header size"));
  }
  if (crc32(entries) != get32(header, 88)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup entry array CRC mismatch"));
  }
  if (crc32WithZeroedField(header.left(int(GptLayout::kHeaderSize)), 16, 4) != get32(header, 16)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup header CRC mismatch"));
  }
  if (get64(header, 24) != expectedDiskSectors - 1) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup is not at the end of the device"));
  }
  if (get64(header, 72) != expectedDiskSectors - GptLayout::kBackupSectors) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup entry array is misplaced"));
  }
  if (get64(header, 32) != 1 || get64(header, 40) != GptLayout::kFirstUsableLba
      || get64(header, 48) != GptLayout::lastUsableLba(expectedDiskSectors)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "GPT backup partition bounds do not match the primary header"));
  }

  readGptEntries(entries, get32(header, 80), get32(header, 84), parts);

  if (error != nullptr) {
    error->clear();
  }
  return true;
}

QByteArray PartitionTable::hybridMbrFrom(const QString &imagePath, QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return QByteArray();
  };

  QFile file(imagePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "failed to open image: %1").arg(file.errorString()));
  }
  if (file.size() < kSectorSize) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "image is smaller than a single sector"));
  }

  const QByteArray mbr = file.read(kSectorSize);
  if (mbr.size() != kSectorSize) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "failed to read the first sector of the image"));
  }

  const bool signature = quint8(mbr[510]) == 0x55 && quint8(mbr[511]) == 0xAA;
  if (!signature) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "image has no hybrid MBR: BIOS boot is not guaranteed"));
  }

  bool anyEntry = false;
  for (int i = 446; i < 510; ++i) {
    if (quint8(mbr[i]) != 0) {
      anyEntry = true;
      break;
    }
  }
  if (!anyEntry) {
    return fail(QCoreApplication::translate("lufus::PartitionTable", "image has no hybrid MBR: BIOS boot is not guaranteed"));
  }

  if (error != nullptr) {
    error->clear();
  }
  return mbr;
}

QString PartitionTable::describe(const QVector<MbrPartition> &parts)
{
  QStringList lines;
  for (int i = 0; i < parts.size() && i < 4; ++i) {
    const MbrPartition &part = parts.at(i);
    lines << QCoreApplication::translate("lufus::PartitionTable", "partition %1: %2, starts at LBA %3, %4 sectors%5")
                 .arg(i + 1)
                 .arg(quint8(part.type), 2, 16, QLatin1Char('0'))
                 .arg(part.firstLba)
                 .arg(part.sectors)
                 .arg(part.bootable ? QCoreApplication::translate("lufus::PartitionTable", ", active") : QString());
  }
  return lines.join(QStringLiteral("; "));
}

} // namespace lufus