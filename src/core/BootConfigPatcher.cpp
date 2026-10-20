#include "core/BootConfigPatcher.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QTextStream>

namespace lufus {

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
    const QString rest = line.mid(start);
    int cursor = keyword.size();
    int spaces = 0;
    while (cursor < rest.size() && rest.at(cursor).isSpace()) {
      ++cursor;
      ++spaces;
    }
    // Allow zero additional spaces: the keyword already includes its trailing space.
    // The data begins after the keyword + any extra spaces.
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

//--- Строка командной строки ядра: сюда casper добавляет токен `persistent`.
//    Разделитель после ключевого слова может быть пробелом или табом
//    (GRUB-конфиги Mint используют `linux<TAB>/casper/vmlinuz`) ---
static bool isKernelLine(const QString &line)
{
  static const char *keywords[] = {
    "linux",
    "linuxefi",
    "append",
    "options",
    "$linux",
    nullptr
  };
  const QString trimmed = line.trimmed();
  for (int k = 0; keywords[k]; ++k) {
    const QString keyword = QString::fromLatin1(keywords[k]);
    if (trimmed.startsWith(keyword)
        && (trimmed.size() == keyword.size() || trimmed.at(keyword.size()).isSpace())) {
      return true;
    }
  }
  return false;
}

static bool hasOptionToken(const QString &line, const QString &token)
{
  int pos = 0;
  while (true) {
    const int found = line.indexOf(token, pos, Qt::CaseInsensitive);
    if (found < 0) {
      return false;
    }
    const bool leftOk = found == 0 || line.at(found - 1).isSpace();
    const int after = found + token.size();
    const bool rightOk = after >= line.size() || line.at(after).isSpace();
    if (leftOk && rightOk) {
      return true;
    }
    pos = found + 1;
  }
}

//--- Дописывает токен persistence в командную строку ядра (перед разделителем
//    `---`/`--`). Токен зависит от механизма: casper — `persistent`,
//    live-boot — `persistence`. Пропускает строки без ядра и уже содержащие
//    токен ---
static bool addPersistentOption(const QString &line, const QString &token, QString *patchedLine)
{
  if (token.isEmpty() || !isKernelLine(line) || hasOptionToken(line, token)) {
    return false;
  }
  //--- После аргументов может идти разделитель `---` (Ubuntu) или `--` (Mint):
  //    токен ставим перед ним, чтобы система прочитала его из командной строки ---
  int sepPos = -1;
  if (line.endsWith(QLatin1String("---"))) {
    sepPos = line.size() - 3;
  } else if (line.endsWith(QLatin1String("--"))) {
    sepPos = line.size() - 2;
  }
  if (sepPos >= 0) {
    const QString before = line.left(sepPos);
    *patchedLine = (before.endsWith(QLatin1Char(' ')) || before.endsWith(QLatin1Char('\t'))
                    ? before
                    : before + QLatin1Char(' '))
                   + token + QLatin1Char(' ') + line.mid(sepPos);
  } else {
    *patchedLine = line + QLatin1Char(' ') + token;
  }
  return true;
}

BootConfigPatcher::Result BootConfigPatcher::patch(const QString &rootDir, const QString &isoLabel,
                                                   const QString &mediaLabel, const LogFn &log,
                                                   const QString &persistenceToken)
{
  Result result;
  if (rootDir.isEmpty()) {
    return result;
  }
  const bool patchLabels = !isoLabel.isEmpty() && !mediaLabel.isEmpty() && isoLabel != mediaLabel;
  const bool addPersistent = !persistenceToken.isEmpty();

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
      bool changedLine = false;
      if (patchLabels) {
        QString labelLine;
        if (patchLine(line, isoLabel, mediaLabel, &labelLine)) {
          patchedLine = labelLine;
          changedLine = true;
        }
      }
      if (addPersistent) {
        QString persistentLine;
        const QString source = changedLine ? patchedLine : line;
        if (addPersistentOption(source, persistenceToken, &persistentLine)) {
          patchedLine = persistentLine;
          changedLine = true;
        }
      }

      if (changedLine) {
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
      log(QCoreApplication::translate("lufus", "Patched boot config: %1").arg(relative));
    }
  }

  return result;
}

} // namespace lufus
