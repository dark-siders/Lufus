#include "core/windows/WindowsImage.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#if defined(LUFUS_HAVE_LIBARCHIVE)
#include <archive.h>
#include <archive_entry.h>
#endif

namespace lufsus {

namespace {

constexpr qint64 kBlockSize = 64 * 1024;
constexpr qint64 kEiCfgLimit = 64 * 1024;
/// Файл больше 4 ГБ не помещается в FAT32 — понадобится NTFS
constexpr quint64 k4GiB = 4ull * 1024 * 1024 * 1024;

/// Путь внутри образа в нормализованном виде: нижний регистр, прямые слэши, без ведущих «./»
QString normalizePath(const QString &path)
{
  QString result = path;
  result.replace(QLatin1Char('\\'), QLatin1Char('/'));
  while (result.startsWith(QLatin1String("./"))) {
    result.remove(0, 2);
  }
  if (result.startsWith(QLatin1Char('/'))) {
    result.remove(0, 1);
  }
  return result.toLower();
}

/// Номер сборки из строки Build: «22631.4169» → 22631, «10.0.19045» → 19045
/// Берём первую группу цифр длиной от четырёх, иначе — первую вообще
int parseBuildNumber(const QString &value)
{
  static const QRegularExpression digits(QStringLiteral("\\d+"));
  int fallback = 0;
  QRegularExpressionMatchIterator it = digits.globalMatch(value);
  while (it.hasNext()) {
    const QRegularExpressionMatch match = it.next();
    const QString group = match.captured();
    if (fallback == 0) {
      fallback = group.toInt();
    }
    if (group.size() >= 4) {
      return group.toInt();
    }
  }
  return fallback;
}

/// Разбор ei.cfg: секции [Channel], [Version], [EditionID], [Language]
void parseEiCfg(const QByteArray &data, WindowsImageInfo &info)
{
  info.eiCfg = QString::fromUtf8(data).trimmed();

  static const QRegularExpression separators(QStringLiteral("\r\n|\n|\r"));
  const QStringList lines = QString::fromUtf8(data).split(separators);
  QString section;
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1Char(';'))) {
      continue;
    }
    if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
      section = line.mid(1, line.size() - 2).trimmed().toLower();
      continue;
    }

    const int eq = line.indexOf(QLatin1Char('='));
    if (eq < 0) {
      //--- В ei.cfg значения секций идут просто строками, без знака «=» ---
      if (info.channel.isEmpty() && section == QLatin1String("channel")) {
        info.channel = line;
      } else if (info.editionId.isEmpty() && section == QLatin1String("editionid")) {
        info.editionId = line;
      } else if (info.languageCode.isEmpty() && section == QLatin1String("language")) {
        info.languageCode = line;
      }
      continue;
    }

    const QString key = line.left(eq).trimmed().toLower();
    const QString value = line.mid(eq + 1).trimmed();
    if (key == QLatin1String("build")) {
      info.build = parseBuildNumber(value);
    } else if (key == QLatin1String("editionid") && info.editionId.isEmpty()) {
      info.editionId = value;
    } else if (key == QLatin1String("language") && info.languageCode.isEmpty()) {
      info.languageCode = value;
    } else if (key == QLatin1String("channel") && info.channel.isEmpty()) {
      info.channel = value;
    }
  }
}

/// Общие выводы после разбора: вид образа, необходимость обхода OOBE, замечания
void finalize(WindowsImageInfo &info)
{
  info.isWindows = info.hasInstallWim || info.hasInstallEsd;
  info.isWindows11 = info.isWindows && info.build >= 22000;
  info.needsOnlineAccountBypass = WindowsImage::needsOnlineAccountBypass(info.build);
  info.installImageExceeds4GiB = info.installImageSize > k4GiB;
  info.valid = true;

  if (info.isWindows && !info.hasBootWim) {
    info.notes.append(QCoreApplication::translate(
        "lufsus::WindowsImage",
        "sources/boot.wim not found: the hardware requirements bypass will not work"));
  }
  if (info.installImageExceeds4GiB) {
    info.notes.append(QCoreApplication::translate(
        "lufsus::WindowsImage",
        "the install image is larger than 4 GB: an NTFS partition is required"));
  }
}

