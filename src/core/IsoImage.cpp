#include "core/IsoImage.h"

#include "core/Types.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <archive.h>
#include <archive_entry.h>

#include <cstring>

namespace lufsus {

namespace {
constexpr int kSectorSize = 2048;
constexpr int kPvdLba = 16;
constexpr int kBootRecordLba = 17;

/// Поле ISO9660 в кодировке d-characters: обрезаем пробелы по краям, внутри сохраняем
QString trimField(const QByteArray &data, int offset, int length)
{
  QByteArray raw = data.mid(offset, length);
  while (raw.startsWith(' ')) {
    raw.remove(0, 1);
  }
  while (raw.endsWith(' ')) {
    raw.chop(1);
  }
  return QString::fromLatin1(raw);
}

QString parseIsoDate(const QByteArray &data, int offset)
{
  const QByteArray raw = data.mid(offset, 16);
  if (raw.size() < 16) {
    return QString();
  }
  //--- Формат: ГГГГММДДЧЧММССД±ЧЧММ, последний байт в десятках часа ---
  const QString text = QString::fromLatin1(raw.left(15));
  const QDate date = QDate::fromString(text.left(8), QStringLiteral("yyyyMMdd"));
  const QTime time = QTime::fromString(text.mid(8), QStringLiteral("HHmmss"));
  if (!date.isValid() || !time.isValid()) {
    return QString();
  }
  const int tenths = raw.at(15) == ' ' ? 0 : (raw.at(15) - '0');
  return QDateTime(date, time).addSecs(tenths * 360).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

/// ISO9660: both-endian 32-bit (LE at offset, BE at offset+4)
quint32 readBothEndian32(const QByteArray &data, int offset)
{
  const quint32 le = quint32(quint8(data[offset])) |
                     (quint32(quint8(data[offset + 1])) << 8) |
                     (quint32(quint8(data[offset + 2])) << 16) |
                     (quint32(quint8(data[offset + 3])) << 24);
  return le;
}

quint16 readBothEndian16(const QByteArray &data, int offset)
{
  // ISO9660: LE at offset, BE at offset+2
  const quint16 le = quint16(quint8(data[offset])) |
                     (quint16(quint8(data[offset + 1])) << 8);
  return le;
}

/// Заголовок первого сектора: у ISO9660 это «CD001»
bool hasIsoSignature(const QByteArray &sector)
{
  return sector.size() >= kSectorSize && sector.mid(1, 5) == QByteArrayLiteral("CD001");
}

} // namespace

bool IsoImage::looksLikeIso(const QString &imagePath)
{
  QFile file(imagePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return false;
  }
  if (!file.seek(kPvdLba * kSectorSize)) {
    return false;
  }
  const QByteArray pvd = file.read(kSectorSize);
  if (!hasIsoSignature(pvd)) {
    return false;
  }
  return quint8(pvd[0]) == 1;   // основной дескриптор тома
}

IsoImageInfo IsoImage::inspect(const QString &imagePath, QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return IsoImageInfo{};
  };

