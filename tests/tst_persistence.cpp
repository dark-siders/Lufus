//--- tst_persistence: файл `writable`, токен `persistent` и резерв в разметке ---
// Проверяем:
//   1. правила Persistence (casper-дистрибутивы, предел FAT32);
//   2. дописывание токена `persistent` в командную строку ядра;
//   3. резерв места под файл persistence в IsoLayoutPlanner;
//   4. реальное создание ext4-файла, если mkfs.ext4 доступен.

#include "core/BootConfigPatcher.h"
#include "core/IsoLayout.h"
#include "core/Persistence.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufus;

namespace {

QString readAll(const QString &path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    return QString();
  }
  return QString::fromUtf8(file.readAll());
}

bool writeFile(const QString &path, const QByteArray &content)
{
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  return file.write(content) == content.size();
}

} // namespace

class TestPersistence : public QObject
{
  Q_OBJECT

private slots:
  void isCasperRules();
  void persistenceKindForDistro();
  void kernelTokenPerKind();
  void maxBytesForFileSystem();

  void bootConfigAddsPersistentToken();
  void bootConfigAddsPersistentToTabbedLine();
  void bootConfigAddsLiveBootToken();
  void bootConfigDoesNotDuplicatePersistent();
  void bootConfigDoesNotTreatPersistenceAsPersistent();
  void bootConfigLeavesNonKernelLines();
  void bootConfigPatchesLabels();

  void layoutReservesPersistence();
  void layoutWarnsWhenPersistenceDoesNotFit();

  void createsStoreWhenToolsAvailable();
  void prepareLiveBootWritesConfig();
};

void TestPersistence::isCasperRules()
{
  QVERIFY(Persistence::isCasper(QStringLiteral("ubuntu")));
  QVERIFY(!Persistence::isCasper(QStringLiteral("fedora")));
  QVERIFY(!Persistence::isCasper(QStringLiteral("arch")));
  QVERIFY(!Persistence::isCasper(QString()));
}

void TestPersistence::persistenceKindForDistro()
{
  QCOMPARE(Persistence::kindFor(QStringLiteral("ubuntu")), PersistenceKind::Casper);
  QCOMPARE(Persistence::kindFor(QStringLiteral("mint")), PersistenceKind::Casper);
  QCOMPARE(Persistence::kindFor(QStringLiteral("debian")), PersistenceKind::LiveBoot);
  QCOMPARE(Persistence::kindFor(QStringLiteral("fedora")), PersistenceKind::None);
  QCOMPARE(Persistence::kindFor(QString()), PersistenceKind::None);
}

void TestPersistence::kernelTokenPerKind()
{
  QCOMPARE(Persistence::kernelToken(PersistenceKind::Casper), QStringLiteral("persistent"));
  QCOMPARE(Persistence::kernelToken(PersistenceKind::LiveBoot), QStringLiteral("persistence"));
}

