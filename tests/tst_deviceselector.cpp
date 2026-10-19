//--- Проверка виджета выбора носителя: системный диск виден, но не выбирается ---
#include "ui/DeviceSelector.h"

#include "core/DeviceEnumerator.h"
#include "core/MountInfo.h"
#include "core/SystemDiskFilter.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QTest>

namespace {

bool itemSelectable(QComboBox *combo, int row)
{
  const QModelIndex index = combo->model()->index(row, 0);
  return (combo->model()->flags(index) & Qt::ItemIsEnabled) != 0;
}

} // namespace

class TestDeviceSelector : public QObject {
  Q_OBJECT

private Q_SLOTS:
  void listKeepsSystemDiskVisibleButDisabled();
  void firstWritableDeviceIsSelectedAutomatically();
  void selectingUsbDeviceAllowsStart();
};

void TestDeviceSelector::listKeepsSystemDiskVisibleButDisabled()
{
  lufus::DeviceSelector selector;
  selector.setDevices(lufus::DeviceEnumerator::demoDevices());

  auto *combo = selector.findChild<QComboBox *>();
  QVERIFY(combo != nullptr);

  const QList<lufus::MountEntry> mounts = lufus::MountInfo::read();

  int forbidden = 0;

  //--- Сверяемся с решением фильтра, а не с текстом: так тест не сломается от правки формулировок ---
  for (int row = 0; row < combo->count(); ++row) {
    const lufus::DeviceInfo device = combo->itemData(row).value<lufus::DeviceInfo>();
    if (lufus::SystemDiskFilter::assess(device, mounts).isForbidden()) {
      ++forbidden;
      QVERIFY2(!itemSelectable(combo, row), device.path.toUtf8().constData());
    } else {
      QVERIFY2(itemSelectable(combo, row), device.path.toUtf8().constData());
    }
  }

  //--- Системный носитель из демо-набора обязан остаться в списке видимым ---
  QCOMPARE(forbidden, 1);
}

void TestDeviceSelector::firstWritableDeviceIsSelectedAutomatically()
{
  lufus::DeviceSelector selector;
  selector.setDevices(lufus::DeviceEnumerator::demoDevices());

  QVERIFY(selector.hasSelection());
  QVERIFY2(selector.isSelectionWritable(), selector.selectedDevice().path.toUtf8().constData());
  QVERIFY(!selector.selectedDevice().systemDisk);
}

void TestDeviceSelector::selectingUsbDeviceAllowsStart()
{
  lufus::DeviceSelector selector;
  selector.setDevices(lufus::DeviceEnumerator::demoDevices());

  const lufus::DeviceInfo usb = selector.selectedDevice();
  QVERIFY(usb.removable);
  QCOMPARE(selector.selectedAssessment().risk, lufus::DeviceRisk::Safe);
}

QTEST_MAIN(TestDeviceSelector)
#include "tst_deviceselector.moc"