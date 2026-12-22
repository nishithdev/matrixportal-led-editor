# WebSocket protocol

Use this to draw on the panel from your own program instead of the web page.

Connect to `ws://ledmatrix.local:81/` or the board's IP address on port 81. Every message is binary, and its first byte is the type. There is no authentication. The board accepts up to five connections.

| Type | Name | Payload | Direction |
| --- | --- | --- | --- |
| `0x01` | Pixels | `x, y, r, g, b`, repeated | both |
| `0x02` | Full frame | 6144 bytes: 2048 RGB pixels, row by row from the top left | both |
| `0x03` | Brightness | 1 byte, 0 to 255 | both |
| `0x04` | Save | none | to the board |
| `0x05` | Save result | 1 byte: 1 saved, 0 failed | from the board |
| `0x06` | Heartbeat | none, every 3 seconds | from the board |
| `0x07` | Mode | 1 byte: 1 hotspot, 0 Wi-Fi | from the board |

- `x` is 0 to 63 from the left. `y` is 0 to 31 from the top. Pixels outside the panel are ignored.
- One pixels message can cover the whole panel (10,241 bytes). Messages with an incomplete pixel are ignored.
- On connecting, the board sends mode, brightness and the current full frame.
- The board passes pixels, frames and brightness on to every other client, not back to the sender.
- Save stores the current drawing and brightness in flash memory. Flash wears out, so don't save on every frame.

## Example

A red pixel in the top left corner and a blue one in the bottom right, with Node.js 22 or later:

```js
const ws = new WebSocket('ws://ledmatrix.local:81/');
ws.onopen = () => {
  ws.send(new Uint8Array([0x01, 0, 0, 255, 0, 0, 63, 31, 0, 0, 255]));
  setTimeout(() => ws.close(), 200);
};
```

A page served over HTTPS can't connect to the board, because browsers block unencrypted WebSockets from secure pages.
