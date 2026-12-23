// ESP32 shell for the core: Wi-Fi, web pages, WebSocket, saves and the LED.
// sim/ is the same for a PC. Results go to both USB ports at 115200.
//
// The web server and Wi-Fi run on their own tasks. They only leave events here,
// and loop() handles them, so the hub is only ever used from one task.

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <HWCDC.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_partition.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

#include "games/catalog.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
constexpr char kWifiPassword[] = "";
#endif

// The hub builds its messages on the stack of loop(), which has 8 KB by default.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr uint8_t kLedPin = 48;
constexpr int kMaxClients = 8;
constexpr size_t kMaxMessage = 16384;  // as in the simulator
constexpr size_t kMaxWaiting = 64;
constexpr uint16_t kKeepAliveSeconds = 15;
constexpr uint32_t kTickMs = 100;
constexpr uint32_t kCleanupMs = 1000;

HWCDC usb;  // the port marked USB; Serial0 is the one marked COM
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
DNSServer dns;
fs::LittleFSFS saves;
fs::LittleFSFS web;
// Set before the server starts, then only read.
String address;     // the main address, such as 192.168.4.1
String webVersion;  // changes when any web file does

void say(const std::string& text) {
  Serial0.println(text.c_str());
  usb.println(text.c_str());
}

// --- What the core needs from the board --------------------------------------

const char* restartReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "Power on";
    case ESP_RST_EXT: return "Reset button";
    case ESP_RST_SW: return "Restarted by software";
    case ESP_RST_PANIC: return "Crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "Stopped responding";
    case ESP_RST_BROWNOUT: return "Brownout";
    case ESP_RST_USB: return "Reset over USB";
    default: return "";  // left out of the Task Manager
  }
}

class BoardHost : public Host {
 public:
  void send(uint32_t client, const std::string& message) override {
    if (ws.text(client, message.c_str(), message.size())) return;
    // Its queue is full. Skipping a message could hide the latest room or
    // notes, so close it: the browser gets everything afresh when it reconnects.
    // This does nothing if the client has already gone.
    ws.close(client, 1013);
  }

  bool save(const std::string& key, const std::string& data) override {
    std::string target = "/saves/" + key + ".json";
    std::string temp = "/saves/" + key + ".tmp";
    FILE* out = fopen(temp.c_str(), "wb");
    if (!out) return false;
    bool written = fwrite(data.data(), 1, data.size(), out) == data.size();
    if (fclose(out) != 0 || !written) return false;  // a full disk may only show here
    return rename(temp.c_str(), target.c_str()) == 0;  // replaces the old save in one step
  }

  Load load(const std::string& key, std::string& data) override {
    FILE* in = fopen(("/saves/" + key + ".json").c_str(), "rb");
    if (!in) return saves.exists(("/" + key + ".json").c_str()) ? Load::Failed : Load::Missing;
    data.clear();
    char part[512];
    size_t length;
    while ((length = fread(part, 1, sizeof part, in)) > 0) data.append(part, length);
    bool whole = !ferror(in);
    fclose(in);
    return whole ? Load::Found : Load::Failed;
  }

  void setLed(bool on) override { rgbLedWrite(kLedPin, on ? 32 : 0, on ? 16 : 0, 0); }

  void setTxPower(TxPower power) override {
    constexpr wifi_power_t kPowers[] = {WIFI_POWER_7dBm, WIFI_POWER_13dBm, WIFI_POWER_19_5dBm};
    if (!WiFi.setTxPower(kPowers[static_cast<int>(power)])) log("could not set the TX power");
  }

  BoardStatus status() override {
    BoardStatus status;
    status.name = "ESP32-S3";
    status.lastRestart = restartReason();
    status.ram = {ESP.getHeapSize() - ESP.getFreeHeap(), ESP.getHeapSize()};
    status.psram = {ESP.getPsramSize() - ESP.getFreePsram(), ESP.getPsramSize()};
    status.storage = {static_cast<uint32_t>(saves.usedBytes()), static_cast<uint32_t>(saves.totalBytes())};
    float celsius = temperatureRead();
    if (!std::isnan(celsius)) status.chipCelsius = static_cast<int>(std::lround(celsius));
    return status;
  }

  std::string webVersion() override { return ::webVersion.c_str(); }
  uint32_t random() override { return esp_random(); }
  uint32_t nowMs() override { return millis(); }
  void log(const std::string& text) override { say("[core] " + text); }
};

BoardHost host;
std::unique_ptr<Hub> hub;

// --- WebSocket -----------------------------------------------------------------

struct Event {
  enum Kind { Open, Close, Message, Drop } kind;
  uint32_t client;
  std::string text;  // the address for Open
};
std::mutex eventsLock;  // guards the next three
std::deque<Event> events;
std::map<uint32_t, std::string> partial;  // messages still arriving
std::set<uint32_t> dropping;  // clients loop() is to close, ignored meanwhile

