#!/usr/bin/env python3
"""Convert an ESP32-S3 app .bin into a .uf2 for the board's MATRXS3BOOT drive.
Usage: make_uf2.py app.bin out.uf2"""
import struct, sys

data = open(sys.argv[1], "rb").read()
assert data[0] == 0xE9 and len(data) <= 0x200000, "not an app image, or larger than the 2 MB app slot"
count = (len(data) + 255) // 256
with open(sys.argv[2], "wb") as out:
    for i in range(count):
        part = data[i * 256:(i + 1) * 256].ljust(256, b"\0")
        head = struct.pack("<8I", 0x0A324655, 0x9E5D5157, 0x2000, i * 256, 256, i, count, 0xC47E5767)
        out.write(head + part.ljust(476, b"\0") + struct.pack("<I", 0x0AB16F30))
print(f"{sys.argv[2]}: {count} blocks")
