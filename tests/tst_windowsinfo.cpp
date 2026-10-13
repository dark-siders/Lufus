//--- tst_windowsinfo: обнаружение установочного образа Windows ---
// Проверяем разбор синтетических ISO и распакованного каталога: наличие
// sources/install.*, boot.wim, winre.wim, appraiserres.dll, SkuSiPolicy.p7b,
// разбор ei.cfg (сборка, канал, редакция, язык) и признак обхода OOBE.

#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>

#include "core/IsoExtractor.h"
#include "core/windows/WindowsImage.h"
#include "IsoImageBuilder.h"

using namespace lufsus;

namespace {

/// Реалистичный ei.cfg Windows 11 24H2
QByteArray eiCfg(const QString &build, const QString &edition = QStringLiteral("Professional"))
{
  const QString text = QStringLiteral("[Channel]\nRetail\n[Version]\nBuild=%1\n"
                                     "[EditionID]\n%2\n[Language]\n0409\n");
  return text.arg(build, edition).toUtf8();
}

IsoImageBuilder::Options windowsIso(const QByteArray &eiCfgData)
{
  IsoImageBuilder::Options options;
  options.volumeLabel = QStringLiteral("WIN11");
  options.volumeSpaceSectors = 20000;
  options.elTorito = true;
  options.fileContentSize = 4096;
  options.files = {
      QStringLiteral("ei.cfg"),
      QStringLiteral("efi/boot/bootx64.efi"),
      QStringLiteral("efi/microsoft/boot/bootmgfw.efi"),
      QStringLiteral("bootmgr"),
      QStringLiteral("sources/boot.wim"),
      QStringLiteral("sources/install.wim"),
      QStringLiteral("sources/appraiserres.dll"),
      QStringLiteral("sources/SkuSiPolicy.p7b"),
      QStringLiteral("sources/boot.wim.1"),
      QStringLiteral("setup.exe"),
  };
  options.fileContents.insert(QStringLiteral("ei.cfg"), eiCfgData);
  return options;
}

} // namespace

class TestWindowsInfo : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();

  void detectsWindows11Iso();
  void detectsWindows10Iso();
  void detectsInstallEsd();
  void noWindowsFiles();
  void missingBootWimAddsNote();
  void eiCfgBuildFormats();
  void idwbinfoBuildNumber();
  void inspectsExtractedDirectory();
  void missingDirectory();
  void missingImage();
  void describeAndFit();
};

void TestWindowsInfo::initTestCase()
{
  //--- Без libarchive обнаружение Windows невозможно: тесты бессмысленны ---
  QVERIFY2(IsoExtractor::libarchiveAvailable(), "тест требует сборку с libarchive");
}

void TestWindowsInfo::detectsWindows11Iso()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("win11.iso"));
  QVERIFY(IsoImageBuilder::write(image, windowsIso(eiCfg(QStringLiteral("22631.4169")))));

  QString error;
  const WindowsImageInfo info = WindowsImage::inspectIso(image, &error);
  QVERIFY2(error.isEmpty(), qPrintable(error));

  QVERIFY(info.valid);
  QVERIFY(info.isWindows);
  QVERIFY(info.isWindows11);
  QVERIFY(info.needsOnlineAccountBypass);

  QVERIFY(info.hasInstallWim);
  QVERIFY(!info.hasInstallEsd);
  QVERIFY(info.hasBootWim);
  QVERIFY(info.hasAppraiserRes);
  QVERIFY(info.hasSkuSiPolicy);

  QCOMPARE(info.installImagePath, QStringLiteral("sources/install.wim"));
  QCOMPARE(info.bootImagePath, QStringLiteral("sources/boot.wim"));
  QCOMPARE(info.build, 22631);
  QCOMPARE(info.editionId, QStringLiteral("Professional"));
  QCOMPARE(info.languageCode, QStringLiteral("0409"));
  QCOMPARE(info.channel, QStringLiteral("Retail"));
  QVERIFY(info.eiCfg.contains(QStringLiteral("Build=22631.4169")));

  QCOMPARE(info.installImageSize, quint64(4096));
  QVERIFY(!info.installImageExceeds4GiB);
  //--- Проецируемый объём: сумма обычных файлов, каталоги не считаются ---
  QVERIFY(info.contentSize >= info.installImageSize);
  QVERIFY(info.notes.isEmpty());
}

