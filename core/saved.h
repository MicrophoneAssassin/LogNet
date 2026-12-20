#pragma once

#include <ArduinoJson.h>

#include <string>

#include "host.h"

// Something kept in storage under one key as a JSON object. Remembers whether
// the last write worked, so Config can warn when it didn't.
class Saved {
 public:
  Saved(Host& host, std::string key) : host_(host), key_(std::move(key)) {}

  bool ok() const { return ok_; }

  void write(JsonDocument& doc) {
    doc["format"] = kFormat;
    std::string data;
    serializeJson(doc, data);
    ok_ = host_.save(key_, data);
    if (!ok_) host_.log("could not save " + key_);
  }

  // Calls restore(JsonObjectConst), which returns false, having changed
  // nothing, if the data makes no sense.
  template <typename Restore>
  void read(Restore restore) {
    std::string data;
    if (!host_.load(key_, data)) return;
    JsonDocument doc;
    if (deserializeJson(doc, data) || doc["format"] != kFormat ||
        !restore(doc.as<JsonObjectConst>())) {
      host_.log("ignored an unreadable save: " + key_);
    }
  }

 private:
  static constexpr int kFormat = 1;

  Host& host_;
  std::string key_;
  bool ok_ = true;
};
