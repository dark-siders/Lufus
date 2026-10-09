#include "core/BootConfigPatcher.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QTextStream>

namespace lufsus {

static bool looksLikeBootPath(const QString &relative)
{
  const QString r = relative;
  return r.startsWith(QLatin1String("boot/"))
      || r.startsWith(QLatin1String("efi/"))
      || r.startsWith(QLatin1String("isolinux/"))
      || r.startsWith(QLatin1String("syslinux/"))
      || r.startsWith(QLatin1String("grub/"))
      || r.startsWith(QLatin1String("grub2/"))
      || r.startsWith(QLatin1String("loader/"))
      || !r.contains(QLatin1Char('/'));
}

static bool isBootConfigName(const QString &relative)
{
  const QString lower = relative.toLower();
  return lower.endsWith(QLatin1String(".cfg")) || lower.endsWith(QLatin1String(".conf"));
}

static bool patchLine(const QString &line, const QString &isoLabel, const QString &mediaLabel,
                      QString *patchedLine)
{
  // Токены, за которыми обычно идёт параметр с CDLABEL=... (как в GRUB/isolinux)
  static const char *keywords[] = {
    "options ",
    "append ",
    "linux ",
    "linuxefi ",
    "$linux ",
    "search ",
    "for ",
    nullptr
  };

  for (int k = 0; keywords[k]; ++k) {
    const QString keyword = QString::fromLatin1(keywords[k]);
    int start = line.indexOf(keyword, Qt::CaseInsensitive);
    if (start < 0) {
      continue;
    }
    const QString rest = line.mid(start + keyword.size());
    int cursor = keyword.size();
    int spaces = 0;
    while (cursor < rest.size() && rest.at(cursor).isSpace()) {
      ++cursor;
      ++spaces;
    }
    if (spaces == 0) {
      continue;
    }

    const QString data = rest.mid(cursor);
    if (!data.contains(isoLabel)) {
      continue;
    }

    QString replaced = data;
    replaced.replace(isoLabel, mediaLabel);
    *patchedLine = line.left(start) + rest.left(keyword.size()) + rest.mid(keyword.size(), spaces)
                   + replaced;
    return true;
  }

  return false;
}

BootConfigPatcher::Result BootConfigPatcher::patch(const QString &rootDir, const QString &isoLabel,
                                                   const QString &mediaLabel, const LogFn &log)
{
  Result result;
  if (rootDir.isEmpty() || isoLabel.isEmpty() || mediaLabel.isEmpty() || isoLabel == mediaLabel) {
    return result;
  }

  QDirIterator iterator(rootDir, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
  while (iterator.hasNext()) {
    const QString absolutePath = iterator.next();
    const QString relative = QDir(rootDir).relativeFilePath(absolutePath);
    if (!isBootConfigName(relative) || !looksLikeBootPath(relative)) {
      continue;
    }

    ++result.filesScanned;

    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly)) {
      result.errors << relative;
      continue;
    }
    const QString text = QString::fromLatin1(file.readAll());
    file.close();

    QString patched;
    patched.reserve(text.size() + 16);
    bool changed = false;
    int position = 0;
    while (position < text.size()) {
      const int newline = text.indexOf(QLatin1Char('\n'), position);
      const int end = newline < 0 ? text.size() : newline;
      QString line = text.mid(position, end - position);
      QString ending;
      if (newline >= 0) {
        ending = QStringLiteral("\n");
      }
      QString carriageReturn;
      if (line.endsWith(QLatin1Char('\r'))) {
        carriageReturn = QStringLiteral("\r");
        line.chop(1);
      }

      QString patchedLine;
      if (patchLine(line, isoLabel, mediaLabel, &patchedLine)) {
        patched += patchedLine;
        changed = true;
      } else {
        patched += line;
      }
      patched += carriageReturn + ending;

      if (newline < 0) {
        break;
      }
      position = newline + 1;
    }

    if (!changed) {
      continue;
    }

    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      result.errors << relative;
      continue;
    }
    file.write(patched.toLatin1());
    file.close();

    ++result.filesPatched;
    result.patchedFiles << relative;
    if (log) {
      log(QCoreApplication::translate("lufsus", "Patched boot config: %1").arg(relative));
    }
  }

  return result;
}

} // namespace lufsus