void TestWindowsInfo::detectsWindows10Iso()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("win10.iso"));
  QVERIFY(IsoImageBuilder::write(
      image, windowsIso(eiCfg(QStringLiteral("19045"), QStringLiteral("Home")))));

  const WindowsImageInfo info = WindowsImage::inspectIso(image);
  QVERIFY(info.isWindows);
  QVERIFY(!info.isWindows11);
  //--- Windows 10: OOBE не требует сетевую учётную запись Microsoft ---
  QVERIFY(!info.needsOnlineAccountBypass);
  QCOMPARE(info.build, 19045);
  QCOMPARE(info.editionId, QStringLiteral("Home"));
}

void TestWindowsInfo::detectsInstallEsd()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("esd.iso"));

  IsoImageBuilder::Options options = windowsIso(eiCfg(QStringLiteral("26100.1742")));
  options.files.removeAll(QStringLiteral("sources/install.wim"));
  options.files.append(QStringLiteral("sources/install.esd"));
  QVERIFY(IsoImageBuilder::write(image, options));

  const WindowsImageInfo info = WindowsImage::inspectIso(image);
  QVERIFY(info.isWindows);
  QVERIFY(info.hasInstallEsd);
  QVERIFY(!info.hasInstallWim);
  QCOMPARE(info.installImagePath, QStringLiteral("sources/install.esd"));
  QCOMPARE(info.installImageSize, quint64(4096));
}

void TestWindowsInfo::noWindowsFiles()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("linux.iso"));

  IsoImageBuilder::Options options;
  options.volumeSpaceSectors = 4000;
  options.files = {
      QStringLiteral("efi/boot/bootx64.efi"),
      QStringLiteral("isolinux/isolinux.cfg"),
  };
  QVERIFY(IsoImageBuilder::write(image, options));

  const WindowsImageInfo info = WindowsImage::inspectIso(image);
  QVERIFY(info.valid);
  QVERIFY(!info.isWindows);
  QVERIFY(!info.isWindows11);
  QVERIFY(!info.hasInstallWim);
  //--- Для не-Windows образа не навешиваем замечаний про boot.wim ---
  QVERIFY(info.notes.isEmpty());
  QVERIFY(info.contentSize > 0);
}

void TestWindowsInfo::missingBootWimAddsNote()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("nowim.iso"));

  IsoImageBuilder::Options options = windowsIso(eiCfg(QStringLiteral("22631")));
  options.files.removeAll(QStringLiteral("sources/boot.wim"));
  QVERIFY(IsoImageBuilder::write(image, options));

  const WindowsImageInfo info = WindowsImage::inspectIso(image);
  QVERIFY(info.isWindows);
  QVERIFY(!info.hasBootWim);
  QCOMPARE(info.notes.size(), 1);
  QVERIFY(info.notes.first().contains(QStringLiteral("boot.wim")));
}

//--- ei.cfg встречается в разных форматах: разбираем все три ---
void TestWindowsInfo::eiCfgBuildFormats()
{
  QVERIFY(WindowsImage::needsOnlineAccountBypass(22621));
  QVERIFY(WindowsImage::needsOnlineAccountBypass(26200));
  QVERIFY(!WindowsImage::needsOnlineAccountBypass(22620));
  QVERIFY(!WindowsImage::needsOnlineAccountBypass(22000));

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("formats.iso"));

  //--- «10.0.19045»: номер сборки не первая группа цифр ---
  QVERIFY(IsoImageBuilder::write(
      image, windowsIso(eiCfg(QStringLiteral("10.0.19045"), QStringLiteral("Enterprise")))));
  WindowsImageInfo info = WindowsImage::inspectIso(image);
  QCOMPARE(info.build, 19045);
  QVERIFY(info.isWindows);
  QVERIFY(!info.isWindows11);

  //--- «7601»: короткая сборка ---
  QVERIFY(IsoImageBuilder::write(image, windowsIso(eiCfg(QStringLiteral("7601")))));
  info = WindowsImage::inspectIso(image);
  QCOMPARE(info.build, 7601);
  QVERIFY(!info.isWindows11);

  //--- Без [Version]: образ Windows, но сборка неизвестна ---
  QVERIFY(IsoImageBuilder::write(image,
                                 windowsIso(QByteArrayLiteral("[EditionID]\nProfessional\n"))));
  info = WindowsImage::inspectIso(image);
  QVERIFY(info.isWindows);
  QCOMPARE(info.build, 0);
  QVERIFY(!info.needsOnlineAccountBypass);
}

