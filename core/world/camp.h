#pragma once

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "world/shop.h"
#include "world/weather.h"

// The camp: each player's camper and their job, the buildings, the kitchen and
// the things that happen while everyone is away. See "Camp" in docs/bobtown.md.
class Camp {
 public:
  enum Job { kChop, kForage, kBuild, kJobs };
  enum Building { kWoodshed, kKitchen, kSmokehouse, kWorkshop, kBuildings };
  static constexpr int kLengths = 3;
  static constexpr uint32_t kMinutes[kLengths] = {10, 120, 480};
  static constexpr size_t kMaxCampers = 8;
  static constexpr int kMaxMeals = 9;  // of each kind

  // A new trip: nothing built, and a little wood and food to begin with.
  void start(Stores& stores);

  // Handles {"do":...}; see act() in camp.cpp. Returns null, or the reason it
  // was refused, having changed nothing.
  const char* act(const Shop::Player& player, JsonObjectConst in, const Moment& now, uint32_t seed,
                  Stores& stores, Shop& shop, Report& report);
  static bool handles(const char* what);

  // Finishes the jobs that are due by `minute`. Returns whether any were.
  bool settle(uint32_t minute, Stores& stores, Report& report);

  // Ten minutes of trip time, which `now` is the start of.
  void step(uint32_t seed, uint32_t number, const Moment& now, Stores& stores, Shop& shop,
            Report& report);

  void describe(const std::string& token, const Moment& now, const Stores& stores, JsonObject out) const;
  // What a new trip could put on the shelf: {"title":...,"names":...}.
  void describeTrophies(JsonArray out) const;
  std::string names() const;  // everyone who has had a camper, as one line
  void save(JsonObject out) const;
  bool restore(JsonObjectConst in, Stores& stores);

  bool built(Building building) const { return progress_[building] >= work(building); }
  static const char* mealName(int meal);
  static int wood(Building building);  // to start it
  static int work(Building building);  // to finish it
  static int trim(Building building);  // materials to trim it, once built
  static int woodMax(int woodshed);
  int woodMax() const { return woodMax(built(kWoodshed)); }
  int foodMax() const { return built(kSmokehouse) ? 80 : 40; }
  uint32_t event() const { return event_ ? eventId_ : 0; }  // the open one's number

 private:
  struct Camper {
    std::string token;
    std::string name;
    bool busy = false;  // on a job, or back from one and not yet collected
    bool done = false;
    int job = kChop;
    int length = 0;
    int build = 0;  // which building
    uint32_t end = 0;
    int haul = 0;  // wood or food, once done
    int bait = 0;  // which one was found
    int baitCount = 0;
  };

  Camper* find(const std::string& token);
  const char* begin(const Shop::Player& player, JsonObjectConst in, const Moment& now, uint32_t seed,
                    Stores& stores, Shop& shop, Report& report);
  void collect(Camper& camper, Stores& stores, Shop& shop, Report& report);
  const char* answer(const Shop::Player& player, JsonObjectConst in, Stores& stores, Shop& shop,
                     Report& report);
  // Carries out one choice of the open event and closes it.
  std::string resolve(int choice, Stores& stores, Shop& shop);

  std::vector<Camper> campers_;
  std::array<int, kBuildings> progress_{};
  std::array<bool, kBuildings> paid_{};
  std::array<bool, kBuildings> trimmed_{};  // only for show
  int event_ = 0;  // 1 + which event is open, or 0
  uint32_t eventId_ = 0;  // counts them
  uint32_t eventEnds_ = 0;
};
