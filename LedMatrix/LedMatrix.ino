// Per-LED web control for a 64x32 HUB75 panel on an Adafruit MatrixPortal S3.
//
// HTTP on port 80 serves the editor; a WebSocket on port 81 carries drawing.
// Everything runs from loop(), so the frame buffer needs no locking.
//
// WebSocket messages (binary, first byte is the type):
//   0x01 pixels      x,y,r,g,b repeated      both directions
//   0x02 full frame  6144 RGB bytes          both directions
//   0x03 brightness  0-255                   both directions
//   0x04 save        (empty)                 browser -> board
//   0x05 save result 1 = ok, 0 = failed      board -> browser
//   0x06 heartbeat   (empty)                 board -> browser
//   0x07 mode        1 = hotspot, 0 = Wi-Fi  board -> browser
//
// USB serial commands (115200, newline-terminated):
//   i        print status
//   t        run the test pattern
//   d<0-5>   select the panel driver chip and restart
//   c<0|1>   select the clock phase and restart
//   s        scan for Wi-Fi networks
//   w<name>TAB<password>   save Wi-Fi details and join now
//   u        restart into the MATRXS3BOOT update drive

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebSocketsServer.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <Fonts/TomThumb.h>
#include "page.h"

extern "C" void esp_reset_reason_set_hint(esp_reset_reason_t hint);

static const int W = 64, H = 32;
static const size_t FRAME_BYTES = W * H * 3;
static const size_t CHUNK = 768;
static const int CHUNKS = FRAME_BYTES / CHUNK;
static const uint8_t DEFAULT_BRIGHTNESS = 40;

static const int PIN_UP = 6, PIN_DOWN = 7;
static const char *AP_SSID = "LED-Matrix";
static const char *AP_PASS = "ledmatrix";
static const char *HOSTNAME = "ledmatrix";

enum MsgType : uint8_t {
  MSG_PIXELS = 1, MSG_FRAME, MSG_BRIGHTNESS, MSG_SAVE, MSG_SAVED, MSG_HEARTBEAT, MSG_MODE
};
enum View { VIEW_DRAWING, VIEW_SPLASH, VIEW_TEST };

MatrixPanel_I2S_DMA *panel = nullptr;
WebServer http(80);
WebSocketsServer ws(81);
DNSServer dns;
Preferences prefs;

uint8_t fb[FRAME_BYTES];
uint8_t brightness = DEFAULT_BRIGHTNESS;
uint8_t driverId = 0;
bool clkPhase = true;

String wifiSsid, wifiPass, networkOptions;
bool apMode = false;
uint32_t lastJoinTry = 0;
uint32_t restartAt = 0;

View view = VIEW_DRAWING;
uint32_t viewSince = 0;
uint32_t splashMs = 0;  // 0 = stay until somebody connects
int testStep = -1;

// ---------- Panel ----------

void setPanelPixel(int i) {
  panel->drawPixelRGB888(i % W, i / W, fb[i * 3], fb[i * 3 + 1], fb[i * 3 + 2]);
}

void showDrawing() {
  view = VIEW_DRAWING;
  panel->setBrightness8(brightness);
  for (int i = 0; i < W * H; i++) setPanelPixel(i);
}

void showSplash(const String &a, const String &b, const String &c, uint32_t ms) {
  view = VIEW_SPLASH;
  viewSince = millis();
  splashMs = ms;
  panel->setBrightness8(max<uint8_t>(brightness, 20));
  panel->clearScreen();
  panel->setTextWrap(false);
  panel->setFont(&TomThumb);
  const String *lines[] = {&a, &b, &c};
  const uint16_t colors[] = {panel->color565(255, 255, 255), panel->color565(0, 255, 255),
                             panel->color565(255, 200, 0)};
  for (int i = 0; i < 3; i++) {
    panel->setTextColor(colors[i]);
    panel->setCursor(1, 8 + i * 9);
    panel->print(*lines[i]);
  }
}

