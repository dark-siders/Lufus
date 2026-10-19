//--- Обратное чтение после записи: сверка записанных регионов и сигнатур ФС ---
#pragma once

#include "core/Types.h"

#include <QByteArray>
#include <QString>
#include <QVector>

#include <functional>

namespace lufsus {

//--- В ISO-режиме побайтовая сверка всего образа невозможна: содержимое
//    распаковывается на ФС. Поэтому проверяем то, что писали сами (таблицы
//    разделов, готовые образы разделов) и то, что разделы получили валидную
//    ФС. Это ловит сбои записи, обрезанные буферы и неудачный mkfs. ---
class WriteVerifier {
public:
  struct Region {
    quint64 offset = 0;                ///< Смещение на носителе, байты
    QByteArray data;                   ///< Ожидаемое содержимое
    QString label;                     ///< Для сообщения об ошибке
  };

  struct FilesystemProbe {
    quint64 offset = 0;                ///< Начало раздела
    FileSystemKind kind = FileSystemKind::Fat32;
    QString label;
  };

  struct Result {
    bool ok = false;
    bool cancelled = false;
    bool mismatch = false;             ///< Прочитанное не совпало с ожидаемым
    quint64 bytesVerified = 0;
    QString error;
  };

  using ProgressFn = std::function<void(quint64 done, quint64 total)>;
  using CancelFn = std::function<bool()>;

  static Result verify(const QString &devicePath, const QVector<Region> &regions,
                       const QVector<FilesystemProbe> &probes = {},
                       const ProgressFn &progress = {}, const CancelFn &cancelled = {},
                       quint64 expectedRdev = 0);

  /// Совпадает ли первый сектор раздела с сигнатурой заданной ФС
  static bool matchesFilesystemSignature(const QByteArray &sector, FileSystemKind kind);

private:
  static constexpr int kProbeBytes = 2048;   ///< ext4-магия лежит на смещении 0x438
};

} // namespace lufsus
