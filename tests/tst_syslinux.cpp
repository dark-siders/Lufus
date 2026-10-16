//--- tst_syslinux: BIOS-загрузчик Linux Live (Syslinux) ---
// Проверяем три вещи по отдельности и вместе:
//   1. детект семейства дистрибутива и загрузчика в синтетическом ISO;
//   2. правила BootloaderInstaller (когда установка возможна, где каталог);
//   3. реальную установку Syslinux на FAT-образ, если утилита доступна.

#include "core/BootloaderInstaller.h"
#include "core/IsoImage.h"
#include "core/IsoLayout.h"
#include "core/SyslinuxTool.h"
#include "src/IsoImageBuilder.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace lufsus;

namespace {

bool haveProgram(const QString &name)
{
  return !QStandardPaths::findExecutable(name).isEmpty();
}

} // namespace

class TestSyslinux : public QObject
{
  Q_OBJECT

private slots:
  void safeDirectoryRules();
  void normalizeDirectoryRules();

  void supportsRequiresBiosFat32Isolinux();
  void bootloaderDirectoryLocatesIsolinux();
  void bootloaderDirectoryFallsBackToSyslinux();
  void grubDirectoryLocatesBootGrub2();
  void grubDirectoryFallsBackToBootGrub();
  void stageMarksGrubApplied();

  void detectsLinuxLiveDistroAndBootloader();
  void layoutForcesFat32ForLinuxBios();

  void installsModulesWhenAvailable();
  void installsBootSectorWhenAvailable();
};

void TestSyslinux::safeDirectoryRules()
{
  QVERIFY(SyslinuxTool::isSafeDirectory(QString()));
  QVERIFY(SyslinuxTool::isSafeDirectory(QStringLiteral("/")));
  QVERIFY(SyslinuxTool::isSafeDirectory(QStringLiteral("/isolinux")));
  QVERIFY(SyslinuxTool::isSafeDirectory(QStringLiteral("isolinux")));
  QVERIFY(SyslinuxTool::isSafeDirectory(QStringLiteral("/boot/syslinux")));

  QVERIFY(!SyslinuxTool::isSafeDirectory(QStringLiteral("/../etc")));
  QVERIFY(!SyslinuxTool::isSafeDirectory(QStringLiteral("/boot/../etc")));
  QVERIFY(!SyslinuxTool::isSafeDirectory(QStringLiteral("/a:b")));
  QVERIFY(!SyslinuxTool::isSafeDirectory(QStringLiteral("/a\\b")));
  QVERIFY(!SyslinuxTool::isSafeDirectory(QStringLiteral("/bad\npath")));
}

void TestSyslinux::normalizeDirectoryRules()
{
  QCOMPARE(SyslinuxTool::normalizeDirectory(QString()), QStringLiteral("/"));
  QCOMPARE(SyslinuxTool::normalizeDirectory(QStringLiteral("/")), QStringLiteral("/"));
  QCOMPARE(SyslinuxTool::normalizeDirectory(QStringLiteral("isolinux")), QStringLiteral("/isolinux"));
  QCOMPARE(SyslinuxTool::normalizeDirectory(QStringLiteral("/isolinux/")), QStringLiteral("/isolinux"));
}

void TestSyslinux::supportsRequiresBiosFat32Isolinux()
{
  BootloaderInstaller::Input input;
  input.target = TargetSystem::Bios;
  input.fileSystem = FileSystemKind::Fat32;
  input.bootloader = QStringLiteral("isolinux");
  QString reason;

  QVERIFY(BootloaderInstaller::supports(input, &reason));

  input.target = TargetSystem::Uefi;
  QVERIFY(!BootloaderInstaller::supports(input, &reason));
  QVERIFY(!reason.isEmpty());

  input.target = TargetSystem::Bios;
  input.fileSystem = FileSystemKind::Ntfs;
  QVERIFY(!BootloaderInstaller::supports(input, &reason));

  input.fileSystem = FileSystemKind::Fat32;
  input.bootloader = QStringLiteral("grub");
  QVERIFY(BootloaderInstaller::supports(input, &reason));

  input.bootloader.clear();
  QVERIFY(!BootloaderInstaller::supports(input, &reason));
}

void TestSyslinux::bootloaderDirectoryLocatesIsolinux()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("isolinux"))));
  QFile cfg(dir.filePath(QStringLiteral("isolinux/isolinux.cfg")));
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("default vesamenu.c32\n");
  cfg.close();

  QCOMPARE(BootloaderInstaller::bootloaderDirectory(dir.path()), QStringLiteral("/isolinux"));
}

void TestSyslinux::bootloaderDirectoryFallsBackToSyslinux()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/syslinux"))));
  QFile cfg(dir.filePath(QStringLiteral("boot/syslinux/syslinux.cfg")));
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("default linux\n");
  cfg.close();

  QCOMPARE(BootloaderInstaller::bootloaderDirectory(dir.path()),
           QStringLiteral("/boot/syslinux"));

  QTemporaryDir empty;
  QVERIFY(empty.isValid());
  QVERIFY(BootloaderInstaller::bootloaderDirectory(empty.path()).isEmpty());
}

void TestSyslinux::grubDirectoryLocatesBootGrub2()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub2/i386-pc"))));
  QFile cfg(dir.filePath(QStringLiteral("boot/grub2/grub.cfg")));
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("config\n");
  cfg.close();

  QCOMPARE(BootloaderInstaller::grubDirectory(dir.path()),
           QStringLiteral("/boot/grub2"));
}

