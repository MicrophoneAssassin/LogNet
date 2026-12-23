// Bare hardware test, the first step of phase 4. It checks the memory, storage,
// LED, Wi-Fi and WebSocket, and times the bots on the real chip. The hub comes
// next. Results go to the serial port at 115200 and to http://192.168.4.1.

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <WiFi.h>

#include <algorithm>
#include <deque>
#include <mutex>
#include <string>

#include "games/catalog.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
constexpr char kWifiPassword[] = "";
#endif

namespace {

// The LED is on one of these, depending on the board. The page has a button for
// each: keep the one that lights up.
constexpr uint8_t kLedPins[] = {48, 38};
constexpr int kMaxClients = 8;
constexpr size_t kMaxWaiting = 32;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
fs::LittleFSFS saves;
std::string report;  // written before the server starts, then only read

// Web server callbacks run on another task. They only leave messages here, and
// loop() handles them, as the hub will need.
struct Message {
  uint32_t client;
  std::string text;
};
std::mutex waitingLock;
std::deque<Message> waiting;

void say(const char* format, ...) __attribute__((format(printf, 1, 2)));
void say(const char* format, ...) {
  char line[160];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof line, format, args);
  va_end(args);
  Serial.println(line);
  report += line;
  report += '\n';
}

// --- Checks --------------------------------------------------------------------

void checkChip() {
  say("Chip: %s, %d cores, %lu MHz", ESP.getChipModel(), ESP.getChipCores(),
      static_cast<unsigned long>(ESP.getCpuFreqMHz()));
  say("Restart reason code: %d", static_cast<int>(esp_reset_reason()));
  bool right = ESP.getFlashChipSize() == 16u * 1024 * 1024;
  say("Flash: %lu MB %s", static_cast<unsigned long>(ESP.getFlashChipSize() >> 20), right ? "OK" : "FAIL, expected 16");
  say("RAM: %lu of %lu bytes free", static_cast<unsigned long>(ESP.getFreeHeap()),
      static_cast<unsigned long>(ESP.getHeapSize()));
}

// Fills most of the PSRAM with a different value in each word, then reads it back.
void checkPsram() {
  if (!psramFound()) return say("PSRAM: FAIL, not found");
  size_t words = ESP.getMaxAllocPsram() / sizeof(uint32_t);
  auto* memory = static_cast<volatile uint32_t*>(ps_malloc(words * sizeof(uint32_t)));
  if (!memory) return say("PSRAM: FAIL, could not allocate");
  size_t wrong = 0;
  for (size_t i = 0; i < words; i++) memory[i] = i * 2654435761u;
  for (size_t i = 0; i < words; i++) wrong += memory[i] != i * 2654435761u;
  free(const_cast<uint32_t*>(memory));
  say("PSRAM: %u of %lu bytes tested, %u wrong words %s", static_cast<unsigned>(words * sizeof(uint32_t)),
      static_cast<unsigned long>(ESP.getPsramSize()), static_cast<unsigned>(wrong), wrong ? "FAIL" : "OK");
}

// Counts starts in the saves partition, so pulling the plug shows it survives.
void checkSaves() {
  if (!saves.begin(true, "/saves", 5, "saves")) return say("Saves: FAIL, could not mount");
  long starts = 0;
  if (File in = saves.open("/starts", "r")) starts = in.parseInt();
  starts++;
  File out = saves.open("/starts", "w");
  if (out) out.print(starts);
  out.close();
  // Read it back, because a write may only fail once the file is closed.
  long found = 0;
  if (File in = saves.open("/starts", "r")) found = in.parseInt();
  say("Saves: start number %ld %s", starts, found == starts ? "OK" : "FAIL, could not write");
}

uint32_t chipRandom(void*) { return esp_random(); }

// Plays one game of bots, and reports the longest a bot took to choose.
void timeBots(Game& game) {
  GameContext ctx{chipRandom, nullptr, millis()};
  int players = game.minPlayers();
  game.start(players, 0, ctx);
  uint32_t longest = 0;
  int moves = 0;
  while (!game.over() && moves < 2000) {
    bool moved = false;
    for (int seat = 0; seat < players && !moved; seat++) {
      JsonDocument legal, view;
      game.legalMoves(seat, legal.to<JsonArray>());
      if (legal.size() == 0) continue;
      game.view(seat, view.to<JsonObject>());
      uint32_t began = micros();
      size_t choice = game.bot()(seat, view.as<JsonObjectConst>(), legal.as<JsonArrayConst>(), ctx);
      longest = std::max<uint32_t>(longest, micros() - began);
      moved = game.apply(seat, legal[choice].as<JsonVariantConst>(), ctx);
    }
    if (!moved) return say("Bot %s: FAIL, stuck", game.id());
    moves++;
    delay(1);  // let the other tasks run
  }
  if (!game.over()) return say("Bot %s: FAIL, not over after %d moves", game.id(), moves);
  say("Bot %s: %d moves, longest %lu us", game.id(), moves, static_cast<unsigned long>(longest));
}

