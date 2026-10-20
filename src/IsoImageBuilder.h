//--- Сборщик синтетических ISO9660 для тестов: PVD, каталоги, El Torito, гибридная MBR ---
//--- Только для тестов: в приложение этот файл не попадает ---
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

namespace lufus {

/// Минимальный, но корректный по структуре образ ISO9660 для проверок разбора
class IsoImageBuilder {
public:
  struct Options {
    QString volumeLabel = QStringLiteral("LUF");
    QString systemId = QStringLiteral("LINUX");
    QString publisher = QStringLiteral("LUF");
    QString applicationId = QStringLiteral("LUF BUILDER");
    quint32 volumeSpaceSectors = 4000;
    bool elTorito = false;               ///< Запись загрузки и каталог загрузки
    bool hybrid = false;                 ///< MBR с кодом загрузчика в начале образа
    QStringList files;                   ///< Пути файлов внутри образа: «efi/BOOT/BOOTX64.EFI»
    quint32 fileContentSize = 2048;
    /// Точное содержимое отдельных файлов по пути внутри образа («ei.cfg»).
    /// Не указанные файлы получают fileContentSize байт заполнителя.
    QHash<QString, QByteArray> fileContents;
    /// Жёсткие ссылки внутри образа: новый путь → путь-цель, на который он
    /// ссылается (как в Debian Live: live/initrd.img-<ver> → live/initrd.img).
    /// Оба каталога получают записи с одним экстентом — так их видит libarchive.
    QHash<QString, QString> hardlinks;
    quint8 elToritoPlatform = 0xEF;      ///< 0xEF — x86-64 EFI, 0x00 — без загрузки
  };

  /// Записать образ на диск; каталоги создаются по путям переданных файлов
  static bool write(const QString &path, const Options &options);

  /// Собрать образ в памяти
  static QByteArray build(const Options &options);
};

} // namespace lufus