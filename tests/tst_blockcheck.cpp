//--- Диалог проверки носителя: карта блоков строится по настоящему результату ---
#include "ui/BlockCheckDialog.h"

#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>

class TestBlockCheckDialog : public QObject {
  Q_OBJECT
private Q_SLOTS:
  void dialogRunsRealCheck() {
    QTemporaryDir dir;
    const QString device = dir.filePath(QStringLiteral("device.img"));
    QFile file(device);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.resize(4 * 1024 * 1024);
    file.close();

    lufsus::BlockCheckDialog dialog;
    dialog.setDevicePath(device);
    QCOMPARE(dialog.devicePath(), device);
    QVERIFY(dialog.isNonDestructive());

    QSignalSpy progressSpy(&dialog, &lufsus::BlockCheckDialog::progressChanged);
    QSignalSpy logSpy(&dialog, &lufsus::BlockCheckDialog::logMessage);

    auto *start = dialog.findChild<QPushButton *>();
    QVERIFY(start != nullptr);
    dialog.start();

    for (int i = 0; i < 200 && progressSpy.isEmpty(); ++i) {
      QTest::qWait(50);
    }
    QVERIFY2(!progressSpy.isEmpty(), "проверка не отчиталась о прогрессе");
    QVERIFY(!logSpy.isEmpty());
    QVERIFY2(logSpy.last().at(0).toString().contains(QStringLiteral("битых блоков не найдено"), Qt::CaseInsensitive),
             qPrintable(logSpy.last().at(0).toString()));
  }
};

QTEST_MAIN(TestBlockCheckDialog)
#include "tst_blockcheck.moc"
