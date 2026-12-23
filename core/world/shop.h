#pragma once

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "world/chance.h"
#include "world/fish.h"
#include "world/weather.h"

constexpr int kMeals = 6;

// Shared by all of Bobtown.
struct Stores {
  int money = 0;
  std::array<int, kFish> fish{};  // in the cooler, not on the shop's shelf
  int wood = 0;
  int food = 0;
  std::array<int, kMeals> meals{};
  int materials = 0;  // from the dungeon
  int gear = 0;       // pieces nobody has put on yet
  int tokens = 0;     // from arcade games and visitors
  bool carpentry = false;  // the camp's workshop is built; the camp keeps this
};

// The cheapest fish worth at least `price`, or -1 if there is none.
int cheapestFish(const std::array<int, kFish>& fish, int price);

// Things a visitor may ask for.
enum Deed { kLanded, kLandedAtNight, kFilled, kCooked, kWoodIn, kFoodIn, kMaterialsIn, kBearsBeaten, kDeeds };

// What an action or a step has to tell. Journal lines last; news is shown once,
// to whoever has a page open.
struct Report {
  std::vector<std::string> journal;
  std::vector<std::string> news;
  int sold = 0;  // a finished day's sales
  int earned = 0;
  std::array<int, kDeeds> deeds{};  // how many of each were done
};

// The tackle shop: fishing, the shelf and its customers, orders and upgrades.
// Everyone shares one shop. See "Tackle shop" in docs/bobtown.md.
class Shop {
 public:
  enum Gear { kRod, kStockroom, kBoat, kGears };
  static constexpr int kOrders = 3;
  static constexpr uint32_t kCastMs = 180000;  // to land it before it is lost
  // Orders due sooner than this are only posted while someone is there.
  static constexpr uint32_t kLongOrder = 8 * 60;

  void start(uint32_t minute);

  struct Player {
    const std::string& token;
    const std::string& name;
  };
  using Random = std::function<uint32_t()>;

  // Handles {"do":...}; see act() in shop.cpp for each. Returns null, or the
  // reason it was refused, having changed nothing. `reply` is for this player
  // alone and may stay empty.
  const char* act(const Player& player, JsonObjectConst in, const Moment& now, uint32_t uptime,
                  const Random& random, Stores& stores, Report& report, JsonObject reply);

  // Ten minutes of trip time, which `now` is the start of.
  void step(uint32_t seed, uint32_t number, const Moment& now, bool present, Stores& stores,
            Report& report);

  void describe(const std::string& token, const Stores& stores, JsonObject out) const;
  void save(JsonObject out) const;
  bool restore(JsonObjectConst in);

  int level(Gear gear) const { return levels_[gear]; }
  static int maxLevel(Gear gear);
  int upgradePrice(Gear gear) const;  // 0 at the top level
  // How much of that the camp's wood pays, a dollar each.
  int upgradeWood(Gear gear, const Stores& stores) const;
  void addBait(int bait, int count);  // worms never need any
  // Picks something nobody has worked out yet about a fish they have landed.
  // Returns false if there is nothing left.
  bool unknown(Chance& chance, int& fish, int& fact) const;
  // Writes it in the book, and returns it in words.
  std::string tell(int fish, int fact);
  // The biggest of each fish landed: {"title":"14.2 lb pike","names":"Ann"}.
  void describeRecords(JsonArray out) const;
  int room() const;                   // in the stockroom
  int held(const Stores& stores) const;

 private:
  struct Record {
    int weight = 0;
    std::string token;
    std::string name;
  };
  struct Order {
    uint32_t id;
    int who;  // which customer
    int fish;
    int count;
    int pay;
    uint32_t due;
  };
  // A line in the water. Not saved: a power cut loses the bite, not the bait.
  struct Cast {
    uint32_t id;
    std::string token;
    std::string name;
    Tackle tackle;
    Moment moment;
    int fish;
    int weight;
    uint32_t uptime;
  };
  // The last thing each player caught, in case the answer got lost on the way.
  struct Outcome {
    std::string token;
    uint32_t cast;
    std::string json;
  };

  const char* cast(const Player& player, JsonObjectConst in, const Moment& now, uint32_t uptime,
                   const Random& random, JsonObject reply);
  const char* pullIn(const Player& player, JsonObjectConst in, const Random& random,
                     Stores& stores, Report& report, JsonObject reply);
  void land(const Player& player, const Cast& cast, const Random& random, Stores& stores,
            Report& report, JsonObject reply);
  void loseCast(size_t index);
  int baitLeft(int bait) const;
  void postOrder(uint32_t due, int count, int who, int fish, int percent);

  std::array<int, kGears> levels_{};
  std::array<int, kBaits> bait_{};  // worms never run out
  std::array<int, kFish> shelf_{};
  std::array<int, kFish> price_{};  // 0 low, 1 fair, 2 high
  std::array<int, kFish> caught_{};
  std::array<int, kFish> known_{};  // bits of Fact
  std::array<Record, kFish> records_;
  std::vector<Order> orders_;
  uint32_t nextOrder_ = 1;
  int soldToday_ = 0;
  int earnedToday_ = 0;
  bool everSold_ = false;

  std::vector<Cast> casts_;
  std::vector<Outcome> outcomes_;
};