void checkBots() {
  FortyFives fortyFives;
  TicTacToe ticTacToe;
  FourInARow fourInARow;
  Yacht yacht;
  Farkle farkle;
  Cribbage cribbage;
  for (Game* game : std::initializer_list<Game*>{&fortyFives, &ticTacToe, &fourInARow, &yacht, &farkle, &cribbage}) {
    timeBots(*game);
  }
  say("Stack never used: %u bytes", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
}

// --- Wi-Fi and the page ----------------------------------------------------------

constexpr char kPage[] = R"(<!doctype html>
<meta name="viewport" content="width=device-width">
<title>LogNet hardware test</title>
<style>body{font:16px monospace;margin:1em}button{min-height:44px;margin:4px}pre{white-space:pre-wrap}</style>
<h1>LogNet hardware test</h1>
<p>WebSocket: <b id="state">connecting</b></p>
<p><button data-send="led 48">LED on pin 48</button><button data-send="led 38">LED on pin 38</button>
<button data-send="led off">LED off</button><button data-send="ping">Ping</button></p>
<pre id="log"></pre><pre id="report"></pre>
<script>
const $ = (id) => document.getElementById(id);
let ws;
function connect() {
  ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = () => { $("state").textContent = "connected"; };
  ws.onmessage = (e) => { $("log").textContent = e.data; };
  ws.onclose = () => { $("state").textContent = "lost, retrying"; setTimeout(connect, 1000); };
}
for (const b of document.querySelectorAll("button")) {
  b.onclick = () => { if (ws.readyState === 1) ws.send(b.dataset.send); };
}
fetch("/report").then((r) => r.text()).then((t) => { $("report").textContent = t; });
connect();
</script>
)";

void onSocket(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void* arg, uint8_t* data, size_t length) {
  if (type != WS_EVT_DATA) return;
  auto* frame = static_cast<AwsFrameInfo*>(arg);
  bool whole = frame->final && frame->index == 0 && frame->len == length && frame->opcode == WS_TEXT;
  if (!whole || length > 64) return;  // every command here is short
  std::lock_guard<std::mutex> guard(waitingLock);
  if (waiting.size() < kMaxWaiting) waiting.push_back({client->id(), std::string(reinterpret_cast<char*>(data), length)});
}

void startWifi() {
  size_t length = strlen(kWifiPassword);
  // No password means an open network, which is fine for this test page.
  if (length != 0 && (length < 8 || length > 63)) return say("Wi-Fi: FAIL, the password must have 8 to 63 characters");
  if (!WiFi.softAP("LogNet", kWifiPassword, 1, false, kMaxClients)) return say("Wi-Fi: FAIL, could not start");
  say("Wi-Fi: LogNet%s, http://%s", length ? "" : " (open)", WiFi.softAPIP().toString().c_str());

  ws.onEvent(onSocket);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) { request->send(200, "text/html", kPage); });
  server.on("/report", HTTP_GET, [](AsyncWebServerRequest* request) { request->send(200, "text/plain", report.c_str()); });
  server.begin();
}

void setLed(int pin) {  // any other number turns both off
  for (uint8_t each : kLedPins) rgbLedWrite(each, each == pin ? 32 : 0, each == pin ? 16 : 0, 0);
}

void handle(const Message& message) {
  std::string reply = "unknown command";
  if (message.text == "ping") {
    reply = "pong at " + std::to_string(millis()) + " ms, " + std::to_string(ESP.getFreeHeap()) + " bytes free, " +
            std::to_string(WiFi.softAPgetStationNum()) + " phones";
  } else if (message.text.rfind("led ", 0) == 0) {
    setLed(atoi(message.text.c_str() + 4));
    reply = message.text;
  }
  ws.text(message.client, reply.c_str());
}

}  // namespace

void setup() {
  setLed(0);  // off at boot
  Serial.begin(115200);
  delay(200);
  say("LogNet hardware test");
  checkChip();
  checkPsram();
  checkSaves();
  checkBots();
  startWifi();
  Serial.println("Ready");
}

void loop() {
  std::deque<Message> batch;
  {
    std::lock_guard<std::mutex> guard(waitingLock);
    batch.swap(waiting);
  }
  for (const Message& message : batch) handle(message);

  static uint32_t cleaned = 0;
  if (millis() - cleaned >= 1000) {
    cleaned = millis();
    ws.cleanupClients(kMaxClients);
  }
  delay(5);
}