void onData(AsyncWebSocketClient* client, const AwsFrameInfo& frame, const uint8_t* data, size_t length) {
  if (client->status() != WS_CONNECTED || frame.message_opcode != WS_TEXT) return;
  std::lock_guard<std::mutex> guard(eventsLock);
  if (dropping.count(client->id())) return;
  std::string& text = partial[client->id()];
  // A message can come in several frames, and a frame in several pieces.
  if (frame.opcode != WS_CONTINUATION && frame.index == 0) text.clear();
  if (text.size() + length > kMaxMessage || events.size() >= kMaxWaiting) {
    // Closing it here could free the client while the library is still using it.
    dropping.insert(client->id());
    events.push_back({Event::Drop, client->id(), ""});
  } else {
    text.append(reinterpret_cast<const char*>(data), length);
    if (!frame.final || frame.index + length < frame.len) return;
    events.push_back({Event::Message, client->id(), std::move(text)});
  }
  partial.erase(client->id());
}

void onSocket(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void* arg, uint8_t* data, size_t length) {
  if (type == WS_EVT_DATA) return onData(client, *static_cast<AwsFrameInfo*>(arg), data, length);
  if (type == WS_EVT_CONNECT) {
    client->keepAlivePeriod(kKeepAliveSeconds);  // notices phones that walked away
    std::string from = client->remoteIP().toString().c_str();
    std::lock_guard<std::mutex> guard(eventsLock);
    events.push_back({Event::Open, client->id(), from});
  } else if (type == WS_EVT_DISCONNECT) {
    std::lock_guard<std::mutex> guard(eventsLock);
    partial.erase(client->id());
    dropping.erase(client->id());
    events.push_back({Event::Close, client->id(), ""});
  }
}

void handle(const Event& event) {
  switch (event.kind) {
    case Event::Open:
      say("Client " + std::to_string(event.client) + " connected from " + event.text);
      return hub->connected(event.client, event.text);
    case Event::Close:
      say("Client " + std::to_string(event.client) + " left");
      return hub->disconnected(event.client);
    case Event::Message:
      return hub->message(event.client, event.text);
    case Event::Drop:
      return ws.close(event.client, 1009);  // too much at once
  }
}

// --- Web pages -------------------------------------------------------------------

// Shown by the sign-in popup that phones open on joining. The popup is a limited
// browser with its own storage, so the hub itself shouldn't run there. iPhones
// turn the address into a link that opens in the popup, so it can't be tapped.
constexpr char kPortal[] = R"(<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<title>LogNet</title>
<style>body{font:18px/1.5 monospace;margin:2em;background:#120e0a;color:#ffe4b5}b{color:#ffb000;pointer-events:none}</style>
<h1>LogNet</h1>
<p>You're on the LogNet Wi-Fi. Close this window (on an iPhone, tap Done), and stay connected if your phone says there is no internet.</p>
<p>Then open your browser and go to:<br><b>http://192.168.4.1</b></p>
)";

// What Apple's own check page says. An iPhone that reads it lets the popup close
// without a warning that there is no internet.
constexpr char kAppleOnline[] = "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>";

// Which phone has each address, and whether it has seen the page above.
struct Guest {
  std::array<uint8_t, 6> mac{};
  bool welcomed = false;
};
std::mutex guestsLock;  // guards guests
std::map<uint32_t, Guest> guests;

void onJoin(WiFiEvent_t, WiFiEventInfo_t info) {
  std::array<uint8_t, 6> mac;
  std::copy_n(info.wifi_ap_staipassigned.mac, mac.size(), mac.begin());
  std::lock_guard<std::mutex> guard(guestsLock);
  Guest& guest = guests[info.wifi_ap_staipassigned.ip.addr];
  if (guest.mac != mac) guest = {mac, false};  // the address went to another phone
}

// An iPhone checks for internet when it joins, and again once the popup has
// loaded. The popup itself always gets the page, and the check passes after that.
const char* portalFor(AsyncWebServerRequest* request) {
  bool check = request->header("User-Agent").startsWith("CaptiveNetworkSupport");
  std::lock_guard<std::mutex> guard(guestsLock);
  Guest& guest = guests[static_cast<uint32_t>(request->client()->remoteIP())];
  if (check) return guest.welcomed ? kAppleOnline : kPortal;
  guest.welcomed = true;
  return kPortal;
}