//--- Номер сборки без ei.cfg: берём из sources/idwbinfo.txt (25H2/26H2) ---
void TestWindowsInfo::idwbinfoBuildNumber()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString image = dir.filePath(QStringLiteral("idwbinfo.iso"));

  IsoImageBuilder::Options options = windowsIso(QByteArray());
  options.files.removeAll(QStringLiteral("ei.cfg"));
  options.files.append(QStringLiteral("sources/idwbinfo.txt"));
  options.fileContents.clear();
  options.fileContents.insert(QStringLiteral("sources/idwbinfo.txt"),
                              QByteArrayLiteral("[Channel]\nRetail\n[BuildInfo]\nBuildNumber=26200\n"));
  QVERIFY(IsoImageBuilder::write(image, options));

  const WindowsImageInfo info = WindowsImage::inspectIso(image);
  QVERIFY(info.isWindows);
  QCOMPARE(info.build, 26200);
  QVERIFY(info.isWindows11);
  QVERIFY(info.needsOnlineAccountBypass);

  //--- Каталог: тот же разбор через sources/idwbinfo.txt ---
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  QVERIFY(QDir(directory.path()).mkpath(QStringLiteral("sources")));
  QFile file(QDir(directory.path()).filePath(QStringLiteral("sources/idwbinfo.txt")));
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(QByteArrayLiteral("BuildNumber=22631\n"));
  file.close();
  const WindowsImageInfo dirInfo = WindowsImage::inspectDirectory(directory.path());
  QVERIFY(dirInfo.valid);
  QCOMPARE(dirInfo.build, 22631);
}

void TestWindowsInfo::inspectsExtractedDirectory()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("sources")));

  const auto writeFile = [&dir](const QString &relative, const QByteArray &data) {
    QFile file(QDir(dir.path()).filePath(relative));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(data);
  };

  writeFile(QStringLiteral("ei.cfg"), eiCfg(QStringLiteral("22621.525")));
  writeFile(QStringLiteral("sources/install.wim"), QByteArray(2048, 'W'));
  writeFile(QStringLiteral("sources/boot.wim"), QByteArray(1024, 'B'));
  writeFile(QStringLiteral("sources/appraiserres.dll"), QByteArray(64, 'A'));

  const WindowsImageInfo info = WindowsImage::inspectDirectory(dir.path());
  QVERIFY(info.valid);
  QVERIFY(info.isWindows);
  QVERIFY(info.isWindows11);
  //--- 22621 — ровно порог 22H2: обход OOBE уже нужен ---
  QVERIFY(info.needsOnlineAccountBypass);
  QVERIFY(info.hasInstallWim);
  QVERIFY(info.hasBootWim);
  QVERIFY(info.hasAppraiserRes);
  QVERIFY(!info.hasRecoveryWim);
  QVERIFY(!info.hasSkuSiPolicy);
  QCOMPARE(info.installImageSize, quint64(2048));
  QCOMPARE(info.installImagePath, QStringLiteral("sources/install.wim"));
  QCOMPARE(info.recoveryImagePath, QString());
  QCOMPARE(info.build, 22621);
  QVERIFY(info.notes.isEmpty());
}

void TestWindowsInfo::missingDirectory()
{
  const WindowsImageInfo info =
      WindowsImage::inspectDirectory(QStringLiteral("/nonexistent/lufus"));
  QVERIFY(!info.valid);
  QVERIFY(!info.isWindows);
}

void TestWindowsInfo::missingImage()
{
  QString error;
  const WindowsImageInfo info =
      WindowsImage::inspectIso(QStringLiteral("/nonexistent/win11.iso"), &error);
  QVERIFY(!info.valid);
  QVERIFY(!error.isEmpty());
}

void TestWindowsInfo::describeAndFit()
{
  WindowsImageInfo info;
  info.valid = true;
  QVERIFY(WindowsImage::describe(info).contains(QStringLiteral("not a Windows")));

  info.isWindows = true;
  info.isWindows11 = true;
  info.build = 22631;
  info.editionId = QStringLiteral("Professional");
  const QString described = WindowsImage::describe(info);
  QVERIFY(described.contains(QStringLiteral("Windows 11")));
  QVERIFY(described.contains(QStringLiteral("22631")));
  QVERIFY(described.contains(QStringLiteral("Professional")));

  info.isWindows11 = false;
  info.build = 19045;
  QVERIFY(WindowsImage::describe(info).contains(QStringLiteral("Windows 10")));

  //--- Неизвестный объём: решение остаётся за планировщиком разметки ---
  info.contentSize = 0;
  QVERIFY(WindowsImage::fitsDevice(info, 0));

  info.contentSize = 5ull * 1024 * 1024 * 1024;
  QVERIFY(!WindowsImage::fitsDevice(info, 1024ull * 1024 * 1024));
  QVERIFY(WindowsImage::fitsDevice(info, 16ull * 1024 * 1024 * 1024));
}

QTEST_MAIN(TestWindowsInfo)
#include "tst_windowsinfo.moc"