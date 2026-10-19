#include "core/WriteVerifier.h"

#include <QCoreApplication>
#include <QFile>

#include <sys/stat.h>

namespace lufsus {

namespace {
QString tr(const char *text)
{
  return QCoreApplication::translate("lufsus::WriteVerifier", text);
}
} // namespace

bool WriteVerifier::matchesFilesystemSignature(const QByteArray &sector, FileSystemKind kind)
{
  switch (kind) {
  case FileSystemKind::Fat32:
    //--- Тип ФС в BPB: "FAT32   " по смещению 0x52 ---
    return sector.size() >= 0x57 && sector.mid(0x52, 5) == QByteArrayLiteral("FAT32");
  case FileSystemKind::Ntfs:
    return sector.size() >= 11 && sector.mid(3, 4) == QByteArrayLiteral("NTFS");
  case FileSystemKind::Exfat:
    return sector.size() >= 11 && sector.mid(3, 5) == QByteArrayLiteral("EXFAT");
  case FileSystemKind::Ext4:
    //--- Магия ext2/3/4 0xEF53 в суперблоке по смещению 0x438; на диске
    //    little-endian, т.е. сначала 0x53, затем 0xEF ---
    return sector.size() >= 0x43A && quint8(sector[0x438]) == 0x53
           && quint8(sector[0x439]) == 0xEF;
  }
  return false;
}

WriteVerifier::Result WriteVerifier::verify(const QString &devicePath, const QVector<Region> &regions,
                                            const QVector<FilesystemProbe> &probes,
                                            const ProgressFn &progress, const CancelFn &cancelled,
                                            const quint64 expectedRdev)
{
  Result result;

  quint64 total = 0;
  for (const Region &region : regions) {
    total += quint64(region.data.size());
  }
  total += quint64(probes.size()) * quint64(kProbeBytes);
  if (total == 0) {
    result.ok = true;
    return result;
  }

  QFile device(devicePath);
  if (!device.open(QIODevice::ReadOnly)) {
    result.error = tr("Cannot open the device for verification: %1").arg(devicePath);
    return result;
  }
  //--- Сверка идентичности: после записи узел могут подменить — тогда
  //    «проверка» сверяла бы не то, что мы записали ---
  if (expectedRdev != 0) {
    struct stat deviceStat {};
    if (::fstat(device.handle(), &deviceStat) != 0
        || quint64(deviceStat.st_rdev) != expectedRdev) {
      result.error = QCoreApplication::translate("lufsus", "Device identity mismatch: %1")
                         .arg(devicePath);
      return result;
    }
  }

  quint64 done = 0;
  const auto tick = [&]() {
    if (progress) {
      progress(done, total);
    }
  };

  //--- Регионы: читаем и сверяем байт в байт ---
  for (const Region &region : regions) {
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.error = tr("Verification cancelled");
      return result;
    }
    if (!device.seek(qint64(region.offset))) {
      result.error = tr("Cannot seek to %1 for verification").arg(region.offset);
      return result;
    }
    const QByteArray actual = device.read(region.data.size());
    if (actual.size() != region.data.size()) {
      result.mismatch = true;
      result.error = tr("Verification failed: short read in %1").arg(region.label);
      return result;
    }
    if (actual != region.data) {
      qsizetype diff = 0;
      while (diff < actual.size() && actual[diff] == region.data[diff]) {
        ++diff;
      }
      result.mismatch = true;
      result.error = tr("Verification failed: %1 differs at offset %2").arg(region.label).arg(diff);
      return result;
    }
    done += quint64(region.data.size());
    result.bytesVerified += quint64(region.data.size());
    tick();
  }

  //--- Разделы: проверяем, что ФС действительно создана ---
  for (const FilesystemProbe &probe : probes) {
    if (cancelled && cancelled()) {
      result.cancelled = true;
      result.error = tr("Verification cancelled");
      return result;
    }
    if (!device.seek(qint64(probe.offset))) {
      result.error = tr("Cannot seek to %1 for verification").arg(probe.offset);
      return result;
    }
    const QByteArray sector = device.read(kProbeBytes);
    if (!matchesFilesystemSignature(sector, probe.kind)) {
      result.mismatch = true;
      result.error = tr("Verification failed: no %1 filesystem found in %2")
                         .arg(fileSystemName(probe.kind), probe.label);
      return result;
    }
    done += quint64(kProbeBytes);
    result.bytesVerified += quint64(kProbeBytes);
    tick();
  }

  result.ok = true;
  return result;
}

} // namespace lufsus
