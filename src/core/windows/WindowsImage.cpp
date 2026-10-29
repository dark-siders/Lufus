#include "core/windows/WindowsImage.h"

#include "core/IsoExtractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

#if defined(LUFUS_HAVE_LIBARCHIVE)
#include <archive.h>
#include <archive_entry.h>
#endif

namespace lufus {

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

/// Разбор sources\\idwbinfo.txt: строка `BuildNumber=22631`.
///
/// Нужен там, где ei.cfg отсутствует (25H2/26H2): без номера сборки образ
/// подписывается как «Windows 10», и не включается обход сетевой учётной записи.
void parseIdwbinfo(const QByteArray &data, WindowsImageInfo &info)
{
  static const QRegularExpression separators(QStringLiteral("\r\n|\n|\r"));
  const QStringList lines = QString::fromUtf8(data).split(separators);
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1Char(';')) || line.startsWith(QLatin1Char('['))) {
      continue;
    }
    const int eq = line.indexOf(QLatin1Char('='));
    if (eq <= 0) {
      continue;
    }
    const QString key = line.left(eq).trimmed();
    if (key.compare(QLatin1String("BuildNumber"), Qt::CaseInsensitive) == 0) {
      info.build = parseBuildNumber(line.mid(eq + 1));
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
  if ((info.hasInstallWim || info.hasInstallEsd) && info.installImagePath.isEmpty()) {
    info.installImagePath = info.hasInstallWim ? QStringLiteral("sources/install.wim")
                                               : QStringLiteral("sources/install.esd");
  }
  info.valid = true;

  if (info.isWindows && !info.hasBootWim) {
    info.notes.append(QCoreApplication::translate(
        "lufus::WindowsImage",
        "sources/boot.wim not found: the hardware requirements bypass will not work"));
  }
  if (info.installImageExceeds4GiB) {
    info.notes.append(QCoreApplication::translate(
        "lufus::WindowsImage",
        "the install image is larger than 4 GB: an NTFS partition is required"));
  }
}