void showAddress(uint32_t ms) {
  if (apMode) showSplash(String("WiFi ") + AP_SSID, String("pw ") + AP_PASS, WiFi.softAPIP().toString(), ms);
  else showSplash("Open in browser", WiFi.localIP().toString(), "ledmatrix.local", ms);
}

void startTest() {
  view = VIEW_TEST;
  testStep = -1;
  viewSince = millis();
  panel->setBrightness8(DEFAULT_BRIGHTNESS);
}

void updateTest() {
  // Corners, red, green, blue, then a row sweep that exposes a wrong scan type.
  uint32_t t = millis() - viewSince;
  int step;
  if (t < 8000) step = 0;
  else if (t < 17000) step = 1 + (t - 8000) / 3000;
  else step = 4 + (t - 17000) / 200;
  if (step == testStep) return;
  testStep = step;
  if (step == 0) {
    Serial.println("test: corners TL=white TR=red BL=green BR=blue");
    panel->clearScreen();
    panel->fillRect(0, 0, 4, 4, panel->color565(255, 255, 255));
    panel->fillRect(W - 4, 0, 4, 4, panel->color565(255, 0, 0));
    panel->fillRect(0, H - 4, 4, 4, panel->color565(0, 255, 0));
    panel->fillRect(W - 4, H - 4, 4, 4, panel->color565(0, 0, 255));
  } else if (step <= 3) {
    static const char *names[] = {"red", "green", "blue"};
    Serial.printf("test: all %s\n", names[step - 1]);
    panel->fillScreenRGB888(step == 1 ? 255 : 0, step == 2 ? 255 : 0, step == 3 ? 255 : 0);
  } else if (step < 4 + H) {
    if (step == 4) Serial.println("test: one white row moving top to bottom");
    panel->clearScreen();
    panel->drawFastHLine(0, step - 4, W, panel->color565(255, 255, 255));
  } else {
    Serial.println("test: done");
    showDrawing();
  }
}

// ---------- Storage ----------

bool saveDrawing() {
  bool ok = true;
  char key[8];
  for (int i = 0; i < CHUNKS && ok; i++) {
    snprintf(key, sizeof key, "f%d", i);
    ok = prefs.putBytes(key, fb + i * CHUNK, CHUNK) == CHUNK;
  }
  return ok && prefs.putUChar("bright", brightness) == 1;
}

bool loadDrawing() {
  brightness = prefs.getUChar("bright", DEFAULT_BRIGHTNESS);
  char key[8];
  for (int i = 0; i < CHUNKS; i++) {
    snprintf(key, sizeof key, "f%d", i);
    if (!prefs.isKey(key) || prefs.getBytes(key, fb + i * CHUNK, CHUNK) != CHUNK) {
      memset(fb, 0, sizeof fb);
      return false;
    }
  }
  return true;
}

// ---------- WebSocket ----------

void sendState(uint8_t client) {
  static uint8_t msg[1 + FRAME_BYTES];
  msg[0] = MSG_FRAME;
  memcpy(msg + 1, fb, FRAME_BYTES);
  uint8_t mode[] = {MSG_MODE, apMode};
  uint8_t bright[] = {MSG_BRIGHTNESS, brightness};
  ws.sendBIN(client, mode, sizeof mode);
  ws.sendBIN(client, bright, sizeof bright);
  ws.sendBIN(client, msg, sizeof msg);
}

void relay(uint8_t from, uint8_t *data, size_t len) {
  for (uint8_t c = 0; c < WEBSOCKETS_SERVER_CLIENT_MAX; c++) {
    if (c != from && ws.clientIsConnected(c)) ws.sendBIN(c, data, len);
  }
}

