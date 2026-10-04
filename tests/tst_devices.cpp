//--- Модульные проверки перечисления носителей и защиты от записи на системный диск ---
#include "core/DeviceEnumerator.h"
#include "core/MountInfo.h"
#include "core/SystemDiskFilter.h"

#include <QtTest>

using namespace lufsus;

namespace {

//--- Кусок настоящего /proc/self/mountinfo: btrfs, ESP, tmpfs, имя с пробелом ---
QByteArray mountInfoSample()
{
  return QByteArrayLiteral(
      "39 1 259:3 /@ / rw,relatime shared:1 - btrfs /dev/nvme0n1p2 rw,ssd,subvol=/@\n"
      "41 39 0:27 / /run rw,nosuid,nodev shared:2 - tmpfs tmpfs rw,size=8197660k,mode=755\n"
      "44 39 259:1 / /boot/efi rw,relatime shared:3 - vfat /dev/nvme0n1p1 rw,shortname=winnt\n"
      "63 39 8:17 / /media/My\\040Disk rw,relatime shared:9 - exfat /dev/sdb1 rw\n"
      "77 39 8:1 / none rw,relatime - swap /dev/sda2 sw\n");
}

QByteArray lsblkSample()
{
  return QByteArrayLiteral(R"({
    "blockdevices": [
      {
        "name": "/dev/nvme0n1",
        "maj:min": "259:0",
        "type": "disk",
        "pttype": "gpt",
        "model": "Solid State Disk",
        "vendor": null,
        "serial": "S5GXNX0T512345",
        "size": 488385624576,
        "tran": "nvme",
        "rm": false,
        "ro": false,
        "children": [
          {
            "name": "/dev/nvme0n1p1",
            "maj:min": "259:1",
            "type": "part",
            "fstype": "vfat",
            "mountpoint": "/boot/efi",
            "ptype": "c12a7328-f81f-11d2-ba4b-00a0c93ec93b"
          },
          {
            "name": "/dev/nvme0n1p2",
            "maj:min": "259:2",
            "type": "part",
            "fstype": "btrfs",
            "mountpoint": null
          }
        ]
      },
      {
        "name": "/dev/sdb",
        "maj:min": "8:16",
        "type": "disk",
        "pttype": null,
        "model": "DataTraveler 3.0",
        "vendor": "Kingston",
        "serial": "60A44C4128AF",
        "size": 29065487104,
        "tran": "usb",
        "rm": true,
        "ro": false
      },
      {
        "name": "/dev/loop0",
        "maj:min": "7:0",
        "type": "loop",
        "size": 35389440,
        "tran": null,
        "rm": false,
        "ro": false
      }
    ]
  })");
}

DeviceInfo makeUsb(const QString &path = QStringLiteral("/dev/sdb"))
{
  DeviceInfo device;
  device.path = path;
  device.majorMinor = QStringLiteral("8:16");
  device.model = QStringLiteral("DataTraveler 3.0");
  device.serial = QStringLiteral("60A44C4128AF");
  device.transport = QStringLiteral("usb");
  device.bus = QStringLiteral("usb");
  device.size = 29065487104ULL;
  device.removable = true;
  device.writable = true;
  return device;
}

} // namespace

