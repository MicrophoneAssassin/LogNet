#pragma once

#include <ArduinoJson.h>

#include "world/shop.h"

// Arcade tokens, which the other LogNet games pay, and the decorations for the
// camp that they buy. See "Arcade tokens" in docs/bobtown.md.
class Prizes {
 public:
  static constexpr int kCount = 8;
  // From games, in one Bobtown day, so quick games against a bot aren't a job.
  static constexpr int kDailyTokens = 8;

  // What a finished game pays the camp, with this many people at the table.
  static int worth(int people) { return people > 1 ? 3 : 2; }
  // `day` counts from the start of the trip.
  int left(uint32_t day) const { return day == day_ ? kDailyTokens - earned_ : kDailyTokens; }
  // Adds what the day still has room for, and returns how much that was.
  int earn(uint32_t day, int tokens, Stores& stores);

  // Handles {"do":"prize","item":3}. Returns null, or the reason it was refused.
  const char* act(const Shop::Player& player, JsonObjectConst in, Stores& stores, Report& report);
  static bool handles(const char* what);

  void describe(uint32_t day, const Stores& stores, JsonObject out) const;
  void save(JsonObject out) const;
  void restore(JsonObjectConst in);

 private:
  uint32_t day_ = 0;  // the last one with a payment
  int earned_ = 0;    // on that day
  uint32_t have_ = 0;  // a bit for each decoration
};
