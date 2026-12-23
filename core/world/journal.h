#pragma once

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "host.h"
#include "saved.h"

// What happened on this trip, newest 200 or so entries. Kept in four files that
// are reused in turn, so adding a line never rewrites more than a quarter.
class Journal {
 public:
  static constexpr uint32_t kPerFile = 50;
  static constexpr size_t kFiles = 4;
  static constexpr size_t kPerPage = 50;

  explicit Journal(Host& host);

  void load(uint32_t trip);  // entries from any other trip are ignored
  void start(uint32_t trip);

  void add(uint32_t minute, const std::string& text);
  // Sales are numbers, so a page can add up several entries.
  void addSales(uint32_t minute, int fish, int money);
  void save();  // writes the files that changed

  // Changes whenever there is something new to show.
  uint32_t next() const { return next_; }
  bool saved() const;

  // One page of entries, newest first: those before the given id, or the latest
  // if it is 0.
  void describe(uint32_t before, JsonObject out) const;
  // Everything kept, oldest first, for putting a trip away.
  void describeAll(JsonArray out) const;
  // The newest entries after `minute`. Returns how many there were.
  size_t describeSince(uint32_t minute, JsonArray out) const;

 private:
  struct Entry {
    uint32_t id;
    uint32_t minute;  // of trip time
    std::string text;
    int fish;
    int money;
  };

  void add(Entry entry);
  static void describe(const Entry& entry, JsonObject out);

  uint32_t trip_ = 0;
  uint32_t next_ = 1;
  std::vector<Entry> entries_;  // oldest first
  std::array<Saved, kFiles> files_;
  std::array<bool, kFiles> changed_{};
};
