//--- Обёртка над syslinux/extlinux: поиск, версия, установка на FAT-раздел ---
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <functional>

namespace lufsus {

class SyslinuxTool {
public:
  struct Info {
    QString executable;   ///< Найденный syslinux или extlinux
    QString shareDir;     ///< Каталог с модулями (.c32, ldlinux.c32)
    QString version;      ///< Версия, например «6.04»
    bool valid() const { return !executable.isEmpty(); }
  };

  struct Result {
    bool ok = false;
    bool cancelled = false;
    QString error;
    QStringList log;
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;

  /// Найти установленный syslinux/extlinux и каталог с модулями
  static Info locate();
  static bool available();

  /// Извлечь каталог с модулями по пути к исполняемому файлу
  static QString shareDirectory(const QString &executablePath);
  /// Версия из вывода `syslinux --version`
  static QString version(const QString &executablePath);

  /// Установить загрузочный сектор syslinux на FAT-раздел.
  ///
  /// directory — каталог внутри файловой системы, где лежит загрузочный
  /// конфиг, с ведущим «/»: «/isolinux», «/syslinux» или «/». Раздел должен
  /// быть размонтирован: syslinux пишет в FS своим драйвером, минуя ядро.
  static Result install(const QString &partitionPath, const QString &directory,
                        const LogFn &log = {}, const CancelFn &cancelled = {});

  /// Скопировать модули Syslinux из shareDir в каталог внутри смонтированной ФС.
  /// Выравнивает версии .c32 с устанавливаемым ldlinux.c32 (как Rufus).
  static Result installModules(const QString &mountPoint, const QString &directory,
                               const LogFn &log = {});

  /// SYSLINUX ищет конфиг под именем syslinux.cfg (isolinux.cfg — имя
  /// ISOLINUX, у SYSLINUX оно не читается). Дистрибутивы (Mint/Ubuntu и др.)
  /// кладут isolinux.cfg, поэтому при установке BIOS-загрузчика копируем его
  /// в syslinux.cfg в том же каталоге. Вызывать при СМОНТИРОВАННОМ разделе и
  /// после BootConfigPatcher, чтобы копия унаследовала правки метки/persistence.
  /// Существующий syslinux.cfg не перезаписывается.
  static Result ensureConfig(const QString &mountPoint, const QString &directory,
                             const LogFn &log = {});

  /// Загрузочный код MBR из поставки syslinux: mbr.bin для MBR-схемы и
  /// gptmbr.bin для GPT. Это цепной загрузчик — он передаёт управление
  /// загрузочному сектору активного раздела, а не читает isolinux.bin из
  /// ISO-раскладки (как isohdpfx из гибридного образа). Возвращает 440 байт
  /// для LBA0 или пустой массив, если syslinux недоступен.
  static QByteArray mbrBootstrap(bool gpt);

  /// Проверка каталога внутри ФС: ведущий «/», без «..» и управляющих символов
  static bool isSafeDirectory(const QString &directory);

  /// Нормализовать каталог: пустой и «/» → «/», иначе с ведущим «/» и без хвостового
  static QString normalizeDirectory(const QString &directory);
};

} // namespace lufsus
