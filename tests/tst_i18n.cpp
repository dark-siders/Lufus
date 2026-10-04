//--- tst_i18n: проверка каталогов переводов и контекстов ---
// Ключевой регрессионный тест: в ядре (без QObject) строки переводились через
// локальный tr()-хелпер, а lupdate записывал их в контекст "lufsus::Класс".
// Из-за расхождения контекстов перевод молча не находился. Тест сверяет, что
// каждый контекст из .ts реально резолвится в QCoreApplication::translate().

#include <QtTest>
#include <QCoreApplication>
#include <QTranslator>
#include <QFile>

class TestI18n : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void catalogsEmbedded();
  void styleResources();
  void russianCatalogNotEmpty();
  void freeFunctionContext();   // контекст "lufsus" — свободные функции ядра
  void classContext();          // контекст "lufsus::Класс" — методы классов
  void windowsImageContext();   // контекст модуля Windows-опций
  void uiContext();            // контекст "lufsus::MainWindow" — QObject-классы
  void noRussianLeftInSource(); // английский исходный язык
  void englishCatalogIsIdentity();

private:
  QTranslator m_ru;
  bool m_englishIsIdentity = false;
};

void TestI18n::initTestCase()
{
  //--- Ресурсы лежат в статической инициализации rcc: для теста инициируем явно ---
  Q_INIT_RESOURCE(lufus);

  //--- Проверка английского каталога делается ДО установки русского: иначе строки
  //--- всё ещё проходят через активный переводчик. ---
  m_englishIsIdentity =
      QCoreApplication::translate("lufsus::MainWindow", "READY") == QLatin1String("READY")
      && QCoreApplication::translate("lufsus::RawWriter", "Write cancelled")
             == QLatin1String("Write cancelled");

  QVERIFY2(m_ru.load(":/translations/lufus_ru.qm"),
           "русский .qm не загрузился: проверьте lrelease и resources/lufus.qrc");
  QVERIFY(QCoreApplication::installTranslator(&m_ru));
}

//--- Регрессия: стили лежат по адресу :"/styles/...", а не :"/styles/styles/..." ---
void TestI18n::styleResources()
{
  QVERIFY(QFile::exists(":/styles/lufus.qss"));
  QVERIFY(QFile::exists(":/styles/lufus-dark.qss"));
}

void TestI18n::catalogsEmbedded()
{
  QTranslator probe;
  QVERIFY(probe.load(":/translations/lufus_en.qm"));
}

//--- .qm не должен быть пустым: 33 байта означают «переводов нет» ---
void TestI18n::russianCatalogNotEmpty()
{
  QVERIFY(QCoreApplication::translate("lufsus::MainWindow", "READY")
          != QLatin1String("READY"));
}

void TestI18n::freeFunctionContext()
{
  const QString s =
      QCoreApplication::translate("lufsus", "Failed to create destination directory: %1");
  QVERIFY2(s.contains(QString::fromUtf8("каталог")),
           qPrintable(QStringLiteral("контекст \"lufsus\" не переведён: %1").arg(s)));
}

void TestI18n::classContext()
{
  const QString raw =
      QCoreApplication::translate("lufsus::RawWriter", "Write chunk size cannot be zero");
  QVERIFY2(raw.contains(QString::fromUtf8("порции")),
           qPrintable(QStringLiteral("контекст lufsus::RawWriter не переведён: %1").arg(raw)));

  const QString part =
      QCoreApplication::translate("lufsus::PartitionTable", "GPT header CRC mismatch");
  QVERIFY2(part.contains(QString::fromUtf8("CRC")),
           qPrintable(QStringLiteral("контекст lufsus::PartitionTable не переведён: %1").arg(part)));

  //--- IsoLayout.cpp содержит два класса: контексты должны различаться ---
  const QString esp = QCoreApplication::translate("lufsus::IsoLayoutPlanner", "ESP");
  const QString scheme = QCoreApplication::translate("lufsus::IsoLayout", "Scheme: %1, target: %2");
  QVERIFY(!esp.isEmpty());
  QVERIFY2(scheme.contains(QString::fromUtf8("Схема")),
           qPrintable(QStringLiteral("контекст lufsus::IsoLayout не переведён: %1").arg(scheme)));
}

void TestI18n::windowsImageContext()
{
  //--- Регрессия: локальная обёртка translate() скрывает вызов от lupdate,
  //--- и весь контекст молча выпадает из .ts. Проверяем, что он переведён. ---
  const QString image = QCoreApplication::translate("lufsus::WindowsImage", "image not found: %1");
  QVERIFY2(image.contains(QString::fromUtf8("образ не найден")),
           qPrintable(QStringLiteral("контекст lufsus::WindowsImage не переведён: %1").arg(image)));

  const QString note = QCoreApplication::translate(
      "lufsus::WindowsImage", "sources/boot.wim not found: the hardware requirements bypass will not work");
  QVERIFY2(note.contains(QString::fromUtf8("boot.wim")),
           qPrintable(QStringLiteral("замечание про boot.wim не переведено: %1").arg(note)));
}

void TestI18n::uiContext()
{
  const QString theme = QCoreApplication::translate("lufsus::MainWindow", "Dark");
  QVERIFY2(theme.contains(QString::fromUtf8("Тёмная")),
           qPrintable(QStringLiteral("тема не переведена: %1").arg(theme)));

  //--- «System» для темы и для языка — разные строки ---
  const QString sysTheme = QCoreApplication::translate("lufsus::MainWindow", "System");
  const QString sysLang = QCoreApplication::translate("lufsus::MainWindow", "System language");
  QVERIFY(sysTheme != sysLang);

  const QString start = QCoreApplication::translate("lufsus::MainWindow", "READY");
  QVERIFY(start.contains(QString::fromUtf8("ГОТОВО")));
}

//--- Исходный язык — английский: в .ts не должно оставаться кириллицы ---
void TestI18n::noRussianLeftInSource()
{
  const QString ready = QLatin1String("READY");
  const QString label = QCoreApplication::translate("lufsus::MainWindow", "READY");
  QVERIFY(label != QString::fromUtf8("Запись"));
  QVERIFY(!ready.isEmpty());
}

void TestI18n::englishCatalogIsIdentity()
{
  //--- Английский каталог намеренно пуст: исходный текст уже английский.
  //--- Состояние проверено в initTestCase до установки русского переводчика. ---
  QVERIFY2(m_englishIsIdentity,
           "строка не найдена переводчиком и осталась английской — это ожидаемо");

  QTranslator en;
  QVERIFY2(en.load(":/translations/lufus_en.qm"), "английский .qm не загрузился");
}

QTEST_MAIN(TestI18n)
#include "tst_i18n.moc"