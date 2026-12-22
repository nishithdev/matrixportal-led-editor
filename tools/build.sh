#!/bin/sh
# Embed the page, compile the firmware and fill docs/firmware for the web flasher.
# Set ARDUINO_CLI to use a different arduino-cli.
set -e
cd "$(dirname "$0")/.."
cli="${ARDUINO_CLI:-arduino-cli}"
fqbn=esp32:esp32:adafruit_matrixportal_esp32s3
python3 tools/build_page.py
"$cli" compile -b $fqbn --output-dir build LedMatrix
core=$("$cli" compile -b $fqbn --show-properties LedMatrix | sed -n 's/^runtime\.platform\.path=//p')
python3 tools/make_installer.py build "$core"
python3 tools/make_uf2.py build/LedMatrix.ino.bin docs/firmware/LedMatrix.uf2
