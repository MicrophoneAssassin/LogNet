#pragma once

#include <ArduinoJson.h>

#include <map>
#include <string>
#include <vector>

#include "host.h"

// In-memory host: records what was sent, and can be told what "random" is.
class FakeHost : public Host {
 public:
  void send(uint32_t client, const std::string& message) override {
    sent[client].push_back(message);
  }
  bool save(const std::string& key, const std::string& data) override {
    if (failSaves || savesLeft == 0 || key == failKey) return false;
    if (savesLeft > 0) savesLeft--;
    files[key] = data;
    return true;
  }
  Load load(const std::string& key, std::string& data) override {
    if (key == failLoad) return Load::Failed;
    auto it = files.find(key);
    if (it == files.end()) return Load::Missing;
    data = it->second;
    return Load::Found;
  }
  BoardStatus status() override { return board; }
  std::string webVersion() override { return web; }
  uint32_t random() override { return nextRandom; }
  uint32_t nowMs() override { return now; }
  void setLed(bool on) override { led = on; }
  void setTxPower(TxPower power) override { tx = power; }
  void log(const std::string& text) override { logs.push_back(text); }

  // Newest message of a type sent to a client; null if there is none.
  JsonDocument last(uint32_t client, const std::string& type) {
    JsonDocument doc;
    auto& list = sent[client];
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
      deserializeJson(doc, *it);
      if (doc["t"] == type) return doc;
    }
    doc.clear();
    return doc;
  }

  std::map<uint32_t, std::vector<std::string>> sent;
  std::map<std::string, std::string> files;
  std::vector<std::string> logs;
  uint32_t nextRandom = 0;
  uint32_t now = 0;
  bool led = true;  // so a test notices if nobody turns it off
  TxPower tx = TxPower::Low;
  BoardStatus board;
  std::string web;
  bool failSaves = false;
  int savesLeft = -1;  // then the power goes; -1 is never
  std::string failKey;  // only this one can't be saved
  std::string failLoad;  // this one is there, but can't be read
};
