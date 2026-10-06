//--- Распаковка ISO в каталог раздела: libarchive, запасной путь — bsdtar ---
#pragma once

#include <QByteArray>
#include <QString>
#include <functional>
#include <vector>

namespace lufsus {

class IsoExtractor {
public:
  struct Result {
    bool ok = false;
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

  /// Распаковать содержимое образа в каталог назначения
  /// prefix — если задан, берутся только файлы внутри этого каталога образа (например «EFI»)
  static Result extract(const QString &imagePath,
                        const QString &destinationDir,
                        const LogFn &log = {},
                        const QString &prefix = QString());

  /// Распаковать с применением трансформаций: инъекция, замена, удаление, переименование
  ///
  /// Трансформации применяются к уже распакованному дереву, поэтому работают
  /// одинаково на обоих путях распаковки (libarchive и bsdtar) и не зависят от
  /// того, встретился ли путь в архиве. При заданном prefix применяются только
  /// трансформации, попадающие внутрь него: в ESP уходит лишь содержимое EFI.
  static Result extractWithTransforms(const QString &imagePath,
                                      const QString &destinationDir,
                                      const std::vector<Transform> &transforms,
                                      const LogFn &log = {},
                                      const QString &prefix = QString());

  /// Сборка libarchive доступна при сборке с LUFUS_HAVE_LIBARCHIVE
  static bool libarchiveAvailable();

  /// Проверка пути внутри образа: отсекаем абсолютные пути и выход за пределы каталога
  static bool isSafeEntryPath(const QString &path);

  /// Сообщение об ошибке и объём из результата для журнала
  static QString describe(const Result &result);
};

} // namespace lufsus