void TestPersistence::bootConfigAddsLiveBootToken()
{
  //--- Debian Live: параметр ядра `persistence`, а не `persistent` ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub"))));
  const QString cfgPath = dir.filePath(QStringLiteral("boot/grub/grub.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("menuentry \"Debian Live\" {\n"
            "\tlinux /live/vmlinuz-6.1 boot=live quiet splash ---\n"
            "}\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("DEBIAN"), QStringLiteral("DEBIAN"), nullptr,
      Persistence::kernelToken(PersistenceKind::LiveBoot));
  QCOMPARE(result.filesPatched, 1);

  QFile patched(cfgPath);
  QVERIFY(patched.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(patched.readAll());
  QVERIFY2(text.contains(QStringLiteral("splash persistence ---")), qPrintable(text));
  QVERIFY2(!text.contains(QStringLiteral("persistent")), qPrintable(text));
}

void TestPersistence::bootConfigDoesNotTreatPersistenceAsPersistent()
{
  //--- casper-токен `persistent` не должен считаться уже вставленным, если
  //    в строке стоит чужой токен `persistence` (и наоборот) ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString cfgPath = dir.filePath(QStringLiteral("syslinux.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("append boot=live persistence quiet\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("DEBIAN"), QStringLiteral("DEBIAN"), nullptr,
      Persistence::kernelToken(PersistenceKind::Casper));
  QCOMPARE(result.filesPatched, 1);

  QFile file(cfgPath);
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString text = QString::fromLatin1(file.readAll());
  //--- `persistence` — чужой токен, поэтому `persistent` всё равно дописывается ---
  QVERIFY2(text.contains(QStringLiteral("persistence quiet persistent")), qPrintable(text));
}

void TestPersistence::maxBytesForFileSystem()
{
  const quint64 fat = Persistence::maxBytes(FileSystemKind::Fat32);
  QCOMPARE(fat, Persistence::kFat32LimitBytes - Persistence::kFat32MarginBytes);
  QVERIFY(fat < Persistence::kFat32LimitBytes);
  QVERIFY(Persistence::maxBytes(FileSystemKind::Ntfs) > Persistence::kFat32LimitBytes);
}

void TestPersistence::bootConfigAddsPersistentToken()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("isolinux"))));
  const QString cfgPath = dir.filePath(QStringLiteral("isolinux/isolinux.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("label live\n"
            "  kernel /casper/vmlinuz\n"
            "  append initrd=/casper/initrd boot=casper quiet splash ---\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("UBUNTU"), QStringLiteral("UBUNTU"), nullptr,
      QStringLiteral("persistent"));
  QCOMPARE(result.filesPatched, 1);

  QFile patched(cfgPath);
  QVERIFY(patched.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(patched.readAll());
  QVERIFY2(text.contains(QStringLiteral("splash persistent ---")), qPrintable(text));
}

void TestPersistence::bootConfigAddsPersistentToTabbedLine()
{
  //--- Mint: строку ядра отделяет ТАБ, а не пробел; хвост завершается `--` ---
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub"))));
  const QString cfgPath = dir.filePath(QStringLiteral("boot/grub/grub.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("menuentry \"Start Linux Mint\" {\n"
            "\tlinux\t/casper/vmlinuz file=/cdrom/preseed/linuxmint.seed "
            "boot=casper iso-scan/filename=${iso_path} quiet splash --\n"
            "\tinitrd\t/casper/initrd.lz\n"
            "}\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("Linux Mint 22.3"), QStringLiteral("LIVE"), nullptr,
      QStringLiteral("persistent"));
  QCOMPARE(result.filesPatched, 1);

  QFile patched(cfgPath);
  QVERIFY(patched.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(patched.readAll());
  QVERIFY2(text.contains(QStringLiteral("splash persistent --")), qPrintable(text));
  QCOMPARE(text.count(QStringLiteral("persistent")), 1);
}

void TestPersistence::bootConfigDoesNotDuplicatePersistent()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString cfgPath = dir.filePath(QStringLiteral("syslinux.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("append boot=casper persistent quiet\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("UBUNTU"), QStringLiteral("UBUNTU"), nullptr,
      QStringLiteral("persistent"));
  QCOMPARE(result.filesPatched, 0);

  QFile file(cfgPath);
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString text = QString::fromLatin1(file.readAll());
  QCOMPARE(text.count(QStringLiteral("persistent")), 1);
}

void TestPersistence::bootConfigLeavesNonKernelLines()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("isolinux"))));
  const QString cfgPath = dir.filePath(QStringLiteral("isolinux/isolinux.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("default vesamenu.c32\n"
            "menu title Ubuntu Live\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("UBUNTU"), QStringLiteral("UBUNTU"), nullptr,
      QStringLiteral("persistent"));
  QCOMPARE(result.filesPatched, 0);
  QVERIFY(QFileInfo(cfgPath).size() > 0);
}

