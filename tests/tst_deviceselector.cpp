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
  lufsus::DeviceSelector selector;
  selector.setDevices(lufsus::DeviceEnumerator::demoDevices());

  auto *combo = selector.findChild<QComboBox *>();
  QVERIFY(combo != nullptr);

  const QList<lufsus::MountEntry> mounts = lufsus::MountInfo::read();

  int forbidden = 0;

  //--- Сверяемся с решением фильтра, а не с текстом: так тест не сломается от правки формулировок ---
  for (int row = 0; row < combo->count(); ++row) {
    const lufsus::DeviceInfo device = combo->itemData(row).value<lufsus::DeviceInfo>();
    if (lufsus::SystemDiskFilter::assess(device, mounts).isForbidden()) {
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
  lufsus::DeviceSelector selector;
  selector.setDevices(lufsus::DeviceEnumerator::demoDevices());

  QVERIFY(selector.hasSelection());
  QVERIFY2(selector.isSelectionWritable(), selector.selectedDevice().path.toUtf8().constData());
  QVERIFY(!selector.selectedDevice().systemDisk);
}

void TestDeviceSelector::selectingUsbDeviceAllowsStart()
{
  lufsus::DeviceSelector selector;
  selector.setDevices(lufsus::DeviceEnumerator::demoDevices());

  const lufsus::DeviceInfo usb = selector.selectedDevice();
  QVERIFY(usb.removable);
  QCOMPARE(selector.selectedAssessment().risk, lufsus::DeviceRisk::Safe);
}

QTEST_MAIN(TestDeviceSelector)
#include "tst_deviceselector.moc"