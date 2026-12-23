#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include "host.h"
#include "saved.h"

// What outlives a trip: the trophy shelf, and the journal and records of the
// last few trips. See "Trophy shelf" in docs/bobtown.md.
class History {
 public:
  static constexpr size_t kShelf = 20;
  static constexpr int kPast = 3;  // trips whose journals are kept

  struct Trophy {
    uint32_t trip;
    std::string title;
    std::string names;
    std::string date;
  };

  explicit History(Host& host);

  void load();

  // Both can be repeated, as a new trip cut short by a power cut is finished
  // later. They return whether the save worked.
  bool shelve(const Trophy& trophy);
  // `number` counts trips from 0. `doc` holds "trip", "date", "list" and
  // "records".
  bool archive(uint32_t number, JsonDocument& doc);

  uint32_t next() const;  // the number after the newest trip kept

  void describeShelf(JsonArray out) const;  // newest first
  // Which earlier trips can be read: {"n":0,"date":"..."}, newest first.
  void describeIndex(JsonArray out) const;
  // Adds "list" and "records" of earlier trip `n` to `out`.
  void describeTrip(int n, JsonObject out);

 private:
  struct Past {
    bool there = false;
    uint32_t number = 0;
    std::string date;
  };

  Host& host_;
  Saved shelf_;
  std::vector<Trophy> trophies_;  // oldest first
  Past past_[kPast];
};
