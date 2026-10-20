#include "src/IsoImageBuilder.h"

#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QVector>

namespace lufus {

namespace {

constexpr quint32 kSectorSize = 2048;
constexpr quint32 kPvdLba = 16;
constexpr quint32 kBootRecordLba = 17;
constexpr quint32 kTerminatorLba = 18;

QByteArray sector()
{
  return QByteArray(int(kSectorSize), '\0');
}

void writeStr(QByteArray &data, int offset, int length, const QString &text)
{
  QByteArray value = text.left(length).toLatin1();
  value = value.leftJustified(length, ' ');
  data.replace(offset, length, value);
}

/// Числа в ISO9660 хранятся в обоих концах: LE по младшему адресу, затем BE
void putBothEndian32(QByteArray &data, int offset, quint32 value)
{
  for (int i = 0; i < 4; ++i) {
    data[offset + i] = char((value >> (8 * i)) & 0xFF);       // LE
    data[offset + 4 + i] = char((value >> (8 * (3 - i))) & 0xFF); // BE
  }
}

void putBothEndian16(QByteArray &data, int offset, quint16 value)
{
  for (int i = 0; i < 2; ++i) {
    data[offset + i] = char((value >> (8 * i)) & 0xFF);       // LE
    data[offset + 2 + i] = char((value >> (8 * (1 - i))) & 0xFF); // BE
  }
}

/// Дата записи каталога: год от 1900, месяц, день, час, минута, секунда, смещение
void putRecordingDate(QByteArray &data, int offset, const QDateTime &when)
{
  data[offset + 0] = char(quint8(when.date().year() - 1900));
  data[offset + 1] = char(quint8(when.date().month()));
  data[offset + 2] = char(quint8(when.date().day()));
  data[offset + 3] = char(quint8(when.time().hour()));
  data[offset + 4] = char(quint8(when.time().minute()));
  data[offset + 5] = char(quint8(when.time().second()));
  data[offset + 6] = 0;   // смещение от GMT в 15-минутных интервалах
}

/// Каталог внутри образа: своя точка экстента и список детей
/// Файл внутри образа: имя, начало и точный размер с содержимым
struct IsoFileEntry {
  QString name;
  quint32 lba = 0;
  quint32 size = 0;
  QByteArray content;   ///< Пусто, если содержимое не задано явно
  bool hardlink = false; ///< Запись-ссылка: делит экстент с целью, данных не пишет
};

struct DirNode {
  QString path;              ///< Полный путь внутри образа, у корня пусто
  QString name;              ///< Имя относительно родителя
  int parent = -1;
  QVector<int> children;        ///< Индексы DirNode
  QVector<IsoFileEntry> files;  ///< Файлы каталога
  quint32 lba = 0;
  quint32 sectors = 0;
};

/// Запись каталога ISO9660 по ECMA-119: длина, LBA и размер в обоих концах, имя в конце
int putDirectoryRecord(QByteArray &data, int offset, const QByteArray &identifier, quint32 extent,
                       quint32 size, bool isDirectory, const QDateTime &when)
{
  const int identifierLength = identifier.size();
  //--- Нечётное имя не требует выравнивания, чётное — требует одного нулевого байта ---
  const int recordLength = 33 + identifierLength + (identifierLength % 2 == 0 ? 1 : 0);
  if (offset + recordLength > data.size()) {
    return 0;
  }

  data[offset + 0] = char(quint8(recordLength));
  data[offset + 1] = 0;                       // расширенная запись не используется
  putBothEndian32(data, offset + 2, extent);
  putBothEndian32(data, offset + 10, size);
  putRecordingDate(data, offset + 18, when);
  data[offset + 25] = char(isDirectory ? 0x02 : 0x00);
  data[offset + 26] = 0;                      // размер единицы файла
  data[offset + 27] = 0;                      // величина промежутка
  putBothEndian16(data, offset + 28, 1);      // номер тома
  data[offset + 32] = char(quint8(identifierLength));
  data.replace(offset + 33, identifierLength, identifier);

  return recordLength;
}

/// Имя файла в ISO9660: верхний регистр и расширение через точку
QByteArray isoIdentifier(const QString &name)
{
  const QString upper = name.left(30).toUpper();
  return upper.toLatin1();
}

/// Таблица путей: запись на каталог, номера каталогов с единицы, у корня имя пустое
QByteArray buildPathTable(const QVector<DirNode> &nodes, bool typeL)
{
  QByteArray table;
  for (int index = 0; index < nodes.size(); ++index) {
    const DirNode &node = nodes.at(index);
    const QByteArray identifier = index == 0 ? QByteArray() : isoIdentifier(node.name);

    QByteArray record(10 + identifier.size(), '\0');
    record[0] = char(quint8(identifier.size()));
    record[1] = 0;   // длина расширенной записи

    const quint32 extent = node.lba;
    const quint32 parent = node.parent >= 0 ? quint32(node.parent + 1) : 1;
    if (typeL) {
      record[2] = char(extent & 0xFF);
      record[3] = char((extent >> 8) & 0xFF);
      record[4] = char((extent >> 16) & 0xFF);
      record[5] = char((extent >> 24) & 0xFF);
      record[6] = char((extent >> 24) & 0xFF);
      record[7] = char((extent >> 16) & 0xFF);
      record[8] = char(parent & 0xFF);
      record[9] = char((parent >> 8) & 0xFF);
    } else {
      record[2] = char((extent >> 24) & 0xFF);
      record[3] = char((extent >> 16) & 0xFF);
      record[4] = char((extent >> 8) & 0xFF);
      record[5] = char(extent & 0xFF);
      record[6] = char((parent >> 8) & 0xFF);
      record[7] = char(parent & 0xFF);
      record[8] = 0;
      record[9] = 0;
    }
    if (!identifier.isEmpty()) {
      record.replace(10, identifier.size(), identifier);
    }
    if (identifier.size() % 2 == 0) {
      record[10 + identifier.size()] = 0;   // выравнивание до границы слова
    }

    table.append(record);
  }

  return table.leftJustified(int(kSectorSize), '\0');
}

QByteArray buildPvd(const IsoImageBuilder::Options &options, quint32 rootLba, quint32 rootBytes,
                    quint32 pathTableBytes, quint32 pathTableLba, quint32 pathTableMLba)
{
  QByteArray pvd = sector();
  pvd[0] = 1;                                  // основной дескриптор тома
  pvd.replace(1, 5, QByteArrayLiteral("CD001"));
  pvd[6] = 1;                                  // версия дескриптора

  writeStr(pvd, 8, 32, options.systemId);
  writeStr(pvd, 40, 32, options.volumeLabel);
  putBothEndian32(pvd, 80, options.volumeSpaceSectors);
  writeStr(pvd, 318, 128, options.publisher);
  writeStr(pvd, 574, 128, options.applicationId);

  const QDateTime now = QDateTime::currentDateTime();
  writeStr(pvd, 813, 16, now.toString(QStringLiteral("yyyyMMddHHmmss")) + "0");

  putBothEndian16(pvd, 128, quint16(kSectorSize));   // размер логического блока
  //--- Path table size: 8 bytes (both-endian 32) at 132..139 ---
  putBothEndian32(pvd, 132, pathTableBytes);

  //--- Type-L path table LBA at 140..143 (LE), 144..147 (BE) ---
  for (int i = 0; i < 4; ++i) {
    pvd[140 + i] = char((pathTableLba >> (8 * i)) & 0xFF);        // LE
    pvd[144 + i] = char((pathTableLba >> (8 * (3 - i))) & 0xFF);  // BE
  }

  //--- Optional type-L at 144..147 already written above; must be 0 ---
  // already zero from memset

  //--- Type-M path table LBA at 148..151 (BE), 152..155 (LE) ---
  for (int i = 0; i < 4; ++i) {
    pvd[148 + i] = char((pathTableMLba >> (8 * (3 - i))) & 0xFF);  // BE
    pvd[152 + i] = char((pathTableMLba >> (8 * i)) & 0xFF);        // LE
  }

  //--- Optional type-M at 152..155 already written above; must be 0 ---
  // already zero from memset

  putBothEndian16(pvd, 120, 1);                       // разделов в наборе томов
  putBothEndian16(pvd, 124, 1);                       // номер тома в наборе
  pvd[881] = 1;                                       // версия структуры файлов ISO9660

  writeStr(pvd, 190, 128, QStringLiteral("LUF"));

  //--- Корневой каталог внутри PVD: только «точка» и ссылка на родителя ---
  putDirectoryRecord(pvd, 156, QByteArray(1, char(0x00)), rootLba, rootBytes, true, now);
  putDirectoryRecord(pvd, 156 + 34, QByteArray(1, char(0x01)), rootLba, rootBytes, true, now);

  return pvd;
}

} // namespace

QByteArray IsoImageBuilder::build(const Options &options)
{
  //--- Дерево каталогов собираем по путям файлов, как это делает настоящий образ ---
  QVector<DirNode> nodes;
  QHash<QString, int> byPath;
  nodes.append(DirNode{.path = QString(), .name = QString(), .parent = -1});
  byPath.insert(QString(), 0);

  //--- Разбор пути на каталоги: создаёт недостающие узлы и возвращает каталог-родитель ---
  const auto ensureDir = [&nodes, &byPath](const QString &path) {
    QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QString current;
    for (const QString &part : parts) {
      const QString childPath = current.isEmpty() ? part : current + QLatin1Char('/') + part;
      if (!byPath.contains(childPath)) {
        const int parent = byPath.value(current, 0);
        const int index = nodes.size();
        nodes.append(DirNode{.path = childPath, .name = part, .parent = parent});
        nodes[parent].children.append(index);
        byPath.insert(childPath, index);
      }
      current = childPath;
    }
    return current;
  };

  struct PendingFile {
    QString dirPath;
    QString name;
    QByteArray content;
  };
  QVector<PendingFile> files;

  for (const QString &raw : options.files) {
    const QString path = raw.simplified();
    if (path.isEmpty() || path.startsWith(QLatin1Char('/'))) {
      continue;
    }

    QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const QString fileName = parts.takeLast();
    if (fileName.isEmpty()) {
      continue;
    }

    const QString current = ensureDir(parts.join(QLatin1Char('/')));

    //--- Явно заданное содержимое идёт по полному пути внутри образа ---
    const QString fullPath =
        current.isEmpty() ? fileName : current + QLatin1Char('/') + fileName;
    files.append(PendingFile{.dirPath = current,
                             .name = fileName,
                             .content = options.fileContents.value(fullPath)});
  }

  //--- Раскладываем по носителю: каталоги, затем содержимое файлов ---
  quint32 nextLba = kTerminatorLba + 1;
  if (options.elTorito || options.hybrid) {
    nextLba += 1;   // каталог загрузки
  }

  //--- libarchive bid читает 8 секторов (16..23) и ожидает валидные VD ---
  //--- ПВД=16, загрузка=17, терминатор=18, 19..23 должны быть пустыми/нулями ---
  const quint32 kMinDataLba = 24;
  if (nextLba < kMinDataLba) {
    nextLba = kMinDataLba;
  }

  for (DirNode &node : nodes) {
    node.lba = nextLba;
    node.sectors = 1;
    nextLba += node.sectors;
  }

  //--- Таблицы путей обязательны для настоящего ISO9660: разборщики проверяют их LBA ---
  const quint32 pathTableLba = nextLba;
  const quint32 pathTableMLba = nextLba + 1;
  nextLba += 2;

  quint64 neededSectors = nextLba;
  for (const PendingFile &file : files) {
    const quint32 contentSize =
        file.content.isEmpty() ? options.fileContentSize : quint32(file.content.size());
    nodes[byPath.value(file.dirPath, 0)].files.append(IsoFileEntry{
        .name = file.name,
        .lba = nextLba,
        .size = contentSize,
        .content = file.content,
    });
    nextLba += (contentSize + kSectorSize - 1) / kSectorSize;
    neededSectors = nextLba;
  }

  //--- Жёсткие ссылки: запись каталога указывает на тот же экстент, что и цель,
  //    новых секторов не занимает. Такой образ для libarchive неотличим от
  //    настоящего (Debian Live: live/initrd.img-<ver> → live/initrd.img). ---
  const auto findFile = [&nodes, &byPath](const QString &fullPath) -> IsoFileEntry * {
    const QString path = fullPath.simplified();
    QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
      return nullptr;
    }
    const QString name = parts.takeLast();
    const QString dirPath = parts.join(QLatin1Char('/'));
    if (!byPath.contains(dirPath)) {
      return nullptr;
    }
    for (IsoFileEntry &entry : nodes[byPath.value(dirPath)].files) {
      if (entry.name == name) {
        return &entry;
      }
    }
    return nullptr;
  };

