# MatrixPortal LED editor

Control every LED on a 64x32 HUB75 RGB panel from a web page. The page is served by the board itself, an Adafruit MatrixPortal S3.

**[Open the installer](https://nishithdev.github.io/matrixportal-led-editor/)** in Chrome or Edge to flash a board over USB and connect it to Wi-Fi. Nothing else needs installing.

## Using it

Open the address shown on the panel, or `http://ledmatrix.local`, on the same Wi-Fi network. Changes appear on the panel as you draw.

- **Tools:** paint, erase, fill, pick a colour, undo, redo, clear, brightness and zoom.
- **Keyboard:** arrow keys move, space uses the tool. `B`, `E`, `F`, `I` and `M` choose a tool.
- **Save to panel** keeps the drawing and brightness for the next power-up.
- **UP button** shows the address for 8 seconds.
- **DOWN button**, held while the board starts, forgets the Wi-Fi network.

Without a saved network, the board starts a hotspot named `LED-Matrix` with the password `ledmatrix`. Open `http://192.168.77.1` to draw or `http://192.168.77.1/wifi` to enter Wi-Fi details. The board only supports 2.4 GHz.

There is no login. Anyone on the same network can draw on the panel.

Power the panel from a 5 V supply that suits it. Full white at high brightness can draw several amps.

## If the panel is blank or garbled

Send these commands to the board's USB serial port at 115200 baud, each followed by a newline:

| Command | Effect |
| --- | --- |
| `i` | Print status |
| `t` | Run the test pattern: corners, red, green, blue, then a moving row |
| `d0` to `d5` | Set the driver chip: SHIFTREG, FM6124, FM6126A, ICN2038S, MBI5124, DP3246 |
| `c0`, `c1` | Set the clock phase |
| `s` | Scan for Wi-Fi networks |
| `u` | Restart into the `MATRXS3BOOT` update drive |

For example: `python3 tools/serial_cmd.py /dev/cu.usbmodem101 't\n' 25`

## Building

Needs `arduino-cli` with the [Arduino-ESP32](https://github.com/espressif/arduino-esp32) core 3.3.13 and these libraries:

```bash
arduino-cli lib install "ESP32 HUB75 LED MATRIX PANEL DMA Display@3.1.3" "WebSockets@2.7.2" "Adafruit GFX Library@2.0.1" "Adafruit BusIO@1.17.4"
```

Then:

```bash
tools/build.sh
```

This embeds `web/index.html` in the firmware, compiles it and fills `docs/firmware`, which the web flasher installs from.

To work on the editor without a board, run `node tools/mock_board.mjs` and open `http://localhost:8080`.

## Layout

- `LedMatrix/`: firmware. The WebSocket protocol is described at the top of `LedMatrix.ino`.
- `web/index.html`: the LED editor
- `docs/`: the web flasher and Wi-Fi setup, published with GitHub Pages. It uses Espressif's [esptool-js](https://github.com/espressif/esptool-js) (Apache 2.0).
- `tools/`: build and test scripts
