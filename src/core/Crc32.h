//--- CRC32 (IEEE 802.3) для заголовков GPT и проверки целостности ---
#pragma once

#include <QByteArray>

namespace lufsus {

/// CRC32 как в спецификации UEFI: полином 0xEDB88320, отражение байтов
quint32 crc32(const char *data, qsizetype length, quint32 seed = 0);

inline quint32 crc32(const QByteArray &data, quint32 seed = 0)
{
  return crc32(data.constData(), data.size(), seed);
}

/// CRC32 с предварительным обнулением байтов: так считается CRC самого заголовка
quint32 crc32WithZeroedField(const QByteArray &data, int offset, int length);

} // namespace lufsus