  IsoImageInfo info;
  const QFileInfo fileInfo(imagePath);
  if (!fileInfo.exists() || !fileInfo.isFile()) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "image not found: %1").arg(imagePath));
  }
  info.fileSize = quint64(fileInfo.size());

  QFile file(imagePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "failed to open image: %1").arg(file.errorString()));
  }

  if (!file.seek(kPvdLba * kSectorSize)) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "image is smaller than 32 KB: PVD not found"));
  }
  const QByteArray pvd = file.read(kSectorSize);
  if (pvd.size() != kSectorSize) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "failed to read the PVD"));
  }
  if (!hasIsoSignature(pvd) || quint8(pvd[0]) != 1) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "image has no ISO9660 primary volume descriptor"));
  }
  if (quint8(pvd[6]) != 1) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "unsupported volume descriptor version: %1").arg(quint8(pvd[6])));
  }

  info.logicalBlockSize = readBothEndian16(pvd, 128);
  if (info.logicalBlockSize == 0) {
    info.logicalBlockSize = kSectorSize;
  }

  info.volumeSpaceSize = readBothEndian32(pvd, 80);
  info.volumeLabel = trimField(pvd, 40, 32);
  info.systemId = trimField(pvd, 8, 32);
  info.publisher = trimField(pvd, 318, 128);
  info.applicationId = trimField(pvd, 574, 128);
  info.creationDate = parseIsoDate(pvd, 813);

  if (info.volumeSpaceSize == 0) {
    return fail(QCoreApplication::translate("lufsus::IsoImage", "PVD reports zero volume space size"));
  }
  info.contentSize = quint64(info.volumeSpaceSize) * info.logicalBlockSize;

  //--- Запись El Torito лежит в следующем секторе и ссылается на каталог загрузки ---
  if (file.seek(kBootRecordLba * kSectorSize)) {
    const QByteArray bootRecord = file.read(kSectorSize);
    if (hasIsoSignature(bootRecord) && quint8(bootRecord[0]) == 0) {
      info.hasElTorito = true;
      info.elToritoPlatform = quint8(bootRecord[7]);
      info.bootCatalogLba = readBothEndian32(bootRecord, 71);
    }
  }

  if (info.hasElTorito && info.bootCatalogLba > 0) {
    //--- Запись проверки каталога: платформа и подпись 0x55AA в конце сектора ---
    if (file.seek(qint64(info.bootCatalogLba) * info.logicalBlockSize)) {
      const QByteArray catalog = file.read(kSectorSize);
      const bool signature = catalog.size() == kSectorSize && quint8(catalog[510]) == 0x55
                             && quint8(catalog[511]) == 0xAA;
      if (quint8(catalog[0]) == 1 && signature) {
        info.elToritoPlatform = quint8(catalog[1]);
      }
      info.bootable = signature && info.elToritoPlatform != 0;
    }
  }

  //--- Гибридная MBR: есть подпись загрузчика и нет ни одной валидной записи раздела ---
  if (file.seek(0)) {
    const QByteArray mbr = file.read(kSectorSize);
    if (mbr.size() == kSectorSize && quint8(mbr[510]) == 0x55 && quint8(mbr[511]) == 0xAA) {
      bool anyEntry = false;
      for (int i = 446; i < 510; ++i) {
        if (quint8(mbr[i]) != 0) {
          anyEntry = true;
          break;
        }
      }
      info.hybrid = anyEntry;
    }
  }

  //--- Детект Linux Live: сканируем образ через libarchive на наличие LiveOS/, casper/,
  //    а также ищем root=live: в загрузочных конфигах (grub.cfg, isolinux.cfg) ---
  info.isLive = IsoImage::detectLinuxLive(imagePath);

  info.valid = true;
  if (error != nullptr) {
    error->clear();
  }
  return info;
}

static bool scanForLivePatterns(struct archive *a)
{
  struct archive_entry *entry;
  int r;
  bool hasLiveOS = false;
  bool hasCasper = false;
  bool hasRootLive = false;

  while ((r = archive_read_next_header(a, &entry)) == ARCHIVE_OK) {
    const char *path = archive_entry_pathname(entry);
    if (!path) {
      continue;
    }

    // Ищем LiveOS/ (Fedora, RHEL, CentOS)
    if (strstr(path, "LiveOS/") || strstr(path, "LIVEOS/")) {
      hasLiveOS = true;
    }
    // Ищем casper/ (Ubuntu, Debian, Mint)
    if (strstr(path, "casper/") || strstr(path, "CASPER/")) {
      hasCasper = true;
    }

    // Ищем загрузочные конфиги и проверяем на root=live:
    QString qpath = QString::fromUtf8(path).toLower();
    if (qpath.endsWith(".cfg") || qpath.endsWith(".conf")) {
      if (qpath.contains("grub") || qpath.contains("isolinux") ||
          qpath.contains("syslinux") || qpath.contains("boot")) {
        // Читаем содержимое небольших файлов
        const int64_t size = archive_entry_size(entry);
        if (size > 0 && size < 200000) { // до 200 КБ
          QByteArray data;
          data.resize(size);
          ssize_t bytes = archive_read_data(a, data.data(), size);
          if (bytes > 0) {
            if (data.contains("root=live:") || data.contains("root=live ") ||
                data.contains("root=live\t") || data.contains("CDLABEL")) {
              hasRootLive = true;
            }
          }
        }
      }
    }

    // Пропускаем содержимое для следующего файла
    archive_read_data_skip(a);
  }

  return hasLiveOS || hasCasper || hasRootLive;
}

bool IsoImage::detectLinuxLive(const QString &imagePath)
{
  struct archive *a = archive_read_new();
  if (!a) {
    return false;
  }
  archive_read_support_format_all(a);
  archive_read_support_filter_all(a);

  int r = archive_read_open_filename(a, imagePath.toUtf8().constData(), 10240);
  if (r != ARCHIVE_OK) {
    archive_read_free(a);
    return false;
  }

  bool result = scanForLivePatterns(a);

  archive_read_close(a);
  archive_read_free(a);
  return result;
}

quint64 IsoImage::contentBytes(const IsoImageInfo &info)
{
  if (!info.valid) {
    return 0;
  }
  if (info.fileSize == 0) {
    return info.contentSize;
  }
  //--- Файл может быть обрезан: доверяем тому, что реально лежит на диске ---
  return qMin(info.fileSize, info.contentSize);
}

} // namespace lufsus