void onMessage(uint8_t client, uint8_t *d, size_t len) {
  if (len < 1) return;
  switch (d[0]) {
    case MSG_PIXELS:
      if (len == 1 || (len - 1) % 5) return;
      if (view == VIEW_SPLASH) showDrawing();
      for (size_t p = 1; p < len; p += 5) {
        if (d[p] >= W || d[p + 1] >= H) continue;
        int i = d[p + 1] * W + d[p];
        memcpy(fb + i * 3, d + p + 2, 3);
        if (view == VIEW_DRAWING) setPanelPixel(i);
      }
      relay(client, d, len);
      break;
    case MSG_FRAME:
      if (len != 1 + FRAME_BYTES) return;
      memcpy(fb, d + 1, FRAME_BYTES);
      if (view != VIEW_TEST) showDrawing();
      relay(client, d, len);
      break;
    case MSG_BRIGHTNESS:
      if (len != 2) return;
      brightness = d[1];
      if (view == VIEW_SPLASH) showDrawing();
      else if (view == VIEW_DRAWING) panel->setBrightness8(brightness);
      relay(client, d, len);
      break;
    case MSG_SAVE: {
      uint8_t reply[] = {MSG_SAVED, saveDrawing()};
      ws.sendBIN(client, reply, sizeof reply);
      break;
    }
  }
}

void onWsEvent(uint8_t client, WStype_t type, uint8_t *data, size_t len) {
  if (type == WStype_CONNECTED) {
    if (view == VIEW_SPLASH) showDrawing();
    sendState(client);
  } else if (type == WStype_BIN) {
    onMessage(client, data, len);
  }
}

// ---------- HTTP ----------

String escapeHtml(const String &s) {
  String out;
  for (char c : s) {
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else out += c;
  }
  return out;
}

String simplePage(const String &body) {
  return String(F("<!doctype html><html lang=en><meta charset=utf-8>"
                  "<meta name=viewport content='width=device-width,initial-scale=1'>"
                  "<title>LED Matrix Wi-Fi</title><style>"
                  "body{font:16px/1.5 system-ui,sans-serif;background:#16181b;color:#e9eaec;"
                  "max-width:24rem;margin:0 auto;padding:2rem 1rem}h1{font-size:1.4rem}"
                  "label{display:block;margin:1rem 0 .25rem}a{color:#ffb84d}"
                  "input{font:inherit;width:100%;box-sizing:border-box;padding:.6rem;background:#0b0c0d;"
                  "color:inherit;border:1px solid #6b7078;border-radius:6px}"
                  "button{font:inherit;font-weight:600;margin-top:1.25rem;padding:.7rem 1.2rem;border:0;"
                  "border-radius:6px;background:#ffb84d;color:#1a1204}</style>")) + body;
}

void sendWifiForm() {
  String body = F("<h1>Connect the panel to Wi-Fi</h1>");
  if (wifiSsid.length()) {
    body += "<p>Could not join \"" + escapeHtml(wifiSsid) + "\". Check the password and try again.</p>";
  }
  body += F("<p>Use a 2.4 GHz network. This board can't join 5 GHz.</p>"
            "<form method=post action=/wifi><label for=s>Network name</label>"
            "<input id=s name=ssid maxlength=32 required list=nets autocapitalize=none autocorrect=off>"
            "<datalist id=nets>");
  body += networkOptions;
  body += F("</datalist><label for=p>Password</label>"
            "<input id=p name=pass type=password maxlength=63 autocomplete=off>"
            "<button>Save and connect</button></form>"
            "<p><a href='/'>Draw without Wi-Fi</a></p>");
  http.send(200, "text/html", simplePage(body));
}