/// Цепочка признаков файлов sources/*: общая для libarchive-обхода и 7z-фолбэка
void noteSources(WindowsImageInfo &info, const QString &path, quint64 size, bool regular)
{
  if (!regular || !path.startsWith(QLatin1String("sources/"))) {
    return;
  }
  if (path == QLatin1String("sources/install.wim")) {
    info.hasInstallWim = true;
    info.installImageSize = size;
    info.installImagePath = QStringLiteral("sources/install.wim");
  } else if (path == QLatin1String("sources/install.esd")) {
    info.hasInstallEsd = true;
    //--- WIM предпочтительнее: если встретится позже, он перезапишет путь ---
    if (!info.hasInstallWim) {
      info.installImageSize = size;
      if (info.installImagePath.isEmpty()) {
        info.installImagePath = QStringLiteral("sources/install.esd");
      }
    } else if (info.installImagePath.isEmpty()) {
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

/// Чтение маленького файла из образа через 7z: x -so пишет содержимое в stdout.
/// Имена перебираются как есть — регистр в UDF/ISO9660 может отличаться.
QByteArray readFileVia7z(const QString &program, const QString &imagePath, const QStringList &names)
{
  for (const QString &name : names) {
    QProcess process;
    process.start(program, {QStringLiteral("x"), QStringLiteral("-so"), imagePath, name});
    if (!process.waitForStarted(10000) || !process.waitForFinished(60 * 1000)
        || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
      continue;
    }
    QByteArray data = process.readAllStandardOutput();
    if (data.isEmpty()) {
      continue;
    }
    if (data.size() > kEiCfgLimit) {
      data.truncate(kEiCfgLimit);
    }
    return data;
  }
  return {};
}

/// Обход содержимого через 7z (листинг -slt).
///
/// Нужен для UDF-образов Windows: в nixpkgs libarchive собран без поддержки
/// UDF, а ISO9660-часть таких образов пуста — libarchive видит только корень.
/// 7z читает UDF нормально. Возвращает false, если 7z недоступен.
bool scanVia7z(const QString &imagePath, WindowsImageInfo &info, QByteArray &eiCfg,
               QByteArray &idwbinfo)
{
  const QString program = QStandardPaths::findExecutable(QStringLiteral("7z"));
  if (program.isEmpty()) {
    return false;
  }

  QProcess list;
  list.start(program, {QStringLiteral("l"), QStringLiteral("-slt"), imagePath});
  if (!list.waitForStarted(10000) || !list.waitForFinished(5 * 60 * 1000)
      || list.exitStatus() != QProcess::NormalExit || list.exitCode() != 0) {
    return false;
  }

  //--- -slt выдаёт блоки полей, разделённые пустыми строками, после
  //    разделителя «----------» (до него — сведения об архиве целиком) ---
  QString path;
  bool folder = false;
  quint64 size = 0;
  const auto flush = [&]() {
    if (path.isEmpty()) {
      return;
    }
    const QString normalized = normalizePath(path);
    const bool regular = !folder;
    if (regular) {
      info.contentSize += size;
      if (normalized == QLatin1String("ei.cfg") && eiCfg.isEmpty()) {
        eiCfg = readFileVia7z(program, imagePath,
                              {QStringLiteral("ei.cfg"), QStringLiteral("EI.CFG")});
      } else if (normalized == QLatin1String("sources/idwbinfo.txt") && idwbinfo.isEmpty()) {
        idwbinfo = readFileVia7z(program, imagePath,
                                 {QStringLiteral("sources/idwbinfo.txt"),
                                  QStringLiteral("SOURCES/IDWBINFO.TXT")});
      }
    }
    noteSources(info, normalized, size, regular);
    path.clear();
    folder = false;
    size = 0;
  };

  const QString output = QString::fromLocal8Bit(list.readAllStandardOutput());
  const QStringList lines = output.split(QLatin1Char('\n'));
  bool inEntries = false;
  for (const QString &rawLine : lines) {
    const QString line = rawLine.trimmed();
    if (line == QLatin1String("----------")) {
      flush();
      inEntries = true;
      continue;
    }
    if (!inEntries) {
      continue;
    }
    if (line.isEmpty()) {
      flush();
    } else if (line.startsWith(QLatin1String("Path = "))) {
      path = line.mid(7);
    } else if (line.startsWith(QLatin1String("Folder = "))) {
      folder = line.mid(9) == QLatin1String("+");
    } else if (line.startsWith(QLatin1String("Size = "))) {
      size = line.mid(7).toULongLong();
    }
  }
  flush();
  return true;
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

bool scanIso(const QString &imagePath, WindowsImageInfo &info, QByteArray &eiCfg,
             QByteArray &idwbinfo)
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

    if (path == QLatin1String("sources/idwbinfo.txt")) {
      idwbinfo = readEntryData(source, kEiCfgLimit);
      continue;
    }

    noteSources(info, path, size, regular);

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
    return fail(QCoreApplication::translate("lufus::WindowsImage", "image not found: %1")
                    .arg(imagePath));
  }

#if defined(LUFUS_HAVE_LIBARCHIVE)
  WindowsImageInfo info;
  QByteArray eiCfg;
  QByteArray idwbinfo;
  if (!scanIso(imagePath, info, eiCfg, idwbinfo)) {
    return fail(QCoreApplication::translate("lufus::WindowsImage", "failed to read the image: %1")
                    .arg(imagePath));
  }

  //--- libarchive не читает UDF, а ISO9660-часть UDF-образов Windows либо пуста
  //    (24H2), либо содержит только маркер README.TXT (25H2/26H2). Если признак
  //    Windows (sources/install.wim|esd) так и не нашёлся, перечитываем образ
  //    через 7z, который UDF понимает. Пустой результат без UDF тоже уходит в
  //    7z — так было и раньше. ---
  const bool isoFoundWindows = info.hasInstallWim || info.hasInstallEsd;
  if (info.contentSize == 0
      || (IsoExtractor::imageHasUdf(imagePath) && !isoFoundWindows)) {
    WindowsImageInfo via7z;
    QByteArray eiCfg7z;
    QByteArray idwbinfo7z;
    if (scanVia7z(imagePath, via7z, eiCfg7z, idwbinfo7z)) {
      const bool via7zFound = via7z.hasInstallWim || via7z.hasInstallEsd
                              || via7z.hasBootWim;
      if (via7zFound || info.contentSize == 0) {
        info = via7z;
        if (!eiCfg7z.isEmpty()) {
          eiCfg = eiCfg7z;
        }
        if (!idwbinfo7z.isEmpty()) {
          idwbinfo = idwbinfo7z;
        }
      }
    }
  }

  parseIdwbinfo(idwbinfo, info);
  parseEiCfg(eiCfg, info);
  finalize(info);
  if (error != nullptr) {
    error->clear();
  }
  return info;
#else
  return fail(QCoreApplication::translate(
      "lufus::WindowsImage",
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

  const QFileInfo idwbinfo(QDir(rootDir).filePath(QStringLiteral("sources/idwbinfo.txt")));
  if (idwbinfo.exists() && idwbinfo.isFile() && idwbinfo.size() <= kEiCfgLimit) {
    QFile file(idwbinfo.filePath());
    if (file.open(QIODevice::ReadOnly)) {
      parseIdwbinfo(file.read(kEiCfgLimit), info);
    }
  }

  finalize(info);
  return info;
}

QString WindowsImage::describe(const WindowsImageInfo &info)
{
  if (!info.valid || !info.isWindows) {
    return QCoreApplication::translate("lufus::WindowsImage", "not a Windows installation image");
  }
  //--- Без номера сборки нельзя отличить 10 от 11: не врём «Windows 10»,
  //    пишем нейтрально. Для WTG точная редакция известна из WIM позже. ---
  QString text = info.build > 0 ? (info.isWindows11 ? QStringLiteral("Windows 11")
                                                    : QStringLiteral("Windows 10"))
                                : QStringLiteral("Windows");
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

} // namespace lufus