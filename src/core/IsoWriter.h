//--- Запись ISO в режиме ISO: размонтирование, разметка, ФС, распаковка, ESP ---
#pragma once

#include "core/IsoExtractor.h"
#include "core/IsoImage.h"
#include "core/IsoLayout.h"
#include "core/Job.h"
#include "core/Progress.h"

#include <QString>
#include <functional>
#include <vector>

namespace lufus {

class IsoWriter {
public:
  /// Что делает оркестратор на каждом этапе: для журнала и прогресса
  struct Stage {
    int percent = 0;               ///< Общий процент 0–100
    QString message;
    /// Реальный этап (не выводится из процента): GUI берёт имя этапа отсюда
    WriteStage kind = WriteStage::Idle;
    /// Байтовый ход для этапов, где важна скорость/ETA (полное форматирование).
    /// 0 — неизвестно, тогда GUI считает прогресс по процентам.
    quint64 bytesDone = 0;
    quint64 bytesTotal = 0;
  };

  struct Result {
    bool ok = false;
    bool cancelled = false;
    QString error;
    IsoLayout layout;
    quint64 bytesWritten = 0;
    bool verified = false;             ///< Обратное чтение выполнено и пройдено
    quint64 bytesVerified = 0;
    QStringList log;
    QStringList warnings;
  };

  using ProgressFn = std::function<void(const Stage &stage)>;
  using CancelFn = std::function<bool()>;
  /// Живая трансляция строк журнала прямо во время записи (GUI показывает их
  /// сразу, не дожидаясь конца). result.log всё равно копит всё для итога.
  using LogFn = std::function<void(const QString &line)>;

  /// Полный цикл записи ISO: носитель очищается от разметки, получает разделы и содержимое
  static Result run(const WriteJob &job, const ProgressFn &progress = {}, const CancelFn &cancelled = {},
                    const LogFn &logLine = {});

  /// Режим «Non bootable»: разметка + один раздел на весь диск + ФС, без образа
  static Result runFormat(const WriteJob &job, const ProgressFn &progress = {}, const CancelFn &cancelled = {},
                          const LogFn &logLine = {});

  /// Перевод плана преобразований в форму, понятную распаковщику.
  ///
  /// Правки WIM (SYSTEM в boot.wim, Autounattend.xml внутри образа) сюда не
  /// попадают: их выполняет WindowsApplier уже на примонтированном разделе.
  static std::vector<IsoExtractor::Transform> extractorTransforms(const QList<TransformAction> &actions);

  /// Путь раздела по индексу: учитывает суффикс p для nvme и mmcblk
  static QString partitionPath(const QString &devicePath, int index, QString *error = nullptr);

  /// Записать подготовленные байты в произвольное смещение носителя (разметка, MBR)
  static bool writeAt(const QString &devicePath, quint64 offset, const QByteArray &data,
                      QString *error, quint64 expectedRdev = 0);

  /// Отменённая запись: размонтировать всё на носителе и обнулить первые и
  /// последние 1 МиБ, чтобы частично записанный образ не выглядел загрузочным.
  /// Строки хода — в log (уходят в GUI отдельными log-событиями).
  static bool cleanupCancelledWrite(const WriteJob &job, QStringList *log);

  /// Разметка по плану: основная таблица в начале носителя и резервная GPT в конце
  struct TableSet {
    QByteArray primary;
    QByteArray backup;        ///< Пусто для схемы MBR
    quint64 backupOffset = 0;
    bool isEmpty() const { return primary.isEmpty(); }
  };

  /// Сборка таблицы разделов по плану: MBR с активным разделом либо GPT с защитной MBR.
  /// syslinuxBios: Linux Live с Syslinux в BIOS — в LBA0 пишется цепной MBR
  /// syslinux (mbr.bin/gptmbr.bin), иначе гибридный MBR образа.
  static TableSet buildTables(const IsoLayout &layout, const QString &imagePath, QString *error,
                              bool syslinuxBios = false);

  /// Проверка задания до записи: образ есть, носитель не системный, места хватает
  static QString preflight(const WriteJob &job, const IsoImageInfo *isoInfo);
};

} // namespace lufus