class TestDevices : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void mountInfo_fields()
  {
    const QList<MountEntry> entries = MountInfo::parse(mountInfoSample());
    QCOMPARE(entries.size(), 5);

    const MountEntry &root = entries.at(0);
    QCOMPARE(root.id, 39);
    QCOMPARE(root.parentId, 1);
    QCOMPARE(root.majorMinor, QStringLiteral("259:3"));
    QCOMPARE(root.mountPoint, QStringLiteral("/"));
    QCOMPARE(root.fsType, QStringLiteral("btrfs"));
    QCOMPARE(root.blockDevice, QStringLiteral("/dev/nvme0n1p2"));
    QVERIFY(!root.readOnly);

    const MountEntry &run = entries.at(1);
    QCOMPARE(run.fsType, QStringLiteral("tmpfs"));
    QCOMPARE(run.blockDevice, QStringLiteral("tmpfs"));

    const MountEntry &swap = entries.at(4);
    QCOMPARE(swap.fsType, QStringLiteral("swap"));
    QCOMPARE(swap.blockDevice, QStringLiteral("/dev/sda2"));
    //--- подкачка опознаётся по типу ФС: точка монтирования у неё «none»
    QCOMPARE(swap.mountPoint, QStringLiteral("none"));
    QVERIFY(swap.isVolumeManagerOrCrypto());
    QVERIFY(!swap.isSystemMountPoint());
  }

  void mountInfo_unescapesNames()
  {
    const QList<MountEntry> entries = MountInfo::parse(mountInfoSample());
    QCOMPARE(entries.at(3).mountPoint, QStringLiteral("/media/My Disk"));
    QCOMPARE(MountInfo::unescape(QStringLiteral("/a\\040b\\011c")), QStringLiteral("/a b\tc"));
  }

  void mountInfo_skipsBrokenLines()
  {
    const QByteArray broken = QByteArrayLiteral(
        "мусор\n"
        "12 34 8:1 / /mnt ro - ext4 /dev/sda1 ro\n"
        "13 34 8:1 / /mnt2 ro\n");
    const QList<MountEntry> entries = MountInfo::parse(broken);
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.at(0).mountPoint, QStringLiteral("/mnt"));
    QVERIFY(entries.at(0).readOnly);
  }

  void mountsForDevice_matchesByNumberAndPath()
  {
    const QList<MountEntry> mounts = MountInfo::parse(mountInfoSample());
    DeviceInfo device = makeUsb(QStringLiteral("/dev/sda"));
    device.majorMinor = QStringLiteral("8:0");

    const QList<MountEntry> own = SystemDiskFilter::mountsForDevice(device, mounts);
    //--- /dev/sda2 подкачка найдена по имени, /dev/nvme0n1p2 — нет
    QCOMPARE(own.size(), 1);
    QCOMPARE(own.at(0).fsType, QStringLiteral("swap"));
  }

  void lsblk_parsesDisksAndSkipsLoops()
  {
    const QList<DeviceInfo> devices =
        DeviceEnumerator::parseLsblk(lsblkSample(), MountInfo::parse(mountInfoSample()));
    QCOMPARE(devices.size(), 2);

    const DeviceInfo &ssd = devices.at(0);
    QCOMPARE(ssd.path, QStringLiteral("/dev/nvme0n1"));
    QCOMPARE(ssd.majorMinor, QStringLiteral("259:0"));
    QCOMPARE(ssd.size, 488385624576ULL);
    QCOMPARE(ssd.transport, QStringLiteral("nvme"));
    QCOMPARE(ssd.partitionScheme, QStringLiteral("gpt"));
    QCOMPARE(ssd.partitionPaths.size(), 2);
    QCOMPARE(ssd.partitionMajorMinors, QStringList({QStringLiteral("259:1"),
                                                   QStringLiteral("259:2")}));
    QVERIFY(ssd.systemDisk);
    QVERIFY(ssd.hasMountedPartitions);
    QVERIFY(ssd.mountPoints.contains(QStringLiteral("/")));
    QVERIFY(ssd.mountPoints.contains(QStringLiteral("/boot/efi")));
    QVERIFY(ssd.fileSystems.contains(QStringLiteral("vfat")));

    const DeviceInfo &usb = devices.at(1);
    QCOMPARE(usb.path, QStringLiteral("/dev/sdb"));
    QVERIFY(usb.removable);
    QVERIFY(!usb.systemDisk);
    QVERIFY(usb.partitionScheme.isEmpty());
    QCOMPARE(usb.vendor, QStringLiteral("Kingston"));
  }

  void lsblk_survivesGarbage()
  {
    QVERIFY(DeviceEnumerator::parseLsblk(QByteArrayLiteral("не json"), {}).isEmpty());
    QVERIFY(DeviceEnumerator::parseLsblk(QByteArrayLiteral("{}"), {}).isEmpty());
  }

  void filter_blocksSystemDisk()
  {
    DeviceInfo device = makeUsb(QStringLiteral("/dev/nvme0n1"));
    device.majorMinor = QStringLiteral("259:0");
    device.removable = false;
    device.transport = QStringLiteral("nvme");
    device.partitionPaths << QStringLiteral("/dev/nvme0n1p2");

    const DeviceAssessment assessment =
        SystemDiskFilter::assess(device, MountInfo::parse(mountInfoSample()));
    QVERIFY(assessment.isForbidden());
    QVERIFY(assessment.reason.contains(QStringLiteral("System device")));
  }

  void filter_blocksSwap()
  {
    DeviceInfo device = makeUsb(QStringLiteral("/dev/sda"));
    device.majorMinor = QStringLiteral("8:0");
    device.removable = false;

    const DeviceAssessment assessment =
        SystemDiskFilter::assess(device, MountInfo::parse(mountInfoSample()));
    QVERIFY(assessment.isForbidden());
    QVERIFY(assessment.reason.contains(QStringLiteral("Swap partition")));
  }

  void filter_blocksVolumeManager()
  {
    DeviceInfo device = makeUsb();
    device.fileSystems << QStringLiteral("crypto_LUKS");

    const DeviceAssessment assessment = SystemDiskFilter::assess(device, {});
    QVERIFY(assessment.isForbidden());
    QVERIFY(assessment.reason.contains(QStringLiteral("encryption")));
  }

  void filter_blocksReadOnly()
  {
    DeviceInfo device = makeUsb();
    device.readOnly = true;
    QVERIFY(SystemDiskFilter::assess(device, {}).isForbidden());
  }

  void filter_asksConfirmationForInternalDisk()
  {
    DeviceInfo device = makeUsb();
    device.removable = false;
    device.transport = QStringLiteral("sata");
    device.partitionScheme = QStringLiteral("gpt");
    device.partitionPaths << QStringLiteral("/dev/sdb1");

    const DeviceAssessment assessment = SystemDiskFilter::assess(device, {});
    QVERIFY(assessment.requiresConfirmation());
    QVERIFY(assessment.reason.contains(QStringLiteral("internal disk")));
    QVERIFY(assessment.reason.contains(QStringLiteral("destroyed")));
  }

  void filter_asksConfirmationForMountedPartitions()
  {
    DeviceInfo device = makeUsb();
    device.partitionPaths << QStringLiteral("/dev/sdb1");
    device.partitionMajorMinors << QStringLiteral("8:17");

    const DeviceAssessment assessment =
        SystemDiskFilter::assess(device, MountInfo::parse(mountInfoSample()));
    QVERIFY(assessment.requiresConfirmation());
    QVERIFY(assessment.reason.contains(QStringLiteral("unmounted")));
    QVERIFY(assessment.reason.contains(QStringLiteral("/media/My Disk")));
  }

  void filter_allowsPlainUsbStick()
  {
    const DeviceAssessment assessment = SystemDiskFilter::assess(makeUsb(), {});
    QCOMPARE(assessment.risk, DeviceRisk::Safe);
    QVERIFY(assessment.reason.isEmpty());
  }

  void filter_doesNotConfuseSimilarNames()
  {
    //--- /dev/sda1 не должен попасть в раздел носителя /dev/sdaa ---
    DeviceInfo device = makeUsb(QStringLiteral("/dev/sdaa"));
    device.majorMinor = QStringLiteral("8:100");

    const DeviceAssessment assessment =
        SystemDiskFilter::assess(device, MountInfo::parse(mountInfoSample()));
    QCOMPARE(assessment.risk, DeviceRisk::Safe);
  }

  void protectedPaths()
  {
    QVERIFY(SystemDiskFilter::isProtectedPath(QStringLiteral("/")));
    QVERIFY(SystemDiskFilter::isProtectedPath(QStringLiteral("/boot/efi")));
    QVERIFY(!SystemDiskFilter::isProtectedPath(QStringLiteral("/run/media/user/USB")));
    QVERIFY(SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/home/user")));
    QVERIFY(!SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/varial")));
    QVERIFY(!SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/varial/backup")));
    //--- флешка в /media, /mnt или /run/media — обычное дело, а не системный каталог
    QVERIFY(!SystemDiskFilter::isProtectedPath(QStringLiteral("/media/darkside/FLASH")));
    QVERIFY(!SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/media/darkside/FLASH")));
    QVERIFY(!SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/mnt/usb")));
    QVERIFY(!SystemDiskFilter::isInsideProtectedPath(QStringLiteral("/run/media/user/FLASH")));
  }

  void sysfs_missingIsNotFatal()
  {
    const SysfsProbe probe = DeviceEnumerator::readSysfs(QStringLiteral("/нет/такого"), "sdb");
    QCOMPARE(probe.sizeBytes, 0ULL);
    QVERIFY(!probe.removable);
    QVERIFY(DeviceEnumerator::readSysfs(QStringLiteral("/sys"), QString()).sizeBytes == 0);
  }
};

QTEST_MAIN(TestDevices)
#include "tst_devices.moc"