// PC shell for the core. Exchanges one JSON message per line with sim/host.py:
//   in:  {"t":"open","c":1,"a":"<address>"}  {"t":"close","c":1}
//        {"t":"msg","c":1,"d":"<text>"}
//        {"t":"tick"}  several times a second
//        {"t":"skip","m":480}  jumps that many minutes ahead, for trying Bobtown
//   out: {"c":1,"d":"<text>"}
// "d" is the WebSocket text as a string, so the core sees exactly what a
// browser sent. Saves go to the folder given as the first argument. An optional
// second one makes time run that many times faster, for tools/try_games.py. A
// third is the version of the web files.

#include <ArduinoJson.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>

#include "games/catalog.h"

namespace fs = std::filesystem;

class SimHost : public Host {
 public:
  SimHost(fs::path dir, int speed, std::string web) : dir_(std::move(dir)), speed_(speed), web_(std::move(web)) { fs::create_directories(dir_); }

  void send(uint32_t client, const std::string& message) override {
    JsonDocument doc;
    doc["c"] = client;
    doc["d"] = message;
    std::string line;
    serializeJson(doc, line);
    std::cout << line << '\n' << std::flush;
  }

  bool save(const std::string& key, const std::string& data) override {
    fs::path target = dir_ / (key + ".json");
    fs::path temp = dir_ / (key + ".tmp");
    {
      std::ofstream out(temp, std::ios::binary | std::ios::trunc);
      out << data;
      out.close();
      if (!out) return false;
    }
    std::error_code error;
    fs::rename(temp, target, error);  // replaces the old save in one step
    return !error;
  }

  Load load(const std::string& key, std::string& data) override {
    fs::path file = dir_ / (key + ".json");
    std::ifstream in(file, std::ios::binary);
    std::error_code error;
    if (!in) return fs::exists(file, error) ? Load::Failed : Load::Missing;
    data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return in.bad() ? Load::Failed : Load::Found;
  }

  void setLed(bool on) override { log(std::string("LED ") + (on ? "on" : "off")); }

  void setTxPower(TxPower power) override {
    const char* names[] = {"low", "medium", "high"};
    log(std::string("TX power ") + names[static_cast<int>(power)]);
  }

  // Memory and temperature are left out: a PC's would say nothing about the board.
  BoardStatus status() override {
    BoardStatus status;
    status.name = "PC simulator";
    return status;
  }

  std::string webVersion() override { return web_; }
  uint32_t random() override { return device_(); }

  uint32_t nowMs() override {
    auto elapsed = std::chrono::steady_clock::now() - start_;
    return static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() * speed_ + skipped_);
  }
  void skip(uint32_t minutes) { skipped_ += minutes * 60000ll; }

  void log(const std::string& text) override { std::cerr << "[core] " << text << std::endl; }

 private:
  fs::path dir_;
  int speed_;
  std::string web_;
  long long skipped_ = 0;
  std::random_device device_;
  std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};

int main(int argc, char** argv) {
  int speed = argc >= 3 ? std::atoi(argv[2]) : 1;
  if (argc < 2 || argc > 4 || speed < 1) {
    std::cerr << "usage: program <save folder> [speed] [web version]\n";
    return 2;
  }
  SimHost host(fs::path(argv[1]), speed, argc == 4 ? argv[3] : "");
  Hub hub(host);
  addAllGames(hub);

  std::string line;
  while (std::getline(std::cin, line)) {
    JsonDocument doc;
    if (deserializeJson(doc, line)) {
      host.log("bad line from host.py");
      continue;
    }
    const char* type = doc["t"] | "";
    uint32_t client = doc["c"] | 0u;
    if (strcmp(type, "open") == 0) {
      hub.connected(client, doc["a"] | "");
    } else if (strcmp(type, "close") == 0) {
      hub.disconnected(client);
    } else if (strcmp(type, "msg") == 0) {
      hub.message(client, doc["d"] | "");
    } else if (strcmp(type, "tick") == 0) {
      hub.tick();
    } else if (strcmp(type, "skip") == 0) {
      host.skip(doc["m"] | 0u);
    }
  }
  return 0;
}
