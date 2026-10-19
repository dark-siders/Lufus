#!/usr/bin/env python3
"""Генерация src/resources/autorun/autorun.ico из packaging/icons/lufus_applogo.png.

Без внешних зависимостей (только стандартная библиотека): PNG декодируется вручную,
иконка собирается как ICO с двумя записями — 48x48 BMP (32bpp BGRA + AND-маска)
и 256x256 PNG. Первой пользуется Проводник для маленьких значков, вторая — для
крупных. Запуск из любого каталога:

    python3 scripts/gen-autorun-ico.py
"""
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "packaging", "icons", "lufus_applogo.png")
DST = os.path.join(ROOT, "src", "resources", "autorun", "autorun.ico")


def decode_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    pos, idat, ihdr = 8, b"", None
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + length]
        if ctype == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", payload)
        elif ctype == b"IDAT":
            idat += payload
        pos += 12 + length
    w, h, depth, color, comp, filt, interlace = ihdr
    assert depth == 8 and color in (2, 6) and interlace == 0, ihdr
    channels = 4 if color == 6 else 3
    raw = zlib.decompress(idat)
    stride = w * channels
    out = bytearray(w * h * 4)
    prev = bytearray(stride)
    p = 0
    for y in range(h):
        f = raw[p]; p += 1
        line = bytearray(raw[p:p + stride]); p += stride
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = prev[i]
            c = prev[i - channels] if i >= channels else 0
            x = line[i]
            if f == 1:
                x = (x + a) & 0xFF
            elif f == 2:
                x = (x + b) & 0xFF
            elif f == 3:
                x = (x + (a + b) // 2) & 0xFF
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                x = (x + pr) & 0xFF
            line[i] = x
        prev = line
        for x in range(w):
            s = x * channels
            d = (y * w + x) * 4
            out[d] = line[s]
            out[d + 1] = line[s + 1]
            out[d + 2] = line[s + 2]
            out[d + 3] = line[s + 3] if channels == 4 else 255
    return w, h, bytes(out)


def downscale(w, h, px, size):
    """Box-фильтр с произвольным коэффициентом: среднее по покрытым пикселям."""
    out = bytearray(size * size * 4)
    for y in range(size):
        y0, y1 = y * h // size, max(y * h // size + 1, (y + 1) * h // size)
        for x in range(size):
            x0, x1 = x * w // size, max(x * w // size + 1, (x + 1) * w // size)
            r = g = b = a = n = 0
            for sy in range(y0, y1):
                row = sy * w * 4
                for sx in range(x0, x1):
                    o = row + sx * 4
                    r += px[o]; g += px[o + 1]; b += px[o + 2]; a += px[o + 3]
                    n += 1
            o = (y * size + x) * 4
            out[o] = r // n; out[o + 1] = g // n; out[o + 2] = b // n; out[o + 3] = a // n
    return bytes(out)


def bmp_entry(size, rgba):
    """DIB (BITMAPINFOHEADER + BGRA строки снизу вверх + AND-маска)."""
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    body = bytearray()
    for y in range(size - 1, -1, -1):
        for x in range(size):
            o = (y * size + x) * 4
            r, g, b, a = rgba[o], rgba[o + 1], rgba[o + 2], rgba[o + 3]
            body += bytes((b, g, r, a))
    mask_row = ((size + 31) // 32) * 4
    body += b"\x00" * (mask_row * size)
    return header + bytes(body)


def png_entry(size, rgba):
    raw = bytearray()
    for y in range(size):
        raw.append(0)
        raw += rgba[y * size * 4:(y + 1) * size * 4]

    def chunk(ctype, payload):
        return (struct.pack(">I", len(payload)) + ctype + payload
                + struct.pack(">I", zlib.crc32(ctype + payload) & 0xFFFFFFFF))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + chunk(b"IEND", b""))


def main():
    if not os.path.exists(SRC):
        print(f"source not found: {SRC}", file=sys.stderr)
        return 1
    w, h, px = decode_png(SRC)
    assert w == h and w % 256 == 0, (w, h)
    entries = [(48, bmp_entry(48, downscale(w, h, px, 48))),
               (256, png_entry(256, downscale(w, h, px, 256)))]
    offset = 6 + 16 * len(entries)
    out = struct.pack("<HHH", 0, 1, len(entries))
    blobs = b""
    for size, blob in entries:
        dim = 0 if size >= 256 else size
        out += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
        blobs += blob
    os.makedirs(os.path.dirname(DST), exist_ok=True)
    with open(DST, "wb") as fh:
        fh.write(out + blobs)
    print(f"wrote {DST}: {len(out + blobs)} bytes, entries: 48(bmp), 256(png)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
