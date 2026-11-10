#include "cli/CliOptions.h"

#include <QCoreApplication>
#include <QCommandLineParser>
#include <QStringList>

namespace lufus {

namespace {

/// Единственный экземпляр описаний: и справка, и разбор берут одни и те же
/// имена опций, поэтому они не могут разойтись.
/// Описания обёрнуты в QCoreApplication::translate напрямую: lupdate находит
/// только такие вызовы (своя функция-обёртка для него непрозрачна).
const QList<QCommandLineOption> &optionsCatalog()
{
  static const QList<QCommandLineOption> catalog = [] {
    QList<QCommandLineOption> list;

    list << QCommandLineOption(
        {QStringLiteral("image"), QStringLiteral("iso")},
        QCoreApplication::translate("lufus::CliOptions", "Image file to write (ISO or IMG)."),
        QStringLiteral("path"));
    list << QCommandLineOption(
        QStringLiteral("device"),
        QCoreApplication::translate("lufus::CliOptions", "Target block device, for example /dev/sdX."),
        QStringLiteral("device"));
    list << QCommandLineOption(
        QStringLiteral("mode"),
        QCoreApplication::translate("lufus::CliOptions", "Write mode: iso, dd, format (non bootable), erase or wtg."),
        QStringLiteral("mode"));
    list << QCommandLineOption(
        QStringLiteral("fs"),
        QCoreApplication::translate("lufus::CliOptions", "Filesystem for ISO and Non bootable modes: fat32, ntfs, ext4 or exfat."),
        QStringLiteral("fs"));
    list << QCommandLineOption(
        QStringLiteral("scheme"),
        QCoreApplication::translate("lufus::CliOptions", "Partition scheme: mbr (default) or gpt."),
        QStringLiteral("scheme"));
    list << QCommandLineOption(
        QStringLiteral("target"),
        QCoreApplication::translate("lufus::CliOptions", "Target system: bios (default) or uefi."),
        QStringLiteral("target"));
    list << QCommandLineOption(
        QStringLiteral("cluster"),
        QCoreApplication::translate("lufus::CliOptions", "Cluster size in bytes, or \"auto\" for the filesystem default."),
        QStringLiteral("bytes"));
    list << QCommandLineOption(
        QStringLiteral("label"),
        QCoreApplication::translate("lufus::CliOptions", "Volume label."),
        QStringLiteral("label"));
    list << QCommandLineOption(
        QStringLiteral("full-format"),
        QCoreApplication::translate("lufus::CliOptions", "Wipe the partition with zeros before creating the filesystem."));
    list << QCommandLineOption(
        QStringLiteral("persistence"),
        QCoreApplication::translate("lufus::CliOptions", "Persistence size in MiB (Ubuntu/Mint casper, ISO mode only)."),
        QStringLiteral("MiB"));
    list << QCommandLineOption(
        QStringLiteral("erase-random"),
        QCoreApplication::translate("lufus::CliOptions", "Secure erase: overwrite with random data instead of zeros."));
    list << QCommandLineOption(
        QStringLiteral("extended-label"),
        QCoreApplication::translate("lufus::CliOptions", "Add autorun.inf and a volume icon to the written volume."));
    list << QCommandLineOption(
        QStringLiteral("verify"),
        QCoreApplication::translate("lufus::CliOptions", "Read the device back after writing (default)."));
    list << QCommandLineOption(
        QStringLiteral("no-verify"),
        QCoreApplication::translate("lufus::CliOptions", "Do not read the device back after writing."));
    list << QCommandLineOption(
        QStringLiteral("wim-index"),
        QCoreApplication::translate("lufus::CliOptions", "Windows To Go: edition index inside install.wim (1-based)."),
        QStringLiteral("index"));
    list << QCommandLineOption(
        QStringLiteral("wtg-user"),
        QCoreApplication::translate("lufus::CliOptions", "Windows To Go: local account name created at first start."),
        QStringLiteral("name"));
    list << QCommandLineOption(
        QStringLiteral("wtg-password"),
        QCoreApplication::translate("lufus::CliOptions", "Windows To Go: password for the local account."),
        QStringLiteral("password"));
    list << QCommandLineOption(
        QStringLiteral("wtg-no-bypass"),
        QCoreApplication::translate("lufus::CliOptions", "Windows To Go: do not bypass the OOBE account screens."));
    list << QCommandLineOption(
        QStringLiteral("wtg-disable-telemetry"),
        QCoreApplication::translate("lufus::CliOptions", "Windows To Go: disable telemetry in the answer file."));
    list << QCommandLineOption(
        QStringLiteral("win-bypass"),
        QCoreApplication::translate("lufus::CliOptions", "Windows: bypass TPM, Secure Boot and RAM checks."));
    list << QCommandLineOption(
        QStringLiteral("win-user"),
        QCoreApplication::translate("lufus::CliOptions", "Windows: create a local account (also bypasses the online account screen)."),
        QStringLiteral("name"));
    list << QCommandLineOption(
        QStringLiteral("win-password"),
        QCoreApplication::translate("lufus::CliOptions", "Windows: password for the local account."),
        QStringLiteral("password"));
    list << QCommandLineOption(
        QStringLiteral("win-telemetry"),
        QCoreApplication::translate("lufus::CliOptions", "Windows: disable telemetry in the answer file."));
    list << QCommandLineOption(
        QStringLiteral("win-sku-si-policy"),
        QCoreApplication::translate("lufus::CliOptions", "Windows: apply the SkuSiPolicy.p7b first-logon fix."));
    list << QCommandLineOption(
        QStringLiteral("allow-internal"),
        QCoreApplication::translate("lufus::CliOptions", "Confirm writing to a device that requires confirmation (internal disk, busy partitions); system disks are still refused."));
    list << QCommandLineOption(
        QStringLiteral("yes"),
        QCoreApplication::translate("lufus::CliOptions", "Do not ask for confirmation before writing."));
    list << QCommandLineOption(
        QStringLiteral("dry-run"),
        QCoreApplication::translate("lufus::CliOptions", "Print the prepared job and exit without writing."));
    list << QCommandLineOption(
        QStringLiteral("json"),
        QCoreApplication::translate("lufus::CliOptions", "Print machine-readable JSON events instead of human text."));
    list << QCommandLineOption(
        QStringLiteral("quiet"),
        QCoreApplication::translate("lufus::CliOptions", "Suppress progress and log output."));
    list << QCommandLineOption(
        QStringLiteral("list-editions"),
        QCoreApplication::translate("lufus::CliOptions", "List Windows editions in the image and exit."));

    return list;
  }();
  return catalog;
}

const QCommandLineOption &optionNamed(const char *name)
{
  const QString needle = QString::fromLatin1(name);
  for (const QCommandLineOption &option : optionsCatalog()) {
    if (option.names().contains(needle)) {
      return option;
    }
  }
  Q_UNREACHABLE();
  return optionsCatalog().first();
}

bool parseMode(const QString &value, WriteMode *mode)
{
  if (value == QLatin1String("iso")) {
    *mode = WriteMode::Iso;
  } else if (value == QLatin1String("dd")) {
    *mode = WriteMode::DdRaw;
  } else if (value == QLatin1String("format")) {
    *mode = WriteMode::Format;
  } else if (value == QLatin1String("erase")) {
    *mode = WriteMode::Erase;
  } else if (value == QLatin1String("wtg")) {
    *mode = WriteMode::WindowsToGo;
  } else {
    return false;
  }
  return true;
}

bool parseFileSystem(const QString &value, FileSystemKind *kind)
{
  if (value == QLatin1String("fat32") || value == QLatin1String("vfat")) {
    *kind = FileSystemKind::Fat32;
  } else if (value == QLatin1String("ntfs")) {
    *kind = FileSystemKind::Ntfs;
  } else if (value == QLatin1String("ext4")) {
    *kind = FileSystemKind::Ext4;
  } else if (value == QLatin1String("exfat")) {
    *kind = FileSystemKind::Exfat;
  } else {
    return false;
  }
  return true;
}

bool parseScheme(const QString &value, PartitionScheme *scheme)
{
  if (value == QLatin1String("mbr")) {
    *scheme = PartitionScheme::Mbr;
  } else if (value == QLatin1String("gpt")) {
    *scheme = PartitionScheme::Gpt;
  } else {
    return false;
  }
  return true;
}

bool parseTarget(const QString &value, TargetSystem *target)
{
  if (value == QLatin1String("bios")) {
    *target = TargetSystem::Bios;
  } else if (value == QLatin1String("uefi")) {
    *target = TargetSystem::Uefi;
  } else {
    return false;
  }
  return true;
}

} // namespace

QList<QCommandLineOption> CliOptions::makeOptions()
{
  return optionsCatalog();
}

bool CliOptions::isInvocation(const QStringList &args)
{
  static const QStringList valueFlags = {
      QStringLiteral("--image"),      QStringLiteral("--iso"),
      QStringLiteral("--device"),     QStringLiteral("--mode"),
      QStringLiteral("--fs"),         QStringLiteral("--scheme"),
      QStringLiteral("--target"),     QStringLiteral("--cluster"),
      QStringLiteral("--label"),      QStringLiteral("--persistence"),
      QStringLiteral("--wim-index"),  QStringLiteral("--wtg-user"),
      QStringLiteral("--wtg-password"), QStringLiteral("--win-user"),
      QStringLiteral("--win-password"),
  };
  static const QStringList invocationFlags = {
      QStringLiteral("--image"),      QStringLiteral("--iso"),
      QStringLiteral("--device"),     QStringLiteral("--mode"),
      QStringLiteral("--fs"),         QStringLiteral("--scheme"),
      QStringLiteral("--target"),     QStringLiteral("--cluster"),
      QStringLiteral("--label"),      QStringLiteral("--full-format"),
      QStringLiteral("--persistence"), QStringLiteral("--erase-random"),
      QStringLiteral("--extended-label"), QStringLiteral("--verify"),
      QStringLiteral("--no-verify"),  QStringLiteral("--wim-index"),
      QStringLiteral("--wtg-user"),   QStringLiteral("--wtg-password"),
      QStringLiteral("--wtg-no-bypass"), QStringLiteral("--wtg-disable-telemetry"),
      QStringLiteral("--win-bypass"), QStringLiteral("--win-user"),
      QStringLiteral("--win-password"), QStringLiteral("--win-telemetry"),
      QStringLiteral("--win-sku-si-policy"), QStringLiteral("--allow-internal"),
      QStringLiteral("--yes"), QStringLiteral("--json"), QStringLiteral("--quiet"),
      QStringLiteral("--dry-run"),    QStringLiteral("--list-editions"),
  };

  for (int i = 0; i < args.size(); ++i) {
    QString arg = args.at(i);
    if (arg == QLatin1String("--")) {
      break;
    }
    //--- Длинная опция может прийти как --opt=value ---
    bool hasInlineValue = false;
    const qsizetype equals = arg.indexOf(QLatin1Char('='));
    if (equals > 2) {
      arg = arg.left(equals);
      hasInlineValue = true;
    }
    if (invocationFlags.contains(arg)) {
      return true;
    }
    if (valueFlags.contains(arg) && !hasInlineValue) {
      ++i;   // значение опции — это не опция
    }
  }
  return false;
}

bool CliOptions::isInvocation(int argc, char *argv[])
{
  QStringList args;
  args.reserve(qMax(0, argc - 1));
  for (int i = 1; i < argc; ++i) {
    args << QString::fromLocal8Bit(argv[i]);
  }
  return isInvocation(args);
}

CliOptions CliOptions::fromParser(const QCommandLineParser &parser)
{
  CliOptions result;
  const auto isSet = [&parser](const char *name) { return parser.isSet(optionNamed(name)); };
  const auto value = [&parser](const char *name) { return parser.value(optionNamed(name)); };

  const bool imageSet = isSet("image");
  const bool deviceSet = isSet("device");
  const bool modeSet = isSet("mode");
  const bool listEditionsSet = isSet("list-editions");
  result.active = imageSet || deviceSet || modeSet || listEditionsSet;
  if (!result.active) {
    return result;
  }

  const auto fail = [&result](const QString &message) {
    result.error = message;
    return result;
  };

  //--- Позиционные аргументы CLI не принимает. Так выглядит сломанное
  //    продолжение строки в оболочке: `\` + пробел вместо `\` в конце
  //    строки экранирует пробел, и следующая опция становится обычным
  //    аргументом. QCommandLineParser такие токены не разбирает и молча
  //    теряет, а задание собирается без запрошенных опций ---
  const QStringList positional = parser.positionalArguments();
  if (!positional.isEmpty()) {
    QStringList quoted;
    quoted.reserve(positional.size());
    for (const QString &argument : positional) {
      quoted << QStringLiteral("\"%1\"").arg(argument);
    }
    return fail(QCoreApplication::translate(
                    "lufus::CliOptions",
                    "Unexpected command-line argument(s): %1. Options must start with -- or -; "
                    "a space after a line-continuation backslash (\\ ) turns the next option "
                    "into a plain argument")
                    .arg(quoted.join(QStringLiteral(", "))));
  }

  if (imageSet) {
    result.imagePath = value("image");
  }
  if (deviceSet) {
    result.devicePath = value("device");
  }

  if (modeSet) {
    if (!parseMode(value("mode").trimmed().toLower(), &result.mode)) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions",
          "Unknown write mode: %1 (expected iso, dd, format, erase or wtg)").arg(value("mode")));
    }
  }

  if (isSet("fs")) {
    if (!parseFileSystem(value("fs").trimmed().toLower(), &result.fileSystem)) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions",
          "Unknown filesystem: %1 (expected fat32, ntfs, ext4 or exfat)").arg(value("fs")));
    }
  }
  if (isSet("scheme")) {
    if (!parseScheme(value("scheme").trimmed().toLower(), &result.scheme)) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions", "Unknown partition scheme: %1 (expected mbr or gpt)")
                      .arg(value("scheme")));
    }
  }
  if (isSet("target")) {
    if (!parseTarget(value("target").trimmed().toLower(), &result.target)) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions", "Unknown target system: %1 (expected bios or uefi)")
                      .arg(value("target")));
    }
  }

  if (isSet("cluster")) {
    const QString raw = value("cluster").trimmed().toLower();
    if (raw == QLatin1String("auto") || raw == QLatin1String("default")) {
      result.clusterSize = 0;
    } else {
      bool ok = false;
      const uint parsed = raw.toUInt(&ok);
      if (!ok || parsed < 512 || parsed > 262144 || (parsed & (parsed - 1)) != 0) {
        return fail(QCoreApplication::translate(
            "lufus::CliOptions",
            "Invalid cluster size: %1 (expected a power of two from 512 to 262144)")
                        .arg(value("cluster")));
      }
      result.clusterSize = parsed;
    }
  }

  if (isSet("label")) {
    result.volumeLabel = value("label");
  }
  result.fullFormat = isSet("full-format");
  result.eraseRandom = isSet("erase-random");
  result.extendedLabel = isSet("extended-label");

  if (isSet("verify") && isSet("no-verify")) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Options --verify and --no-verify cannot be used together"));
  }
  result.verify = !isSet("no-verify");

  if (isSet("persistence")) {
    bool ok = false;
    const qulonglong mib = value("persistence").trimmed().toULongLong(&ok);
    if (!ok) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions", "Invalid persistence size (MiB): %1").arg(value("persistence")));
    }
    result.persistenceBytes = quint64(mib) * 1024ull * 1024ull;
  }

  if (isSet("wim-index")) {
    bool ok = false;
    const int index = value("wim-index").trimmed().toInt(&ok);
    if (!ok || index < 1) {
      return fail(QCoreApplication::translate(
          "lufus::CliOptions", "Invalid Windows edition index: %1").arg(value("wim-index")));
    }
    result.wimIndex = index;
  }

  result.wtgUser = value("wtg-user");
  result.wtgPassword = value("wtg-password");
  result.wtgNoBypass = isSet("wtg-no-bypass");
  result.wtgDisableTelemetry = isSet("wtg-disable-telemetry");
  result.wtgOptionsSet = isSet("wtg-user") || isSet("wtg-password")
                         || isSet("wtg-no-bypass") || isSet("wtg-disable-telemetry");

  result.winBypass = isSet("win-bypass");
  result.winUser = value("win-user");
  result.winPassword = value("win-password");
  result.winTelemetry = isSet("win-telemetry");
  result.winSkuSiPolicy = isSet("win-sku-si-policy");
  result.windowsOptionsSet = isSet("win-bypass") || isSet("win-user")
                             || isSet("win-password") || isSet("win-telemetry")
                             || isSet("win-sku-si-policy");

  result.allowInternal = isSet("allow-internal");
  result.assumeYes = isSet("yes");
  result.dryRun = isSet("dry-run");
  result.json = isSet("json");
  result.quiet = isSet("quiet");
  result.listEditions = listEditionsSet;

  //--- Сочетания опций: CLI не должен молча игнорировать то, что не применимо
  //    к выбранному режиму (в GUI такие поля просто скрыты) ---
  if (result.fullFormat && result.mode != WriteMode::Iso && result.mode != WriteMode::Format) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions",
        "Option --full-format is only supported in iso and format modes"));
  }
  if (result.persistenceBytes > 0 && result.mode != WriteMode::Iso) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Option --persistence is only supported in iso mode"));
  }
  if (result.extendedLabel && result.mode != WriteMode::Iso && result.mode != WriteMode::Format) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions",
        "Option --extended-label is only supported in iso and format modes"));
  }
  if (result.eraseRandom && result.mode != WriteMode::Erase) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Option --erase-random is only supported in erase mode"));
  }
  if ((result.wtgOptionsSet || result.wimIndex > 0) && result.mode != WriteMode::WindowsToGo) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions",
        "Windows To Go options require --mode wtg"));
  }
  if (result.windowsOptionsSet && result.mode != WriteMode::Iso) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Windows options require --mode iso"));
  }
  if (!result.winPassword.isEmpty() && result.winUser.isEmpty()) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Option --win-password requires --win-user"));
  }
  if (result.wtgNoBypass && !result.wtgUser.isEmpty()) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Option --wtg-no-bypass cannot be combined with --wtg-user"));
  }
  if (result.wtgNoBypass && !result.wtgPassword.isEmpty()) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "Option --wtg-no-bypass cannot be combined with --wtg-password"));
  }
  if (result.mode == WriteMode::Format && result.fileSystem == FileSystemKind::Ext4) {
    return fail(QCoreApplication::translate(
        "lufus::CliOptions", "ext4 is not available in format (Non bootable) mode"));
  }

  return result;
}

} // namespace lufus
