//--- Распаковка ISO в каталог раздела: libarchive, запасной путь — bsdtar ---
#pragma once

#include "core/Types.h"

#include <QByteArray>
#include <QString>
#include <functional>
#include <vector>

namespace lufus {

class IsoExtractor {
public:
  struct Result {
    bool ok = false;
    bool cancelled = false;   ///< Распаковка прервана по запросу отмены
    quint64 files = 0;
    quint64 bytes = 0;
    QString error;
    QString usedProgram;   ///< Какой путь отработал: libarchive или bsdtar
  };

  /// Изменение содержимого образа при распаковке: инъекция, замена, удаление, переименование
  enum class TransformType {
    Inject,   ///< Добавить файл, только если его ещё нет
    Replace,  ///< Записать файл, создав или перезаписав
    Delete,   ///< Удалить файл, если он есть
    Rename    ///< Переименовать файл (targetPath -> newPath)
  };

  struct Transform {
    TransformType type = TransformType::Replace;
    QString targetPath;        ///< Путь внутри образа, с разделителями '/'
    QString newPath;           ///< Новый путь для Rename
    QByteArray content;        ///< Содержимое для Inject/Replace
    QString sourcePath;        ///< Альтернатива content — путь на диске
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;
  /// Прогресс распаковки: (записано байт, всего байт). total == 0 — неизвестно,
  /// GUI тогда покажет только проценты. Вызывается не чаще, чем меняется результат.
  using ProgressFn = std::function<void(quint64 done, quint64 total)>;

  /// Распаковать содержимое образа в каталог назначения
  /// prefix — если задан, берутся только файлы внутри этого каталога образа (например «EFI»)
  ///
  /// fileSystem — целевая ФС. Для FAT32 крупный Windows-образ (install.wim >
  /// 4 ГиБ) извлекается особым образом: сам install.wim распаковывается во
  /// временный каталог на обычной ФС и разбивается на .swm-части, потому что
  /// FAT32 не может хранить файл больше 4 ГиБ (иначе 7z падает с E_FAIL).
  ///
  /// cancelled — при срабатывании дочерние процессы (libarchive/bsdtar/7z/wimlib)
  /// убиваются, результат возвращается с Result::cancelled
  static Result extract(const QString &imagePath,
                        const QString &destinationDir,
                        const LogFn &log = {},
                        const QString &prefix = QString(),
                        FileSystemKind fileSystem = FileSystemKind::Fat32,
                        const CancelFn &cancelled = {},
                        const ProgressFn &progress = {});

  /// Распаковать с применением трансформаций: инъекция, замена, удаление, переименование
  ///
  /// Трансформации применяются к уже распакованному дереву, поэтому работают
  /// одинаково на обоих путях распаковки (libarchive и bsdtar) и не зависят от
  /// того, встретился ли путь в архиве. При заданном prefix применяются только
  /// трансформации, попадающие внутрь него: в ESP уходит лишь содержимое EFI.
  ///
  /// fileSystem — если Fat32 и образ Windows с install.wim > 4 GiB, делает
  /// автоматический сплит на .swm части (как Rufus в режиме Alt-E).
  static Result extractWithTransforms(const QString &imagePath,
                                      const QString &destinationDir,
                                      const std::vector<Transform> &transforms,
                                      const LogFn &log = {},
                                      const QString &prefix = QString(),
                                      FileSystemKind fileSystem = FileSystemKind::Fat32,
                                      const CancelFn &cancelled = {},
                                      const ProgressFn &progress = {});

  /// Извлечь ровно один файл образа (например `sources/install.wim`) в
  /// destinationDir, сохранив относительный путь: результат окажется по
  /// адресу `destinationDir/<memberPath>`.
  ///
  /// Для UDF-образов libarchive не используется (как и в extract): 7z сначала
  /// распаковывает файл во временный каталог внутри destinationDir, затем
  /// переименовывает его на место. Место под промежуточную копию должен
  /// обеспечить вызывающий: размер файла + запас.
  static Result extractSingleFile(const QString &imagePath,
                                  const QString &memberPath,
                                  const QString &destinationDir,
                                  const LogFn &log = {},
                                  const CancelFn &cancelled = {},
                                  const ProgressFn &progress = {});

  /// Сборка libarchive доступна при сборке с LUFUS_HAVE_LIBARCHIVE
  static bool libarchiveAvailable();

  /// Проверка пути внутри образа: отсекаем абсолютные пути и выход за пределы каталога
  static bool isSafeEntryPath(const QString &path);

  /// Есть ли в образе дескриптор UDF («NSR02»/«NSR03» в VRS после ISO9660).
  /// Для таких образов реальное содержимое лежит в UDF, который
  /// nixpkgs-libarchive не читает, поэтому распаковку ведём через 7z.
  static bool imageHasUdf(const QString &imagePath);

  /// Сообщение об ошибке и объём из результата для журнала
  static QString describe(const Result &result);
};

} // namespace lufus