void onPage(AsyncWebServerRequest* request) {
  String asked = request->host();
  if (int port = asked.indexOf(':'); port >= 0) asked.remove(port);
  if (asked.equalsIgnoreCase("lognet.local")) return request->redirect("http://" + address + "/");
  if (asked != address) {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/html", portalFor(request));
    response->addHeader("Cache-Control", "no-store");
    return request->send(response);
  }

  if (request->method() != AsyncWebRequestMethod::HTTP_GET) return request->send(405);
  if (webVersion.isEmpty()) return request->send(500, "text/plain", "The web files are missing. See docs/hardware.md.");
  String path = request->url() == "/" ? String("/index.html") : request->url();
  File file;
  if (web.exists(path)) file = web.open(path, "r");
  if (!file || file.isDirectory()) return request->send(404, "text/plain", "Not found");

  // The browser keeps files but asks each time whether they changed. The image
  // has no useful dates, so every file shares one version.
  bool same = request->header("If-None-Match") == webVersion;
  AsyncWebServerResponse* response = same ? request->beginResponse(304) : request->beginResponse(file, path, "");
  response->addHeader("ETag", webVersion);
  response->addHeader("Cache-Control", "no-cache");
  request->send(response);
}

void hashFiles(File folder, uint32_t& hash, int& count) {
  auto add = [&hash](const uint8_t* data, size_t length) {  // FNV-1a
    for (size_t i = 0; i < length; i++) hash = (hash ^ data[i]) * 16777619u;
  };
  while (File file = folder.openNextFile()) {
    add(reinterpret_cast<const uint8_t*>(file.path()), strlen(file.path()));
    if (file.isDirectory()) {
      hashFiles(file, hash, count);
      continue;
    }
    count++;
    uint8_t part[512];
    while (size_t length = file.read(part, sizeof part)) add(part, length);
  }
}

// --- Starting up -------------------------------------------------------------------

// True if nothing has been written to the saves partition, as on an erased board.
bool savesBlank() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "saves");
  if (!part) return false;
  uint8_t data[512];
  for (size_t at = 0; at < part->size; at += sizeof data) {
    if (esp_partition_read(part, at, data, sizeof data) != ESP_OK) return false;
    for (uint8_t byte : data) {
      if (byte != 0xFF) return false;
    }
  }
  return true;
}

void startStorage() {
  // Only a blank partition is formatted. Anything else may hold saves that can
  // still be recovered, so it is left alone.
  bool mounted = saves.begin(false, "/saves", 5, "saves");
  if (!mounted && savesBlank()) {
    say("Saves: blank, so formatting them");
    mounted = saves.begin(true, "/saves", 5, "saves");
  }
  say(mounted ? "Saves: OK" : "Saves: FAIL, nothing will be saved. See docs/hardware.md.");

  if (!web.begin(false, "/web", 16, "web") || !web.exists("/index.html")) {
    return say("Web files: FAIL, upload them with -t uploadfs");
  }
  uint32_t hash = 2166136261u;
  int count = 0;
  hashFiles(web.open("/"), hash, count);
  webVersion = "\"" + String(hash, HEX) + "\"";
  say("Web files: " + std::to_string(count) + " files, version " + webVersion.c_str());
}

void startWifi() {
  WiFi.onEvent(onJoin, ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED);
  size_t length = strlen(kWifiPassword);
  if (length != 0 && (length < 8 || length > 63)) return say("Wi-Fi: FAIL, the password must have 8 to 63 characters");
  if (!WiFi.softAP("LogNet", kWifiPassword, 1, false, kMaxClients)) return say("Wi-Fi: FAIL, could not start");
  address = WiFi.softAPIP().toString();
  say(std::string("Wi-Fi: LogNet") + (length ? "" : " (open, no password set)") + ", http://" + address.c_str());
  if (!dns.start()) say("Portal: FAIL, phones won't show the sign-in page");
  if (!MDNS.begin("lognet")) say("lognet.local: FAIL");
}

}  // namespace

void setup() {
  rgbLedWrite(kLedPin, 0, 0, 0);  // off at boot
  Serial0.begin(115200);
  usb.begin();
  usb.setTxTimeoutMs(0);  // never wait for a PC that isn't there
  delay(200);
  say(std::string("LogNet, last restart: ") + restartReason());

  startStorage();
  startWifi();  // before the hub, which sets the TX power
  hub = std::make_unique<Hub>(host);
  addAllGames(*hub);

  ws.onEvent(onSocket);
  server.addHandler(&ws);
  server.onNotFound(onPage);
  if (!address.isEmpty()) server.begin();
  say("Ready, " + std::to_string(ESP.getFreeHeap()) + " bytes of RAM free");
}

void loop() {
  std::deque<Event> batch;
  {
    std::lock_guard<std::mutex> guard(eventsLock);
    batch.swap(events);
  }
  for (const Event& event : batch) handle(event);

  static uint32_t ticked = 0;
  if (millis() - ticked >= kTickMs) {
    ticked = millis();
    hub->tick();
  }
  static uint32_t cleaned = 0;
  if (millis() - cleaned >= kCleanupMs) {
    cleaned = millis();
    ws.cleanupClients(kMaxClients);
  }
  delay(5);
}