void setupHttp() {
  http.on("/", HTTP_GET, [] {
    http.sendHeader("Content-Encoding", "gzip");
    http.sendHeader("Cache-Control", "no-cache");
    http.send_P(200, "text/html; charset=utf-8", (const char *)PAGE_GZ, PAGE_GZ_LEN);
  });
  // Wi-Fi details can only be changed from the board's own hotspot.
  http.on("/wifi", HTTP_GET, [] {
    if (apMode) return sendWifiForm();
    http.sendHeader("Location", "/");
    http.send(302);
  });
  http.on("/wifi", HTTP_POST, [] {
    if (!apMode) return http.send(403, "text/plain", "Only available from the LED-Matrix hotspot");
    String ssid = http.arg("ssid"), pass = http.arg("pass");
    if (!ssid.length() || ssid.length() > 32 || pass.length() > 63 || (pass.length() && pass.length() < 8)) {
      return http.send(400, "text/html",
                       simplePage(F("<h1>Check the details</h1><p>A Wi-Fi password has 8 to 63 characters. "
                                    "Leave it empty for an open network.</p><p><a href=/wifi>Go back</a></p>")));
    }
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    http.send(200, "text/html",
              simplePage(F("<h1>Saved</h1><p>The panel is restarting and will show its new address. "
                           "Join your normal Wi-Fi, then open that address or "
                           "<b>http://ledmatrix.local</b>.</p><p>If the LED-Matrix hotspot comes back, "
                           "the network name or password was wrong.</p>")));
    restartAt = millis() + 1500;
  });
  http.onNotFound([] {
    if (apMode) {  // sends phones' captive-portal checks to the setup form
      http.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/wifi");
      http.send(302);
    } else {
      http.send(404, "text/plain", "Not found");
    }
  });
  http.begin();
}

// ---------- Wi-Fi ----------

void onJoined() {
  apMode = false;
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);  // keeps drawing latency low
  MDNS.end();
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  showAddress(loadedDrawingExists() ? 12000 : 0);
  printStatus();
}

bool loadedDrawingExists() { return prefs.isKey("f0"); }

void startHotspot() {
  WiFi.disconnect();
  int n = WiFi.scanNetworks();
  networkOptions = "";
  for (int i = 0; i < n && i < 20; i++) {
    if (WiFi.SSID(i).length()) networkOptions += "<option value=\"" + escapeHtml(WiFi.SSID(i)) + "\">";
  }
  WiFi.scanDelete();
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_AP_STA);
  // Not the default 192.168.4.x, which some home routers also use.
  const IPAddress ip(192, 168, 77, 1);
  WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS);
  apMode = true;
  lastJoinTry = millis();
  dns.start(53, "*", WiFi.softAPIP());
  showAddress(0);
  printStatus();
}

void setupWifi() {
  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  if (wifiSsid.length()) {
    showSplash("Joining Wi-Fi", wifiSsid.substring(0, 15), "", 0);
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) delay(50);
    if (WiFi.status() == WL_CONNECTED) return onJoined();
    Serial.println(WiFi.status() == WL_NO_SSID_AVAIL ? "wifi: not found" : "wifi: failed");
  }
  startHotspot();
}

void joinFromSerial(char *details) {
  char *tab = strchr(details, '\t');
  if (!tab) return;
  *tab = 0;
  size_t ssidLen = strlen(details), passLen = strlen(tab + 1);
  if (!ssidLen || ssidLen > 32 || passLen > 63 || (passLen && passLen < 8)) {
    Serial.println("wifi: invalid");
    return;
  }
  wifiSsid = details;
  wifiPass = tab + 1;
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  Serial.println("wifi: joining");
  if (apMode) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    apMode = false;
  }
  WiFi.disconnect();
  setupWifi();
}

void scanToSerial() {
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).length()) Serial.printf("net: %d\t%s\n", (int)WiFi.RSSI(i), WiFi.SSID(i).c_str());
  }
  WiFi.scanDelete();
  Serial.println("scan: done");
}

// After a power cut the board can boot before the router, so keep retrying the
// saved network, but only while nobody is using the hotspot.
void updateHotspot() {
  dns.processNextRequest();
  if (!wifiSsid.length()) return;
  if (WiFi.status() == WL_CONNECTED) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    onJoined();
  } else if (millis() - lastJoinTry > 60000 && WiFi.softAPgetStationNum() == 0) {
    lastJoinTry = millis();
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  }
}

// ---------- Serial and buttons ----------

