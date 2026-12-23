#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include "host.h"
#include "saved.h"
#include "world/journal.h"
#include "world/shop.h"
#include "world/trip_clock.h"
#include "world/weather.h"

// Bobtown: what everyone shares for the length of a trip. It has no seats or
// turns, and it carries on while nobody is there. See docs/bobtown.md.
class World {
 public:
  static constexpr uint32_t kStepMinutes = 10;
  static constexpr size_t kMaxSave = 12 * 1024;

  explicit World(Host& host);

  void load();

  // The trip begins the first time anyone opens a page of Bobtown. Until then
  // nothing runs and nothing is saved.
  bool started() const { return seed_ != 0; }
  void start();

  // A phone said hello; `phoneMs` is its own clock, in UTC. Returns whether that
  // moved trip time.
  bool phone(const std::string& token, int64_t phoneMs);

  // Call several times a second. `present` is whether anyone has a page open.
  // Returns whether there is something new to show.
  bool tick(bool present);

  uint32_t minute() const { return static_cast<uint32_t>(clock_.ms() / 60000); }
  const Journal& journal() const { return journal_; }
  bool saved() const { return file_.ok() && journal_.saved(); }

  // Handles {"do":...}. Returns null, or the reason it was refused. `reply` is
  // for this player alone and may stay empty.
  const char* act(const Shop::Player& player, JsonObjectConst in, JsonObject reply);

  // Lines to show once to everyone with a page open.
  std::vector<std::string> takeNews();

  void describe(JsonObject out) const;
  void describeShop(const std::string& token, JsonObject out) const;
  // "While you were away", for a phone that last looked at `since`:
  // {"trip":...,"minute":...}. Returns false if there is nothing to tell.
  bool describeAway(JsonObjectConst since, JsonObject out) const;

 private:
  bool catchUp(bool present);
  void step(uint32_t number, bool present);
  void write(uint32_t minute, Report& report);  // into the journal and the news
  void save();

  Host& host_;
  Saved file_;
  Journal journal_;
  TripClock clock_;
  Stores stores_;
  Shop shop_;
  std::vector<std::string> news_;
  uint32_t seed_ = 0;  // also tells one trip from another
  uint32_t steps_ = 0;  // how many have been worked out
  uint32_t shownTurn_ = 0;  // the next nightfall or dawn, as last shown
};
