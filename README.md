# MatrixPortal LED editor

Control every LED on a 64x32 HUB75 RGB matrix panel from a web browser. This is open-source firmware for the [Adafruit MatrixPortal S3](https://www.adafruit.com/product/5778) (ESP32-S3). The board serves a pixel editor over your own Wi-Fi, so there is no app, account or cloud service.

**[Flash a board from your browser](https://nishithdev.github.io/matrixportal-led-editor/)** · [Protocol](PROTOCOL.md) · [Troubleshooting](#troubleshooting) · [Build from source](#build-from-source)

![The LED editor in a browser: a 64 by 32 grid of round LEDs showing a heart and the word LED, with paint, erase, fill, pick, zoom, colour and brightness controls](docs/editor.png)

## Features

- Paint, erase, fill, pick a colour, undo and redo on a 64x32 grid. Changes appear on the panel as you draw.
- Works on phones and computers, with zoom and keyboard control.
- Several people can draw at once.
- Saves the drawing and brightness for the next power-up.
- Installs from Chrome or Edge over USB, with no Arduino setup.
- Can be driven by your own programs over a [simple WebSocket protocol](PROTOCOL.md).

## What you need

| Part | Notes |
| --- | --- |
| Adafruit MatrixPortal S3 | The firmware is built for this board only |
| 64x32 HUB75 RGB panel, 1/16 scan | Developed with a 4 mm pitch panel marked `P4 64X32 2121` |
| 5 V power supply for the panel | Check its amp rating. Full white at high brightness can draw several amps |
| USB-C data cable | For installing |
| 2.4 GHz Wi-Fi | The board can't join 5 GHz networks |

Connect the board to the panel's **input** connector.

## Install

1. Open the [web flasher](https://nishithdev.github.io/matrixportal-led-editor/) in Chrome or Edge on a computer.
2. Hold **BOOT**, press and release **RESET**, then release **BOOT**.
3. Click **Install** and pick the ESP32 device.
4. On the same page, choose the board again and enter your Wi-Fi details. They go to the board over USB.

This replaces the program on the board, so back up any files you want to keep.

**If the browser install stalls or you use another browser:** download [LedMatrix.uf2](https://nishithdev.github.io/matrixportal-led-editor/firmware/LedMatrix.uf2), press **RESET** twice about half a second apart, and copy the file onto the `MATRXS3BOOT` drive that appears.

## Use

Open the address shown on the panel, or `http://ledmatrix.local`, on any device on the same Wi-Fi.

- **Keyboard:** arrow keys move and space uses the tool. `B` paint, `E` erase, `F` fill, `I` pick, `M` move.
- **Save to panel** keeps the drawing and brightness for the next power-up.
- **UP button** shows the address for 8 seconds.
- **DOWN button**, held while the board starts, forgets the Wi-Fi network.

Without a saved network, the board starts a hotspot named `LED-Matrix` with the password `ledmatrix`. Join it, then open `http://192.168.77.1` to draw or `http://192.168.77.1/wifi` to enter Wi-Fi details.

**Security:** there is no login. Anyone on the same network can draw on the panel, and the hotspot password is public. Don't expose the board to the internet.

## Troubleshooting

| Problem | Try |
| --- | --- |
| No device in the flasher's list | Repeat the BOOT and RESET step. Use a data cable, not a charge-only one |
| Page doesn't open | Use the IP address on the panel instead of `ledmatrix.local`. Check that both devices are on the same network and that it isn't a guest network |
| Board can't join Wi-Fi | Use a 2.4 GHz network and check the password |
| Panel is blank | Check the panel's 5 V supply and that the ribbon is in the input connector. Then try the driver chip commands below |
| Garbled, shifted or doubled image | Try the driver chip and clock phase commands below. Panels that are not 1/16 scan are not supported |

Send these commands to the board's USB serial port at 115200 baud, each followed by a newline:

| Command | Effect |
| --- | --- |
| `i` | Print status, including the IP address |
| `t` | Run the test pattern: corners, red, green, blue, then a moving row |
| `d0` to `d5` | Set the driver chip: SHIFTREG (default), FM6124, FM6126A, ICN2038S, MBI5124, DP3246 |
| `c0`, `c1` | Set the clock phase |
| `s` | Scan for Wi-Fi networks |
| `u` | Restart into the `MATRXS3BOOT` update drive |

On macOS or Linux, for example:

```bash
python3 tools/serial_cmd.py /dev/cu.usbmodem101 't\n' 25
```

## FAQ

**Does it work with other ESP32 boards?** Not as it is. The pins and flash layout are for the MatrixPortal S3. To port it, change the pin list in `LedMatrix.ino` and the board in `tools/build.sh`.

**Can I use a 64x64 panel or chain several panels?** Not yet. The size is fixed at 64x32 in the firmware and the web page.

**Does it need the internet?** No. After installing, it only needs your local Wi-Fi or its own hotspot.

**How do I go back to CircuitPython?** Press **RESET** twice and copy the [CircuitPython UF2 for the MatrixPortal S3](https://circuitpython.org/board/adafruit_matrixportal_s3/) onto the `MATRXS3BOOT` drive.

**Can it show text, animations or images?** Not built in. You can send them from your own program using the [WebSocket protocol](PROTOCOL.md).

## Build from source

You need Python 3 and `arduino-cli` with the [Arduino-ESP32](https://github.com/espressif/arduino-esp32) core 3.3.13. Add its [package index](https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json) to `arduino-cli`, then:

```bash
arduino-cli core install esp32:esp32@3.3.13
```

```bash
arduino-cli lib install "ESP32 HUB75 LED MATRIX PANEL DMA Display@3.1.3" "WebSockets@2.7.2" "Adafruit GFX Library@2.0.1" "Adafruit BusIO@1.17.4"
```

```bash
tools/build.sh
```

The build embeds `web/index.html` in the firmware, compiles it and fills `docs/firmware`, which the web flasher installs from.

To work on the editor without a board, run `node tools/mock_board.mjs` and open `http://localhost:8080`.

| Path | Contents |
| --- | --- |
| `LedMatrix/` | Firmware |
| `web/index.html` | LED editor served by the board |
| `docs/` | Web flasher and Wi-Fi setup, published with GitHub Pages |
| `tools/` | Build, test and serial scripts |

Bug reports and pull requests are welcome. For panel problems, include the panel's markings, the output of the `i` command and what the test pattern shows.

## License

[MIT](LICENSE). The compiled firmware and web flasher include other open-source components, some under the LGPL and Apache licenses. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