void printStatus() {
  Serial.printf("status: mode=%s ip=%s rssi=%d driver=%u clkphase=%d brightness=%u clients=%d heap=%u nvs_free=%u\n",
                apMode ? "hotspot" : (WiFi.status() == WL_CONNECTED ? "wifi" : "offline"),
                (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str(), apMode ? 0 : WiFi.RSSI(),
                driverId, clkPhase, brightness, ws.connectedClients(), ESP.getFreeHeap(), prefs.freeEntries());
}

void handleSerial() {
  static char line[112];
  static size_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (n < sizeof line - 1) line[n++] = c;
      continue;
    }
    line[n] = 0;
    if (!strcmp(line, "i")) printStatus();
    else if (!strcmp(line, "t")) startTest();
    else if (!strcmp(line, "s")) scanToSerial();
    else if (line[0] == 'w') joinFromSerial(line + 1);
    else if (!strcmp(line, "u")) {
      esp_reset_reason_set_hint((esp_reset_reason_t)0x11F2);  // TinyUF2's "stay in bootloader" request
      esp_restart();
    }
    else if (n == 2 && line[0] == 'd' && line[1] >= '0' && line[1] <= '5') {
      prefs.putUChar("driver", line[1] - '0');
      restartAt = millis() + 200;
    } else if (n == 2 && line[0] == 'c' && (line[1] == '0' || line[1] == '1')) {
      prefs.putBool("clkphase", line[1] == '1');
      restartAt = millis() + 200;
    }
    memset(line, 0, sizeof line);  // it may have held a password
    n = 0;
  }
}

// ---------- Main ----------

void setup() {
  Serial.begin(115200);
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  prefs.begin("ledmatrix");
  driverId = min<uint8_t>(prefs.getUChar("driver", 0), 5);
  clkPhase = prefs.getBool("clkphase", true);
  loadDrawing();

  static const HUB75_I2S_CFG::shift_driver drivers[] = {
      HUB75_I2S_CFG::SHIFTREG,  HUB75_I2S_CFG::FM6124,   HUB75_I2S_CFG::FM6126A,
      HUB75_I2S_CFG::ICN2038S, HUB75_I2S_CFG::MBI5124, HUB75_I2S_CFG::DP3246};
  // R1 G1 B1 R2 G2 B2 A B C D E LAT OE CLK; a 1/16-scan panel has no E line.
  HUB75_I2S_CFG::i2s_pins pins = {42, 41, 40, 38, 39, 37, 45, 36, 48, 35, -1, 47, 14, 2};
  HUB75_I2S_CFG cfg(W, H, 1, pins, drivers[driverId]);
  cfg.clkphase = clkPhase;
  panel = new MatrixPanel_I2S_DMA(cfg);
  if (!panel->begin()) {
    while (true) {
      Serial.println("error: panel DMA setup failed");
      delay(2000);
    }
  }
  panel->setBrightness8(brightness);
  panel->clearScreen();

  if (digitalRead(PIN_DOWN) == LOW) {
    delay(1000);
    if (digitalRead(PIN_DOWN) == LOW) {
      prefs.remove("ssid");
      prefs.remove("pass");
      showSplash("Wi-Fi forgotten", "", "", 0);
      delay(1500);
    }
  }
  if (prefs.isKey("ssid")) {
    wifiSsid = prefs.getString("ssid");
    wifiPass = prefs.getString("pass", "");
  }

  setupWifi();
  setupHttp();
  ws.begin();
  ws.onEvent(onWsEvent);
  ws.enableHeartbeat(15000, 5000, 2);
}

void loop() {
  http.handleClient();
  ws.loop();
  handleSerial();
  if (apMode) updateHotspot();

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 3000) {
    lastBeat = millis();
    uint8_t beat[] = {MSG_HEARTBEAT};
    ws.broadcastBIN(beat, sizeof beat);
  }

  if (view == VIEW_TEST) updateTest();
  else if (view == VIEW_SPLASH && splashMs && millis() - viewSince > splashMs) showDrawing();
  if (view == VIEW_DRAWING && digitalRead(PIN_UP) == LOW) showAddress(8000);

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
  delay(1);
}
