# SPDX-License-Identifier: MPL-2.0
"""Writes a session record into a dumped host flash image (1 MiB) with a valid fm1-base store header and CRC, so the
platform hands it to the app: what another firmware's leftovers, an older MORPHOGEN or a bit error the CRC missed
would look like. The app must refuse it or clamp every value, and start.

    forge_store.py IN.img OUT.img short|garbage|hostile|hostile2|hostile4|hostile5|hostile6
short:   another firmware's object at the same place (100 bytes)
garbage: the right length, random bytes
hostile: the right length, magic, version and checksum, every value at its extreme (0xFF / 0xFFFF)
hostile2: the same as an old session (version 2, 8 effect values a scene), which MORPHOGEN still loads
hostile4, hostile5, hostile6: the same as version 4 (36 effect values) 5 (48) and 6 (64, this one)"""
import random
import struct
import sys
import zlib

SECTOR_A = 0xFC000          # app.h APP_STORE_MAP: OBJ_SESSION's two sectors
ST_MAGIC = 0x30583058
PAYLOAD_OFF = 256
L_N = 31                    # app.c's layer values
SIZE2 = 4 + 2 + 2 + 4 + 4 + 8 + 8 * 32 * 2 + 8 * 4 * L_N + 8 * 128 + 8 * 8 + 4    # session_v2_t, app.c
SIZE = SIZE2 + 8 * 8                                                               # session_t: fx[8][16]
assert (SIZE2, SIZE) == (2620, 2684)


def fnv(b):
    h = 2166136261
    for x in b:
        h = ((h ^ x) * 16777619) & 0xFFFFFFFF
    return h


def payload(kind):
    rnd = random.Random(617)
    if kind == "short":
        return bytes(rnd.randrange(256) for _ in range(100))
    if kind == "garbage":
        return bytes(rnd.randrange(256) for _ in range(SIZE))
    version, size = {"hostile2": (2, SIZE2), "hostile4": (4, SIZE2 + 8 * 28),
                     "hostile5": (5, SIZE2 + 8 * 40), "hostile6": (6, SIZE2 + 8 * 56)}.get(kind, (3, SIZE))
    head = struct.pack("<IHH", 0x3146524D, version, size) + bytes([0xFF] * 8) + bytes([0xFF] * 8)
    body = head + b"\xff" * (size - len(head) - 4)
    assert len(body) == size - 4
    return body + struct.pack("<I", fnv(body))


def main(src, dst, kind):
    img = bytearray(open(src, "rb").read())
    assert len(img) == 1 << 20
    p = payload(kind)
    hdr = struct.pack("<IHHIII8x", ST_MAGIC, 0, 0, 0x7FFFFFF0, len(p), zlib.crc32(p))
    hdr += struct.pack("<I", zlib.crc32(hdr))
    for s in (SECTOR_A, SECTOR_A + 0x1000):
        img[s:s + 0x1000] = b"\xff" * 0x1000
    img[SECTOR_A:SECTOR_A + len(hdr)] = hdr
    img[SECTOR_A + PAYLOAD_OFF:SECTOR_A + PAYLOAD_OFF + len(p)] = p
    open(dst, "wb").write(img)


if __name__ == "__main__":
    main(*sys.argv[1:])
