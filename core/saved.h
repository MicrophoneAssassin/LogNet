#pragma once

#include <ArduinoJson.h>

#include <string>

#include "host.h"

// Something kept in storage under one key as a JSON object. Remembers whether
// the last write worked, so Config can warn when it didn't.
//
// A save that can't be used, perhaps because newer firmware wrote it, is never
// just written over: the first write copies it to "<key>_bad".
//
// When what a save means changes, raise its `format`. Its restore() then gets
// older ones too, and tells them apart by in["format"]. Something merely added
// needs no new format, if restore() copes without it.
class Saved {
 public:
  Saved(Host& host, std::string key, int format = 1) : host_(host), key_(std::move(key)), format_(format) {}

  bool ok() const { return ok_; }

  void write(JsonDocument& doc) {
    if (!setAside()) {
      ok_ = false;
      return;
    }
    doc["format"] = format_;
    std::string data;
    serializeJson(doc, data);
    ok_ = host_.save(key_, data);
    if (!ok_) host_.log("could not save " + key_);
  }

  // Calls restore(JsonObjectConst), which returns false if the data makes no
  // sense. Returns false if there is a save and it could not be used.
  template <typename Restore>
  bool read(Restore restore) {
    std::string data;
    Host::Load found = host_.load(key_, data);
    if (found == Host::Load::Missing) return true;
    JsonDocument doc;
    unusable_ = found == Host::Load::Failed || deserializeJson(doc, data) || !doc["format"].is<int>() ||
                doc["format"] < 1 || doc["format"] > format_ || !restore(doc.as<JsonObjectConst>());
    if (unusable_) host_.log("could not use a save: " + key_);
    return !unusable_;
  }

  // Copies a save that could not be used out of the way. Returns false if that
  // did not work. Does nothing if there is no such save.
  bool setAside() {
    if (!unusable_) return true;
    std::string data;
    if (host_.load(key_, data) != Host::Load::Found || !host_.save(key_ + "_bad", data)) {
      host_.log("could not set aside " + key_);
      return false;
    }
    unusable_ = false;
    return true;
  }

 private:
  Host& host_;
  std::string key_;
  int format_;
  bool unusable_ = false;  // and still in storage
  bool ok_ = true;
};