  for (auto it = options.hardlinks.constBegin(); it != options.hardlinks.constEnd(); ++it) {
    IsoFileEntry *target = findFile(it.value());
    if (target == nullptr) {
      continue;   //--- цель не найдена: ссылку не создаём ---
    }
    QStringList parts = it.key().simplified().split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
      continue;
    }
    const QString linkName = parts.takeLast();
    const QString linkDir = ensureDir(parts.join(QLatin1Char('/')));
    nodes[byPath.value(linkDir, 0)].files.append(IsoFileEntry{
        .name = linkName,
        .lba = target->lba,
        .size = target->size,
        .content = QByteArray(),
        .hardlink = true,
    });
  }

  if (neededSectors > options.volumeSpaceSectors) {
    return QByteArray();   //--- образ не помещается: тест должен это заметить ---
  }

  QByteArray image(int(kSectorSize) * int(options.volumeSpaceSectors), '\0');

  //--- Сектор 0: гибридная MBR с кодом загрузчика и подписью 0x55AA ---
  if (options.hybrid) {
    image[0] = char(0xFA);
    image[1] = char(0x33);
    image[2] = char(0xC0);
    image[3] = char(0x8E);
    image[446] = char(0x00);
    image[450] = char(0x00);
    image[454] = char(0x01);
    image[459] = char(0x08);
    image[510] = char(0x55);
    image[511] = char(0xAA);
  }

  const QDateTime now = QDateTime::currentDateTime();
  const quint32 rootBytes = quint32(nodes.at(0).sectors) * kSectorSize;
  const QByteArray pathTableL = buildPathTable(nodes, true);
  const QByteArray pathTableM = buildPathTable(nodes, false);
  image.replace(int(pathTableLba) * int(kSectorSize), pathTableL.size(), pathTableL);
  image.replace(int(pathTableMLba) * int(kSectorSize), pathTableM.size(), pathTableM);

  const QByteArray pvdData = buildPvd(options, nodes.at(0).lba, rootBytes, quint32(pathTableL.size()),
                         pathTableLba, pathTableMLba);
  image.replace(int(kPvdLba) * int(kSectorSize), kSectorSize, pvdData);

  //--- Сектор 17: запись загрузки; при elTorito ссылается на каталог загрузки ---
  quint32 bootCatalogLba = 0;
  if (options.elTorito || options.hybrid) {
    bootCatalogLba = kTerminatorLba + 1;
  }

  QByteArray bootRecord = sector();
  bootRecord[0] = 0;                              // запись загрузки
  bootRecord.replace(1, 5, QByteArrayLiteral("CD001"));
  bootRecord[6] = 1;
  bootRecord[7] = char(options.elTorito ? options.elToritoPlatform : 0x00);
  putBothEndian32(bootRecord, 71, bootCatalogLba);
  image.replace(int(kBootRecordLba) * int(kSectorSize), kSectorSize, bootRecord);

  //--- Сектор 18: дескриптор-терминатор ---
  QByteArray terminator = sector();
  terminator[0] = char(0xFF);
  terminator.replace(1, 5, QByteArrayLiteral("CD001"));
  terminator[6] = 1;
  image.replace(int(kTerminatorLba) * int(kSectorSize), kSectorSize, terminator);

  if (bootCatalogLba != 0) {
    //--- Каталог загрузки: запись проверки и запись начальной загрузки ---
    QByteArray catalog = sector();
    catalog[0] = 1;                       // проверка
    catalog[1] = char(options.elTorito ? options.elToritoPlatform : 0x00);
    catalog.replace(2, 5, QByteArrayLiteral("CD001"));
    catalog[7] = 0;
    catalog[30] = 1;                      // номер проверки
    catalog[31] = char(0x55);
    catalog[32] = char(0xAA);
    catalog[510] = char(0x55);
    catalog[511] = char(0xAA);

    QByteArray bootEntry = sector();
    bootEntry[0] = char(0x88);            // загрузочная запись
    bootEntry[1] = char(0x00);            // без эмуляции
    putBothEndian16(bootEntry, 8, 1);     // число загружаемых секторов
    putBothEndian32(bootEntry, 12, nodes.at(0).lba);
    bootEntry[510] = char(0x55);
    bootEntry[511] = char(0xAA);
    catalog.replace(32, bootEntry);

    image.replace(int(bootCatalogLba) * int(kSectorSize), kSectorSize, catalog);
  }

  //--- Содержимое файлов: заполняем сектор образа, чтобы было видно границы ---
  for (const DirNode &node : nodes) {
    for (const IsoFileEntry &file : node.files) {
      if (file.hardlink) {
        continue;   //--- ссылка делит экстент с целью: свой экстент не пишем ---
      }
      const int sectors = int((file.size + kSectorSize - 1) / kSectorSize);
      if (!file.content.isEmpty()) {
        //--- Явное содержимое пишем дословно, остаток сектора остаётся нулевым ---
        image.replace(int(file.lba) * int(kSectorSize), file.content.size(), file.content);
        continue;
      }
      for (int i = 0; i < sectors; ++i) {
        QByteArray data = QByteArray(int(kSectorSize), 'F');
        data[0] = char(file.name.toUpper().toLatin1().at(0));
        image.replace(int(file.lba + quint32(i)) * int(kSectorSize), kSectorSize, data);
      }
    }
  }

  //--- Каталоги: «точка», родитель, потом вложенные каталоги и файлы ---
  for (int index = 0; index < nodes.size(); ++index) {
    const DirNode &node = nodes.at(index);
    QByteArray directory = sector();
    const quint32 directoryBytes = quint32(node.sectors) * kSectorSize;

    int offset = 0;
    offset += putDirectoryRecord(directory, offset, QByteArray(1, char(0x00)), node.lba,
                                 directoryBytes, true, now);
    const quint32 parentLba =
        node.parent >= 0 ? nodes.at(node.parent).lba : node.lba;
    offset += putDirectoryRecord(directory, offset, QByteArray(1, char(0x01)), parentLba,
                                 directoryBytes, true, now);

    for (int childIndex : node.children) {
      const DirNode &child = nodes.at(childIndex);
      const QByteArray identifier =
          child.name == QByteArrayLiteral("..") || child.name == QByteArrayLiteral(".")
              ? QByteArray(1, char(0x00))
              : isoIdentifier(child.name);
      offset += putDirectoryRecord(directory, offset, identifier, child.lba,
                                   quint32(child.sectors) * kSectorSize, true, now);
    }

    for (const IsoFileEntry &file : node.files) {
      offset += putDirectoryRecord(directory, offset, isoIdentifier(file.name), file.lba,
                                   file.size, false, now);
    }

    image.replace(int(node.lba) * int(kSectorSize), directory.size(), directory);
  }

  return image;
}

bool IsoImageBuilder::write(const QString &path, const Options &options)
{
  const QByteArray image = build(options);
  if (image.isEmpty()) {
    return false;
  }

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  const bool ok = file.write(image) == image.size();
  file.close();
  return ok;
}

} // namespace lufus
