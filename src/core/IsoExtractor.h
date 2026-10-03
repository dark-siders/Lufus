//--- Распаковка ISO в каталог раздела: libarchive, запасной путь — bsdtar ---
#pragma once

#include <QString>
#include <functional>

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

  using LogFn = std::function<void(const QString &line)>;

  /// Распаковать содержимое образа в каталог назначения
  /// prefix — если задан, берутся только файлы внутри этого каталога образа (например «EFI»)
  static Result extract(const QString &imagePath,
                        const QString &destinationDir,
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