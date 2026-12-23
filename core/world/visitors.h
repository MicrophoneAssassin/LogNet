#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>

#include "world/shop.h"
#include "world/weather.h"

// Travelers who stop at the camp by day, one at a time, with a rumor about the
// lake, a trade, or a quest. A quest that is taken on stays after its visitor
// has gone. Nothing is lost by ignoring any of them. See "Visitors" in
// docs/bobtown.md.
class Visitors {
 public:
  static constexpr uint32_t kStayMinutes = 5 * 60;
  static constexpr uint32_t kQuestMinutes = 12 * 60;

  // Handles {"do":"visit","visitor":7,"choice":0}: take what that visitor offers
  // (0), or send them on their way (1). Returns null, or the reason it was
  // refused, having changed nothing.
  const char* act(const Shop::Player& player, JsonObjectConst in, uint32_t minute, Stores& stores,
                  Shop& shop, Report& report);
  static bool handles(const char* what);

  // Counts what has just been done towards the quest, and pays for it once that
  // is enough.
  void did(Report& report, Stores& stores);

  // Ten minutes of trip time, which `now` is the start of. `kitchen` is whether
  // the camp can cook.
  void step(uint32_t seed, uint32_t number, const Moment& now, bool kitchen, const Shop& shop,
            Report& report);

  void describe(const Stores& stores, JsonObject out) const;
  void save(JsonObject out) const;
  void restore(JsonObjectConst in);

 private:
  enum Kind { kNobody, kRumor, kTrade, kQuest };

  int kind_ = kNobody;
  int which_ = 0;  // in the list of its kind
  uint32_t id_ = 0;  // counts visitors
  uint32_t leaves_ = 0;
  int fish_ = 0, fact_ = 0;  // what a rumor is about
  int lastTrade_ = -1, lastQuest_ = -1;  // so the same one doesn't come twice running

  int quest_ = -1;  // the one taken on, or -1
  int done_ = 0;
  uint32_t due_ = 0;
};
