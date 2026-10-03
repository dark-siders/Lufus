#include "core/Crc32.h"

#include <cstring>

namespace lufsus {

namespace {

/// Таблица строится один раз: 256 значений для отражённого полинома
const quint32 *crcTable()
{
  static quint32 table[256];
  static bool ready = false;
  if (!ready) {
    for (quint32 i = 0; i < 256; ++i) {
      quint32 value = i;
      for (int bit = 0; bit < 8; ++bit) {
        value = (value & 1u) ? (0xEDB88320u ^ (value >> 1)) : (value >> 1);
      }
      table[i] = value;
    }
    ready = true;
  }
  return table;
}

} // namespace

quint32 crc32(const char *data, qsizetype length, quint32 seed)
{
  const quint32 *table = crcTable();
  quint32 crc = ~seed;
  for (qsizetype i = 0; i < length; ++i) {
    crc = table[(crc ^ quint8(data[i])) & 0xFFu] ^ (crc >> 8);
  }
  return ~crc;
}

quint32 crc32WithZeroedField(const QByteArray &data, int offset, int length)
{
  QByteArray copy = data;
  if (offset >= 0 && length > 0 && offset + length <= copy.size()) {
    std::memset(copy.data() + offset, 0, size_t(length));
  }
  return crc32(copy);
}

} // namespace lufsus