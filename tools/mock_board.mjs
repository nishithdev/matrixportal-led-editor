// Stand-in for the board: serves web/index.html and speaks its WebSocket protocol, for testing without hardware.
// Usage: node tools/mock_board.mjs [httpPort] ; the page's ":81" is rewritten to httpPort+1.
import http from 'node:http';
import { readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
const port = +(process.argv[2] || 8080), wsPort = port + 1;
const page = new URL('../web/index.html', import.meta.url);
const fb = Buffer.alloc(6144), clients = new Set(), log = [];
let bright = 40, saved = null, mute = false;

http.createServer((q, r) => {
  if (q.url === '/state') return r.end(JSON.stringify({ bright, saved: saved && saved.toString('hex') === fb.toString('hex'), clients: clients.size, log: log.slice(-20), lit: litPixels() }));
  if (q.url === '/drop') { for (const c of clients) c.destroy(); mute = true; return r.end('dropped'); }
  if (q.url === '/restore') { mute = false; return r.end('ok'); }
  if (q.url !== '/') { r.statusCode = 404; return r.end(); }
  r.setHeader('content-type', 'text/html; charset=utf-8');
  r.end(readFileSync(page, 'utf8').replace("':81/'", `':${wsPort}/'`));
}).listen(port, '127.0.0.1', () => console.log('http://localhost:' + port));

function litPixels() {
  const out = {};
  for (let i = 0; i < 2048; i++) { const h = fb.toString('hex', i * 3, i * 3 + 3); if (h !== '000000') out[`${i % 64},${i / 64 | 0}`] = h; }
  return out;
}
function send(sock, data) {
  const n = data.length;
  const head = n < 126 ? Buffer.from([0x82, n]) : Buffer.from([0x82, 126, n >> 8, n & 255]);
  sock.write(Buffer.concat([head, data]));
}
function handle(sock, d) {
  log.push([d[0], d.length]);
  if (d[0] === 1) for (let p = 1; p < d.length; p += 5) d.copy(fb, (d[p + 1] * 64 + d[p]) * 3, p + 2, p + 5);
  else if (d[0] === 2) d.copy(fb, 0, 1);
  else if (d[0] === 3) bright = d[1];
  else if (d[0] === 4) { saved = Buffer.from(fb); return send(sock, Buffer.from([5, 1])); }
  for (const c of clients) if (c !== sock) send(c, d);
}
const wss = http.createServer();
wss.on('upgrade', (q, sock) => {
  if (mute) return sock.destroy();
  const key = createHash('sha1').update(q.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  sock.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${key}\r\n\r\n`);
  clients.add(sock);
  sock.on('close', () => clients.delete(sock));
  sock.on('error', () => {});
  send(sock, Buffer.from([7, 0]));
  send(sock, Buffer.from([3, bright]));
  send(sock, Buffer.concat([Buffer.from([2]), fb]));
  let buf = Buffer.alloc(0);
  sock.on('data', chunk => {
    buf = Buffer.concat([buf, chunk]);
    while (buf.length >= 2) {
      let n = buf[1] & 127, o = 2;
      if (n === 126) { if (buf.length < 4) return; n = buf.readUInt16BE(2); o = 4; }
      if (buf.length < o + 4 + n) return;
      const mask = buf.subarray(o, o + 4), body = Buffer.from(buf.subarray(o + 4, o + 4 + n));
      for (let i = 0; i < n; i++) body[i] ^= mask[i & 3];
      const op = buf[0] & 15;
      buf = buf.subarray(o + 4 + n);
      if (op === 8) return sock.end();
      if (op === 2) handle(sock, body);
    }
  });
});
wss.listen(wsPort, '127.0.0.1');
setInterval(() => { for (const c of clients) send(c, Buffer.from([6])); }, 3000);