void TestSyslinux::grubDirectoryFallsBackToBootGrub()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub/i386-pc"))));

  QCOMPARE(BootloaderInstaller::grubDirectory(dir.path()),
           QStringLiteral("/boot/grub"));
}

void TestSyslinux::stageMarksGrubApplied()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("boot/grub2/i386-pc"))));
  QFile cfg(dir.filePath(QStringLiteral("boot/grub2/grub.cfg")));
  QVERIFY(cfg.open(QIODevice::WriteOnly));
  cfg.write("insmod part_msdos\n");
  cfg.close();

  BootloaderInstaller::Input input;
  input.mountPoint = dir.path();
  input.distroId = QStringLiteral("openSUSE");
  input.bootloader = QStringLiteral("grub");
  input.target = TargetSystem::Bios;
  input.fileSystem = FileSystemKind::Fat32;

  const BootloaderInstaller::Result result = BootloaderInstaller::stage(input, nullptr, nullptr);
  QVERIFY(result.ok);
  QVERIFY(result.applied);
  QCOMPARE(result.directory, QStringLiteral("/boot/grub2"));
}

void TestSyslinux::detectsLinuxLiveDistroAndBootloader()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString isoPath = dir.filePath(QStringLiteral("fedora.iso"));

  IsoImageBuilder::Options options;
  options.volumeLabel = QStringLiteral("FEDORA");
  options.volumeSpaceSectors = 20000;
  options.elTorito = true;
  options.fileContentSize = 2048;
  options.files = {
      QStringLiteral("LiveOS/squashfs.img"),
      QStringLiteral("isolinux/isolinux.bin"),
      QStringLiteral("isolinux/isolinux.cfg"),
      QStringLiteral("isolinux/ldlinux.c32"),
  };
  options.fileContents.insert(QStringLiteral("isolinux/isolinux.bin"),
                              QByteArray("ISOLINUX 6.04 2019-02-07 Copyright (C) H. Peter Anvin"));
  options.fileContents.insert(QStringLiteral("isolinux/isolinux.cfg"),
                              QByteArray("append root=live:CDLABEL=FEDORA rd.live.image\n"));
  QVERIFY(IsoImageBuilder::write(isoPath, options));

  const LiveImageInfo info = IsoImage::detectLive(isoPath);
  QVERIFY2(info.isLive, "LiveOS/ не распознан как Live-образ");
  QCOMPARE(info.distroId, QStringLiteral("fedora"));
  QCOMPARE(info.bootloader, QStringLiteral("isolinux"));
}

void TestSyslinux::layoutForcesFat32ForLinuxBios()
{
  const quint64 diskBytes = 8ull * 1024 * 1024 * 1024;
  const quint64 isoBytes = 2ull * 1024 * 1024 * 1024;

  //--- BIOS + Linux Live: единственный раздел должен быть FAT32, даже если
  //    пользователь выбрал NTFS ---
  const IsoLayout layout = IsoLayoutPlanner::plan(
      PartitionScheme::Mbr, TargetSystem::Bios, FileSystemKind::Ntfs, 0, diskBytes, isoBytes,
      /*isoBootable=*/true, /*isoHybrid=*/true, /*extraReserveBytes=*/0, QStringLiteral("LIVE"),
      /*windowsIso=*/false, /*linuxIso=*/true);

  QCOMPARE(layout.partitions.size(), 1);
  QCOMPARE(layout.partitions.first().kind, FileSystemKind::Fat32);
}

void TestSyslinux::installsModulesWhenAvailable()
{
  if (!SyslinuxTool::available()) {
    QSKIP("syslinux не найден в PATH — установка модулей не проверяется");
  }

  QTemporaryDir mount;
  QVERIFY(mount.isValid());

  const SyslinuxTool::Result result = SyslinuxTool::installModules(
      mount.path(), QStringLiteral("/isolinux"), [](const QString &) {});
  QVERIFY2(result.ok, qPrintable(result.error));
  QVERIFY(QFile::exists(QDir(QDir(mount.path()).filePath(QStringLiteral("isolinux")))
                            .filePath(QStringLiteral("ldlinux.c32"))));
}

void TestSyslinux::installsBootSectorWhenAvailable()
{
  if (!SyslinuxTool::available()) {
    QSKIP("syslinux не найден: реальная установка загрузочного сектора не проверяется");
  }
  if (!haveProgram(QStringLiteral("mkfs.vfat"))) {
    QSKIP("mkfs.vfat не найден: FAT-образ для теста не создать");
  }

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString imagePath = dir.filePath(QStringLiteral("fat.img"));

  QFile image(imagePath);
  QVERIFY(image.open(QIODevice::ReadWrite));
  QVERIFY(image.resize(64 * 1024 * 1024));
  image.close();

  QProcess mkfs;
  mkfs.start(QStringLiteral("mkfs.vfat"),
             {QStringLiteral("-F"), QStringLiteral("32"), imagePath});
  QVERIFY(mkfs.waitForFinished(60000));
  QCOMPARE(mkfs.exitCode(), 0);

  const SyslinuxTool::Result result = SyslinuxTool::install(imagePath, QStringLiteral("/"));
  QVERIFY2(result.ok, qPrintable(result.error));
}

QTEST_MAIN(TestSyslinux)
#include "tst_syslinux.moc"
