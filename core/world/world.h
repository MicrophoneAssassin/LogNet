#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include "host.h"
#include "saved.h"
#include "world/camp.h"
#include "world/heroes.h"
#include "world/history.h"
#include "world/journal.h"
#include "world/prizes.h"
#include "world/shop.h"
#include "world/trip_clock.h"
#include "world/visitors.h"
#include "world/weather.h"

// Bobtown: what everyone shares for the length of a trip. It has no seats or
// turns, and it carries on while nobody is there. See docs/bobtown.md.
class World {
 public:
  static constexpr uint32_t kStepMinutes = 10;
  static constexpr size_t kMaxSave = 12 * 1024;
  static constexpr size_t kPaid = 32;  // rewards remembered

  explicit World(Host& host);

  void load();

  // The trip begins the first time anyone opens a page of Bobtown. Until then
  // nothing runs and nothing is saved.
  bool started() const { return seed_ != 0; }
  // There is a trip in storage that this firmware can't use. It is left alone,
  // and Bobtown stays shut, until newer firmware reads it or newTrip() is told
  // to set it aside.
  bool unreadable() const { return unreadable_; }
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
  uint32_t trip() const { return seed_; }

  // Handles {"do":...}. Returns null, or the reason it was refused. `reply` is
  // for this player alone and may stay empty.
  const char* act(const Shop::Player& player, JsonObjectConst in, JsonObject reply);

  // What a delve needs to begin, for Dungeon::prepare(). "stake" comes back with
  // each of its rewards, and "cost" is a reward that takes: the meal it eats.
  void prepareDelve(const std::vector<Heroes::Seat>& seats, JsonObject out);
  // Pays a table's reward, {"id":...,"stake":...,"loot":...}, unless it already
  // has or it belongs to an earlier trip. Returns whether that is safely saved,
  // so the table can forget it. See "Rewards from tables" in docs/bobtown.md.
  bool pay(JsonObjectConst reward);

  // What finishing any other LogNet game earns, with this many people at the
  // table: a reward for pay(). Returns false if it earns nothing, because no trip
  // has begun or today's tokens have all been won.
  bool arcadeReward(int people, JsonObject stake, JsonObject loot) const;

  // Lines to show once to everyone with a page open.
  std::vector<std::string> takeNews();

  // Puts this trip away and starts the next one:
  // {"trip":...,"trophy":0,"date":"2026-12-23"}, naming the trip to end, or
  // {"aside":true} for one that is unreadable.
  // Returns null, or the reason it was refused.
  const char* newTrip(const std::string& name, JsonObjectConst in);

  void describe(JsonObject out) const;
  void describeShop(const std::string& token, JsonObject out) const;
  void describeDungeon(const std::string& token, const std::vector<std::string>& seated, JsonObject out) const;
  void describeCamp(const std::string& token, JsonObject out) const;
  // `past` is 1 + the number of an earlier trip to read, or 0 for this one.
  void describeJournal(uint32_t before, int past, JsonObject out);
  // What Config needs to start a new trip: the trophies to choose from.
  void describeTrip(JsonObject out) const;
  // "While you were away", for a phone that last looked at `since`:
  // {"trip":...,"minute":...}. Returns false if there is nothing to tell.
  bool describeAway(JsonObjectConst since, JsonObject out) const;

 private:
  // A new trip that has been confirmed but not finished.
  struct Ending {
    uint32_t next = 0;  // the new trip's seed, or 0 if none is ending
    std::string title;
    std::string names;
    std::string date;
  };

  uint32_t day() const { return minute() / kDayMinutes; }
  void startTrip(uint32_t seed);
  bool finishTrip();
  void describeTrophies(const std::string& starter, JsonArray out) const;
  bool settle();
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
  Camp camp_;
  Heroes heroes_;
  Prizes prizes_;
  Visitors visitors_;
  std::vector<uint32_t> paid_;  // the ids of the latest rewards, oldest first
  std::string slayers_;         // who first beat the bear on this trip
  History history_;
  Ending ending_;
  uint32_t trips_ = 0;  // how many came before this one
  std::vector<std::string> news_;
  bool unreadable_ = false;
  uint32_t seed_ = 0;  // also tells one trip from another
  uint32_t steps_ = 0;  // how many have been worked out
  uint32_t shownTurn_ = 0;  // the next nightfall or dawn, as last shown
};
