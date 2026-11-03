#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace lufus {

/// Один образ внутри WIM — по данным XML-описания
struct WimImageInfo
{
  int index = 0;
  QString name;
  QString description;

  /// Название редакции из XML-ресурса образа. Именно оно показывается
  /// в Проводнике, поэтому важнее технического name.
  QString displayName;
  QString displayDescription;

  /// EDITIONID из <WINDOWS><EDITIONID> (Professional, Core, Enterprise и др.)
  QString editionId;

  quint64 fileCount = 0;
  quint64 dirCount = 0;
  quint64 totalBytes = 0;

  /// Номер сборки Windows изнутри образа. Надёжнее, чем разбор ei.cfg:
  /// лежит в самом WIM, а не в обёртке ISO.
  int build = 0;

  /// Языки образа из блока <LANGUAGES>. Нужны для элемента BCD 12000005:
  /// winload грузит *.mui именно по этой локали, и при несовпадении экран
  /// ошибки остаётся пустым. defaultLanguage — предпочтительный вариант.
  QString defaultLanguage;
  QStringList languages;

  /// Признак загрузочного образа (boot.wim)
  bool boot = false;
};

/// Одна операция правки WIM на месте
struct WimUpdate
{
  enum class Kind {
    Add,     ///< добавить файл из sourcePath по пути pathInWim
    Delete,  ///< удалить файл по пути pathInWim
  };

  Kind kind = Kind::Add;

  /// Путь внутри образа, с ведущим «/», прямые слэши
  QString pathInWim;

  /// Путь на диске. Только для Kind::Add.
  QString sourcePath;
};

/// Обёртка над wimlib-imagex.
///
/// Ключевой момент: образ правится НА МЕСТЕ командой `wimlib-imagex update`,
/// которая дописывает в WIM новые блоки данных и меняет метаданные образа.
/// Размер образа при этом растёт, но NAME/DESCRIPTION/DISPLAYNAME сохраняются —
/// в отличие от пересборки через export + capture. Полная перезапись WIM
/// (и гигабайтный временный файл на хосте) не требуется.
///
/// Ни одна операция не вызывает shell: только QProcess со списком аргументов.
class WimTool
{
public:
  /// Возвращает true, если отмена запрошена
  using CancelFn = std::function<bool()>;

  /// Ход применения образа: процент из вывода wimlib-imagex (0–100)
  using ProgressFn = std::function<void(int percent)>;

  /// Утилита не найдена в PATH
  static bool isAvailable();

  /// Полный путь к wimlib-imagex либо пустая строка
  static QString executablePath();

  /// Внятное объяснение вместо ошибки, если утилиты нет
  static QString missingReason();

  /// Метаданные всех образов: `info --xml`.
  /// Разбор XML вынесен в parseImageList и тестируется без утилиты.
  static QList<WimImageInfo> listImages(const QString &wimPath, QString *error = nullptr);

  /// Человекочитаемая подпись редакции для UI/WTG (Home/Pro/и др.)
  static QString friendlyEditionName(const WimImageInfo &info);

  /// Плоский список путей внутри образа: `dir`.
  /// Корневой элемент «/» в результат не попадает.
  static QStringList listFiles(const QString &wimPath, int image, QString *error = nullptr);

  /// Извлечь один путь из образа в destDir: `extract`.
  /// Внутри destDir структура каталогов сохраняется.
  static bool extractPath(const QString &wimPath, int image, const QString &pathInWim,
                          const QString &destDir, QString *error = nullptr);

  /// Правка образа на месте: `update WIM IMAGE` с командами через stdin.
  /// Порядок операций сохраняется: сначала Delete, затем Add.
  static bool update(const QString &wimPath, int image, const QList<WimUpdate> &updates,
                     const CancelFn &isCancelled = {}, QString *error = nullptr);

  /// Применить образ к разделу или каталогу: `apply <wim> <index> <dest>`.
  /// Для Windows To Go dest — это /dev/sdX2 (несмонтированный NTFS): wimlib
  /// пишет прямо в raw-устройство и сохраняет ACL/переходы (применение в
  /// смонтированный каталог их теряет, и установка уходит в цикл OOBE).
  static bool apply(const QString &wimPath, int image, const QString &destinationPath,
                    const ProgressFn &progress = {}, const CancelFn &isCancelled = {},
                    QString *error = nullptr);

  /// Сборка аргументов `apply` без запуска утилиты — тестируется отдельно
  static bool buildApplyCommand(const QString &wimPath, int image,
                                const QString &destinationPath, QStringList *arguments,
                                QString *error = nullptr);

  /// Собирает командный файл для wimlib-imagex update из списка операций.
  /// Формат: первым идёт путь на диске, вторым — путь внутри образа,
  /// оба в двойных кавычках. Возвращает false, если путь содержит
  /// символы, которые ломают построчный формат.
  static bool buildCommandFile(const QList<WimUpdate> &updates, QString *text, QString *error = nullptr);

  /// Разбор XML-описания WIM (`info --xml`). Утилита не требуется.
  /// Кодировку определяет сам XML-парсер: wimlib отдаёт UTF-16 с BOM.
  static QList<WimImageInfo> parseImageList(const QByteArray &xml, QString *error = nullptr);

  /// Загрузочный индекс WIM: `info --header`, поле Boot Index.
  /// Это тот образ, который грузит Windows Setup, — в него должны попадать
  /// Autounattend.xml и правленый SYSTEM. В стандартном boot.wim их два
  /// (1 — Windows PE, 2 — Windows Setup), и Boot Index обычно равен 2.
  /// 0 означает, что загрузочный образ в заголовке не задан.
  /// -1 при ошибке (файл не найден, утилита не смогла, поле не разобрано).
  static int bootIndex(const QString &wimPath, QString *error = nullptr);

  /// Разбор вывода `info --header`: находит строку Boot Index
  /// (формат `Boot Index = 2`; формат обычного `info` — `Boot Index: 2`
  /// тоже понимается). Утилита не требуется.
  /// true — строка найдена, *index = её значение (0 допустимо);
  /// false — строки нет, error заполнен.
  static bool parseBootIndex(const QByteArray &headerText, int *index, QString *error = nullptr);

  /// Проверка пути перед передачей в wimlib: ведущий «/», прямые слэши,
  /// без «..» и без управляющих символов. Нужен потому, что пути приходят
  /// из недоверенного WIM.
  static bool isSafeWimPath(const QString &pathInWim, QString *error = nullptr);

  /// Нормализация пути внутри образа: прямые слэши, ведущий «/»
  static QString normalizePath(const QString &pathInWim);
};

}  // namespace lufus