#if defined(LUFUS_HAVE_LIBARCHIVE)

/// Чтение не более limit байт текущей записи архива
QByteArray readEntryData(struct archive *source, qint64 limit)
{
  QByteArray data;
  const void *block = nullptr;
  size_t length = 0;
  la_int64_t offset = 0;
  while (archive_read_data_block(source, &block, &length, &offset) == ARCHIVE_OK) {
    if (data.size() + static_cast<qint64>(length) > limit) {
      archive_read_data_skip(source);
      break;
    }
    data.append(static_cast<const char *>(block), static_cast<int>(length));
  }
  return data;
}

bool scanIso(const QString &imagePath, WindowsImageInfo &info, QByteArray &eiCfg)
{
  struct archive *source = archive_read_new();
  if (source == nullptr) {
    return false;
  }
  archive_read_support_format_iso9660(source);
  //--- UDF-содержимое читаем по ISO9660-части: образы Windows двухуровневые ---
  archive_read_support_filter_none(source);

  if (archive_read_open_filename(source, QFile::encodeName(imagePath).constData(), kBlockSize)
      != ARCHIVE_OK) {
    archive_read_free(source);
    return false;
  }

  struct archive_entry *entry = nullptr;
  while (archive_read_next_header(source, &entry) == ARCHIVE_OK) {
    const QString path =
        normalizePath(QString::fromUtf8(archive_entry_pathname_utf8(entry)));
    const bool regular = archive_entry_filetype(entry) == AE_IFREG;
    const quint64 size =
        regular ? quint64(qMax<la_int64_t>(0, archive_entry_size(entry))) : 0;

    //--- Проецируемый объём: сумма обычных файлов, которые попадут на носитель ---
    if (regular) {
      info.contentSize += size;
    }

    if (path == QLatin1String("ei.cfg")) {
      eiCfg = readEntryData(source, kEiCfgLimit);
      continue;
    }

    if (regular && path.startsWith(QLatin1String("sources/"))) {
      if (path == QLatin1String("sources/install.wim")) {
        info.hasInstallWim = true;
        info.installImageSize = size;
        info.installImagePath = QStringLiteral("sources/install.wim");
      } else if (path == QLatin1String("sources/install.esd")) {
        info.hasInstallEsd = true;
        //--- WIM предпочтительнее: если встретится позже, он перезапишет путь ---
        if (!info.hasInstallWim) {
          info.installImageSize = size;
          info.installImagePath = QStringLiteral("sources/install.esd");
        }
      } else if (path == QLatin1String("sources/boot.wim")) {
        info.hasBootWim = true;
        info.bootImagePath = QStringLiteral("sources/boot.wim");
      } else if (path == QLatin1String("sources/winre.wim")) {
        info.hasRecoveryWim = true;
        info.recoveryImagePath = QStringLiteral("sources/winre.wim");
      } else if (path == QLatin1String("sources/appraiserres.dll")) {
        info.hasAppraiserRes = true;
      } else if (path == QLatin1String("sources/skusipolicy.p7b")) {
        info.hasSkuSiPolicy = true;
      }
    }

    archive_read_data_skip(source);
  }

  archive_read_close(source);
  archive_read_free(source);
  return true;
}

#endif // LUFUS_HAVE_LIBARCHIVE

} // namespace

bool WindowsImage::needsOnlineAccountBypass(int build)
{
  //--- Windows 11 22H2 (22621) и новее: OOBE требует сетевую учётную запись Microsoft ---
  return build >= 22621;
}

