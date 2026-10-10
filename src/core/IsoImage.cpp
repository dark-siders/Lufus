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
  //    а также ищем root=live: в загрузочных конфигах (grub.cfg, isolinux.cfg).
  //    Заодно определяем семейство дистрибутива и загрузчик (isolinux/syslinux/grub). ---
  const LiveImageInfo live = IsoImage::detectLive(imagePath);
  info.isLive = live.isLive;
  info.distroId = live.distroId;
  info.bootloader = live.bootloader;

  info.valid = true;
  if (error != nullptr) {
    error->clear();
  }
  return info;
}

namespace {

/// Прочитать содержимое записи (не более maxBytes) в массив: используется для
/// небольших конфигов и загрузочного сектора isolinux.bin
QByteArray readEntryData(struct archive *a, int64_t size, int maxBytes)
{
  if (size <= 0) {
    return QByteArray();
  }
  const qint64 wanted = qMin<qint64>(size, maxBytes);
  QByteArray data;
  data.reserve(int(wanted));
  char buffer[16384];
  qint64 got = 0;
  while (got < wanted) {
    const qint64 chunk = qMin<qint64>(qint64(sizeof(buffer)), wanted - got);
    const ssize_t n = archive_read_data(a, buffer, size_t(chunk));
    if (n <= 0) {
      break;
    }
    data.append(buffer, int(n));
    got += n;
  }
  return data;
}

/// Версия Syslinux/isolinux из содержимого загрузочного сектора.
/// Надёжнее всего строка «isolinux 6.04 …»; иначе ищем шаблон «N.NN».
QString parseSyslinuxVersion(const QByteArray &data)
{
  if (data.isEmpty()) {
    return QString();
  }
  static const QRegularExpression banner(
      QStringLiteral("(?:iso|pxe)?linux[\\s/]+([3-6]\\.\\d{2})"),
      QRegularExpression::CaseInsensitiveOption);
  const QRegularExpressionMatch match = banner.match(QString::fromLatin1(data.left(4096)));
  if (match.hasMatch()) {
    return match.captured(1);
  }
  static const QRegularExpression generic(QStringLiteral("\\b([3-6]\\.\\d{2})\\b"));
  const QRegularExpressionMatch fallback = generic.match(QString::fromLatin1(data.left(8192)));
  if (fallback.hasMatch()) {
    return fallback.captured(1);
  }
  return QString();
}

/// Признаки семейства дистрибутива по путям внутри образа
void noteLivePath(const QString &pathLower, LiveImageInfo *info)
{
  if (pathLower.contains(QLatin1String("liveos/"))) {
    info->isLive = true;
    if (info->distroId.isEmpty()) {
      info->distroId = QStringLiteral("fedora");
    }
  }
  if (pathLower.contains(QLatin1String("casper/"))) {
    info->isLive = true;
    if (info->distroId.isEmpty()) {
      info->distroId = QStringLiteral("ubuntu");
    }
  }
  if (pathLower.contains(QLatin1String("airootfs.sfs")) || pathLower.startsWith(QLatin1String("arch/"))) {
    info->isLive = true;
    if (info->distroId.isEmpty()) {
      info->distroId = QStringLiteral("arch");
    }
  }
  if (pathLower.contains(QLatin1String("opensuse"))) {
    info->isLive = true;
    if (info->distroId.isEmpty()) {
      info->distroId = QStringLiteral("opensuse");
    }
  }
  if (pathLower.contains(QLatin1String("nix-store.squashfs")) || pathLower.contains(QLatin1String("nixos"))) {
    info->isLive = true;
    if (info->distroId.isEmpty()) {
      info->distroId = QStringLiteral("nixos");
    }
  }
}

/// Один проход по архиву: Live-признаки, семейство дистрибутива и загрузчик
LiveImageInfo scanForLive(struct archive *a)
{
  LiveImageInfo info;
  struct archive_entry *entry;
  int r;

  while ((r = archive_read_next_header(a, &entry)) == ARCHIVE_OK) {
    const char *path = archive_entry_pathname(entry);
    if (!path) {
      continue;
    }

    const QString lower = QString::fromUtf8(path).toLower();
    noteLivePath(lower, &info);

    //--- isolinux.bin: загрузочный сектор. Он же несёт версию Syslinux ---
    if (lower.endsWith(QLatin1String("isolinux.bin"))) {
      if (info.bootloader.isEmpty() || info.bootloader == QLatin1String("grub")) {
        info.bootloader = QStringLiteral("isolinux");
      }
      if (info.syslinuxVersion.isEmpty()) {
        info.syslinuxVersion = parseSyslinuxVersion(
            readEntryData(a, archive_entry_size(entry), 64 * 1024));
      }
      archive_read_data_skip(a);
      continue;
    }

    if (lower.endsWith(QLatin1String("syslinux.cfg")) || lower.contains(QLatin1String("syslinux/"))) {
      if (info.bootloader.isEmpty()) {
        info.bootloader = QStringLiteral("syslinux");
      }
    }
    if (lower.contains(QLatin1String("grub.cfg")) || lower.contains(QLatin1String("/grub/"))) {
      if (info.bootloader.isEmpty()) {
        info.bootloader = QStringLiteral("grub");
      }
    }

    //--- Загрузочные конфиги: ищем root=live: (Fedora) и CDLABEL ---
    if (lower.endsWith(QLatin1String(".cfg")) || lower.endsWith(QLatin1String(".conf"))) {
      const bool relevant = lower.contains(QLatin1String("grub")) || lower.contains(QLatin1String("isolinux"))
                            || lower.contains(QLatin1String("syslinux")) || lower.contains(QLatin1String("boot"));
      if (relevant) {
        const QByteArray data = readEntryData(a, archive_entry_size(entry), 200 * 1024);
        if (data.contains("root=live:") || data.contains("root=live ") || data.contains("root=live\t")
            || data.contains("CDLABEL")) {
          info.isLive = true;
        }
      }
    }

    archive_read_data_skip(a);
  }

  return info;
}

} // namespace

bool IsoImage::detectLinuxLive(const QString &imagePath)
{
  return IsoImage::detectLive(imagePath).isLive;
}

LiveImageInfo IsoImage::detectLive(const QString &imagePath)
{
  LiveImageInfo info;

  struct archive *a = archive_read_new();
  if (!a) {
    return info;
  }
  archive_read_support_format_all(a);
  archive_read_support_filter_all(a);

  if (archive_read_open_filename(a, imagePath.toUtf8().constData(), 10240) != ARCHIVE_OK) {
    archive_read_free(a);
    return info;
  }

  info = scanForLive(a);

  archive_read_close(a);
  archive_read_free(a);
  return info;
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