# Third-party notices

The code in this repository is under the [MIT License](LICENSE). The compiled firmware in `docs/firmware` and the script in `docs/vendor` include work by others, under their own licenses. Full texts of the main licenses are in [docs/firmware/LICENSES.txt](docs/firmware/LICENSES.txt).

| Component | Version | License | Used in |
| --- | --- | --- | --- |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) | 3.3.13 | LGPL-2.1-or-later | firmware |
| [WebSockets](https://github.com/Links2004/arduinoWebSockets) by Markus Sattler | 2.7.2 | LGPL-2.1 | firmware |
| [ESP32 HUB75 LED Matrix Panel DMA Display](https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA) | 3.1.3 | MIT | firmware |
| [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library) | 2.0.1 | BSD | firmware |
| TomThumb font, part of Adafruit GFX | | BSD-3-Clause | firmware |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | 1.17.4 | MIT | firmware |
| [ESP-IDF](https://github.com/espressif/esp-idf) | as shipped with Arduino-ESP32 | Apache-2.0, with components under other licenses | firmware, bootloader |
| [TinyUF2](https://github.com/adafruit/tinyuf2) | as shipped with Arduino-ESP32 | MIT | `tinyuf2.bin`, bootloader |
| [esptool-js](https://github.com/espressif/esptool-js) | 0.7.1 | Apache-2.0 | web flasher |
| [pako](https://github.com/nodeca/pako) and atob-lite, bundled in esptool-js | | MIT and Zlib; MIT | web flasher |

To use the firmware with a modified version of an LGPL library, change the library and rebuild with `tools/build.sh`. The complete source of this project is in this repository.