void TestPersistence::bootConfigPatchesLabels()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub2"))));
  const QString cfgPath = dir.filePath(QStringLiteral("boot/grub2/grub.cfg"));
  QFile cfg(cfgPath);
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("menuentry \"Start Fedora\" {\n"
            "\tlinux ($root)/boot/x86_64/loader/linux quiet root=live:CDLABEL=Fedora-KDE-Live-44 rd.live.image\n"
            "\tinitrd ($root)/boot/x86_64/loader/initrd\n"
            "}\n");
  cfg.close();

  const BootConfigPatcher::Result result = BootConfigPatcher::patch(
      dir.path(), QStringLiteral("Fedora-KDE-Live-44"), QStringLiteral("FEDORA-LIVE"), nullptr,
      QString());
  QCOMPARE(result.filesPatched, 1);

  QFile patched(cfgPath);
  QVERIFY(patched.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(patched.readAll());
  QVERIFY2(text.contains(QStringLiteral("root=live:CDLABEL=FEDORA-LIVE")), qPrintable(text));
  QVERIFY(!text.contains(QStringLiteral("Fedora-KDE-Live-44")));
}

void TestPersistence::layoutReservesPersistence()
{
  const quint64 diskBytes = 8ull * 1024 * 1024 * 1024;
  const quint64 isoBytes = 2ull * 1024 * 1024 * 1024;

  const IsoLayout without = IsoLayoutPlanner::plan(
      PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 0, diskBytes, isoBytes,
      true, true, 0, QStringLiteral("LIVE"), false, true, /*persistenceBytes=*/0);
  const IsoLayout with = IsoLayoutPlanner::plan(
      PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 0, diskBytes, isoBytes,
      true, true, 0, QStringLiteral("LIVE"), false, true, /*persistenceBytes=*/1024ull * 1024 * 1024);

  QVERIFY(with.ok());
  QVERIFY(with.partitions.first().sizeBytes > without.partitions.first().sizeBytes);
  QVERIFY(with.notes.filter(QStringLiteral("ersistence")).size() > 0);
}

void TestPersistence::layoutWarnsWhenPersistenceDoesNotFit()
{
  //--- Два маленьких носителя: образ почти во весь диск, persistence не влезает ---
  const quint64 diskBytes = 2ull * 1024 * 1024 * 1024;
  const quint64 isoBytes = 1900ull * 1024 * 1024;
  const IsoLayout layout = IsoLayoutPlanner::plan(
      PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Fat32, 0, diskBytes, isoBytes,
      true, true, 0, QStringLiteral("LIVE"), false, true, /*persistenceBytes=*/1024ull * 1024 * 1024);

  QVERIFY(layout.warnings.filter(QStringLiteral("ersistence")).size() > 0);
}

void TestPersistence::createsStoreWhenToolsAvailable()
{
  if (QStandardPaths::findExecutable(QStringLiteral("mkfs.ext4")).isEmpty()
      && QStandardPaths::findExecutable(QStringLiteral("mkfs.ext2")).isEmpty()) {
    QSKIP("mkfs.ext4/mkfs.ext2 не найден: файл persistence не создать");
  }

  QTemporaryDir mount;
  QVERIFY(mount.isValid());

  const quint64 size = 16ull * 1024 * 1024;
  const Persistence::Result result = Persistence::createStore(mount.path(), size);
  QVERIFY2(result.ok, qPrintable(result.error));

  const QString filePath = mount.filePath(Persistence::storeFileName());
  QVERIFY(QFile::exists(filePath));
  QCOMPARE(QFileInfo(filePath).size(), qint64(size));
}

void TestPersistence::prepareLiveBootWritesConfig()
{
  QTemporaryDir mount;
  QVERIFY(mount.isValid());

  const Persistence::Result result = Persistence::prepareLiveBoot(mount.path());
  QVERIFY2(result.ok, qPrintable(result.error));

  const QString confPath = mount.filePath(Persistence::liveBootConfigName());
  QVERIFY(QFile::exists(confPath));
  QFile conf(confPath);
  QVERIFY(conf.open(QIODevice::ReadOnly));
  const QString text = QString::fromLatin1(conf.readAll());
  QVERIFY2(text.contains(QStringLiteral("/ union")), qPrintable(text));
}

QTEST_MAIN(TestPersistence)
#include "tst_persistence.moc"
