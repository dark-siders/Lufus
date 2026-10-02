//--- Проверка носителя на битые блоки: параллельное чтение и карта блоков ---
#pragma once

#include <QString>
#include <QVector>
#include <functional>

namespace lufsus {

//--- Чтение носителя блок за блоком; разрушающий режим перезаписывает блок и читает обратно ---
class BlockChecker {
public:
  struct Options {
    QString devicePath;
    quint64 blockSize = 1ull << 20;      ///< Размер проверяемого блока
    quint64 deviceSize = 0;              ///< 0 — определить по устройству
    int threads = 4;                     ///< Сколько блоков читать одновременно
    bool destructive = false;            ///< Перезапись блоков: находим настоящие bad blocks
    int columns = 32;                    ///< Сетка карты
    int rows = 16;
    int maxReportedBlocks = 32;          ///< Сколько смещений показать в отчёте
  };

  struct Result {
    quint64 blockSize = 0;
    quint64 deviceSize = 0;
    quint64 blocksTotal = 0;
    quint64 blocksChecked = 0;
    quint64 blocksBad = 0;
    quint64 bytesPerSecond = 0;
    QVector<quint64> badBlocks;          ///< Смещения битых блоков
    QVector<bool> cellBad;               ///< Карта для интерфейса: columns * rows
    int columns = 32;
    int rows = 16;
    bool cancelled = false;
    bool destructive = false;
    QString error;
  };

  using ProgressFn = std::function<void(quint64 checked, quint64 total, quint64 bad)>;
  using CancelFn = std::function<bool()>;

  static Result run(const Options &options,
                    const ProgressFn &progress = {},
                    const CancelFn &cancelled = {});

  /// Раскладка блоков по ячейкам карты: блок index попадает в ячейку index * cells / blocks
  static int cellForBlock(quint64 blockIndex, quint64 blocksTotal, int cells);

private:
  static quint64 detectDeviceSize(const QString &devicePath);
};

} // namespace lufsus
