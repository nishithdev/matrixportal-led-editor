#!/usr/bin/env python3
"""Copy the compiled firmware into docs/firmware with a manifest for the web flasher.
Usage: make_installer.py BUILD_DIR CORE_DIR   (CORE_DIR is the installed esp32 core)"""
import hashlib, json, sys
from pathlib import Path

build, core = Path(sys.argv[1]), Path(sys.argv[2])
out = Path(__file__).resolve().parent.parent / "docs/firmware"
out.mkdir(parents=True, exist_ok=True)
# "base" files are only written when the board does not already have this flash layout.
files = [
    ("bootloader.bin", build / "LedMatrix.ino.bootloader.bin", 0x0, True),
    ("partitions.bin", build / "LedMatrix.ino.partitions.bin", 0x8000, True),
    ("boot_app0.bin", core / "tools/partitions/boot_app0.bin", 0xE000, False),
    ("app.bin", build / "LedMatrix.ino.bin", 0x10000, False),
    ("tinyuf2.bin", core / "variants/adafruit_matrixportal_esp32s3/tinyuf2.bin", 0x410000, True),
]
manifest = []
for name, src, address, base in files:
    data = src.read_bytes()
    data += b"\xff" * (-len(data) % 4)
    (out / name).write_bytes(data)
    manifest.append({"name": name, "address": address, "size": len(data), "base": base,
                     "md5": hashlib.md5(data).hexdigest()})
(out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
print("docs/firmware:", ", ".join(f"{m['name']} {m['size']}" for m in manifest))
