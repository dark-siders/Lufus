//--- Описание задания на запись: всё, что передаётся в привилегированный процесс ---
#pragma once

#include "core/Types.h"
#include "core/windows/WindowsCustomizer.h"

#include <QList>
#include <QString>

namespace lufus {

struct WriteJob {
  WriteMode mode = WriteMode::Iso;
  QString imagePath;                    ///< Путь к ISO/IMG-файлу
  QString devicePath;                   ///< /dev/sdb
  QString deviceModel;                  ///< Модель носителя — только для журнала
  quint64 imageSize = 0;                ///< Размер образа в байтах

  PartitionScheme scheme = PartitionScheme::Mbr;
  TargetSystem target = TargetSystem::Bios;
  FileSystemKind fileSystem = FileSystemKind::Fat32;
  quint32 clusterSize = 4096;           ///< В байтах
  QString volumeLabel;

  /// Образ является Windows-носителем (install.wim/esd + boot.wim). Влияет на
  /// разметку UEFI: Boot Manager ищет sources\boot.wim на том же томе, что
  /// bootmgr/BCD, поэтому Windows-IMG раскладывается в один FAT32-раздел
  /// (как Rufus), а не в ESP + контент-раздел.
  bool isWindows = false;

  /// install.wim/esd у Windows-образа больше предела FAT32 (4 ГиБ). В этом
  /// случае вместо единого FAT32-тома используется больший NTFS-раздел, а
  /// прошивке UEFI помогает загрузчик UEFI:NTFS с отдельного маленького FAT
  /// (схема Rufus). Для образов, помещающихся в FAT32, — false.
  bool windowsInstallExceeds4GiB = false;

  bool verifyAfterWrite = true;         ///< Обратное чтение после записи
  bool formatOnWrite = true;            ///< Переформатировать носитель перед записью

  /// Полное форматирование: перед mkfs область раздела затирается нулями,
  /// поэтому прежние данные не восстановить, а новые секторы не «протекают».
  /// Быстрое (false) — только mkfs. Только ISO и Non bootable: в DD раздела нет.
  bool fullFormat = false;

  /// Логический размер сектора носителя (advanced format): 512 у 512e/512n,
  /// 4096 у 4Kn. В этих единицах считается выравнивание и передаётся размер
  /// сектора в mkfs. 0 — считать 512. В JSON сериализуется, чтобы root-воркер
  /// строил разметку и ФС теми же единицами, что и GUI.
  quint32 sectorSize = 512;

  /// Расширенная метка тома (как Rufus): autorun.inf + иконка в корне
  /// контентного раздела. Только ISO и Non bootable (в DD корень — это байты
  /// образа, дописать файл нельзя). Пишется в воркере на смонтированном разделе.
  bool extendedLabel = false;

  /// Режим Erase: затирать случайными данными вместо нулей (seed не хранится —
  /// результат одноразовый и воспроизводимость не нужна)
  bool eraseRandom = false;

  /// План преобразований образа (Windows-модификации). Пустой список — обычная
  /// запись ISO без модификаций. Содержимое файлов едет в привилегированный
  /// процесс по stdin, поэтому в журнал задание целиком не попадает.
  QList<TransformAction> transforms;
  /// Оценка прироста содержимого от преобразований — резерв в разметке носителя
  quint64 transformReserveBytes = 0;

  /// Persistence для casper-образов (Ubuntu/Mint): файл `writable`
  /// (имя, которое ищет casper 20.04+/Mint 20+) с файловой системой ext4 в
  /// корне контентного раздела плюс токен `persistent` в командной строке
  /// ядра. Ноль — функция выключена.
  quint64 persistenceBytes = 0;

  /// Windows To Go: номер редакции Windows в WIM (нумерация с 1, как в
  /// `wimlib-imagex info`). 0 — редакция не выбрана, такое задание воркер
  /// не примет.
  int wimIndex = 0;

  /// Windows To Go: путь к уже извлечённому install.wim/install.esd. Пустая
  /// строка — воркер извлечёт образ сам. Непустое значение — абсолютный путь
  /// без «..» (проверяется при разборе задания).
  QString stagedWimPath;

  /// Windows To Go: опции первого запуска (ответный файл Sysprep\unattend.xml).
  /// Используются только в этом режиме: в ISO модификации едут через transforms,
  /// и в других режимах непустые опции — ошибка отправителя. Пароль живёт
  /// только в памяти и в задании (stdin для root-воркера), в QSettings не
  /// пишется.
  UnattendOptions unattendOptions;

  /// st_rdev носителя, вычисленный привилегированным воркером после
  /// ревалидации. Каждое открытие устройства сверяет свой st_rdev с этим
  /// значением: защита от подмены узла между ревалидацией и записью (TOCTOU).
  /// В JSON не сериализуется — выставляется только воркером. 0 — не проверять.
  quint64 deviceRdev = 0;

  QString toJson() const;
  /// Разбор задания в привилегированном процессе; пустая строка — ошибка
  static WriteJob fromJson(const QString &json, QString *error = nullptr);

  /// Белый список трансформов: пути только из разрешённых корней Windows-ISO,
  /// реестровые правки — только SYSTEM-hive boot.wim и ключ LabConfig.
  /// Вызывается из fromJson; false + сообщение в error — задание отклонено.
  bool validateTransforms(QString *error = nullptr) const;
};

} // namespace lufus