WindowsImageInfo WindowsImage::inspectIso(const QString &imagePath, QString *error)
{
  const auto fail = [error](const QString &message) {
    if (error != nullptr) {
      *error = message;
    }
    return WindowsImageInfo{};
  };

  const QFileInfo imageInfo(imagePath);
  if (!imageInfo.exists() || !imageInfo.isFile()) {
    return fail(QCoreApplication::translate("lufsus::WindowsImage", "image not found: %1")
                    .arg(imagePath));
  }

#if defined(LUFUS_HAVE_LIBARCHIVE)
  WindowsImageInfo info;
  QByteArray eiCfg;
  if (!scanIso(imagePath, info, eiCfg)) {
    return fail(QCoreApplication::translate("lufsus::WindowsImage", "failed to read the image: %1")
                    .arg(imagePath));
  }
  parseEiCfg(eiCfg, info);
  finalize(info);
  if (error != nullptr) {
    error->clear();
  }
  return info;
#else
  return fail(QCoreApplication::translate(
      "lufsus::WindowsImage",
      "Windows detection requires libarchive: rebuild with LUFUS_WITH_LIBARCHIVE"));
#endif
}

WindowsImageInfo WindowsImage::inspectDirectory(const QString &rootDir)
{
  WindowsImageInfo info;

  const QDir root(rootDir);
  if (!root.exists()) {
    return info;   //--- Корня нет: разбора не было, info.valid остаётся false ---
  }

  const QDir sources(root.filePath(QStringLiteral("sources")));
  if (sources.exists()) {
    const auto fileInfo = [&sources](const QString &name) {
      const QFileInfo file(sources.filePath(name));
      return file.exists() && file.isFile() ? file : QFileInfo();
    };

    const QFileInfo installWim = fileInfo(QStringLiteral("install.wim"));
    const QFileInfo installEsd = fileInfo(QStringLiteral("install.esd"));
    const QFileInfo bootWim = fileInfo(QStringLiteral("boot.wim"));
    const QFileInfo winreWim = fileInfo(QStringLiteral("winre.wim"));

    info.hasInstallWim = installWim.exists();
    info.hasInstallEsd = installEsd.exists();
    info.hasBootWim = bootWim.exists();
    info.hasRecoveryWim = winreWim.exists();
    info.hasAppraiserRes = fileInfo(QStringLiteral("appraiserres.dll")).exists();
    info.hasSkuSiPolicy = fileInfo(QStringLiteral("SkuSiPolicy.p7b")).exists();

    //--- Приоритет у WIM: с ним доступен выбор редакции и офлайн-правка ---
    if (info.hasInstallWim) {
      info.installImagePath = QStringLiteral("sources/install.wim");
      info.installImageSize = quint64(installWim.size());
    } else if (info.hasInstallEsd) {
      info.installImagePath = QStringLiteral("sources/install.esd");
      info.installImageSize = quint64(installEsd.size());
    }
    if (info.hasBootWim) {
      info.bootImagePath = QStringLiteral("sources/boot.wim");
    }
    if (info.hasRecoveryWim) {
      info.recoveryImagePath = QStringLiteral("sources/winre.wim");
    }
  }

  const QFileInfo eiCfg(QDir(rootDir).filePath(QStringLiteral("ei.cfg")));
  if (eiCfg.exists() && eiCfg.isFile() && eiCfg.size() <= kEiCfgLimit) {
    QFile file(eiCfg.filePath());
    if (file.open(QIODevice::ReadOnly)) {
      parseEiCfg(file.read(kEiCfgLimit), info);
    }
  }

  finalize(info);
  return info;
}

QString WindowsImage::describe(const WindowsImageInfo &info)
{
  if (!info.valid || !info.isWindows) {
    return QCoreApplication::translate("lufsus::WindowsImage", "not a Windows installation image");
  }
  QString text = info.isWindows11 ? QStringLiteral("Windows 11") : QStringLiteral("Windows 10");
  if (info.build > 0) {
    text += QStringLiteral(" (build %1)").arg(info.build);
  }
  if (!info.editionId.isEmpty()) {
    text += QStringLiteral(" %1").arg(info.editionId);
  }
  return text;
}

bool WindowsImage::fitsDevice(const WindowsImageInfo &info, quint64 deviceBytes)
{
  if (info.contentSize == 0) {
    return true;   // объём неизвестен — решение принимает планировщик разметки
  }
  return deviceBytes >= info.contentSize;
}

} // namespace lufsus