#include "world/prizes.h"

#include <algorithm>
#include <cstring>

namespace {

struct Prize {
  const char* name;
  int price;
};
// Drawn in this order by CAMP in web/world/art.js.
const Prize kPrizes[Prizes::kCount] = {
    {"flag", 3},     {"garden gnome", 4}, {"lawn flamingo", 5}, {"string of lights", 6},
    {"hammock", 8},  {"red canoe", 10},   {"carved bear", 12},  {"arcade sign", 16},
};

}  // namespace

int Prizes::earn(uint32_t day, int tokens, Stores& stores) {
  int paid = std::clamp(tokens, 0, left(day));
  if (paid == 0) return 0;
  if (day != day_) earned_ = 0;
  day_ = day;
  earned_ += paid;
  stores.tokens += paid;
  return paid;
}

bool Prizes::handles(const char* what) { return strcmp(what, "prize") == 0; }

const char* Prizes::act(const Shop::Player& player, JsonObjectConst in, Stores& stores, Report& report) {
  int item = in["item"].is<int>() ? in["item"].as<int>() : -1;
  if (item < 0 || item >= kCount) return "bad_message";
  if (have_ >> item & 1) return nullptr;  // someone else just bought it
  if (stores.tokens < kPrizes[item].price) return "no_tokens";
  stores.tokens -= kPrizes[item].price;
  have_ |= 1u << item;
  report.journal.push_back(player.name + " bought the camp a " + kPrizes[item].name + " with arcade tokens.");
  report.news.push_back(report.journal.back());
  return nullptr;
}

void Prizes::describe(uint32_t day, const Stores& stores, JsonObject out) const {
  out["tokens"] = stores.tokens;
  out["tokensLeft"] = left(day);
  JsonArray list = out["prizes"].to<JsonArray>();
  for (int i = 0; i < kCount; i++) {
    JsonObject entry = list.add<JsonObject>();
    entry["name"] = kPrizes[i].name;
    entry["price"] = kPrizes[i].price;
    entry["have"] = (have_ >> i & 1) == 1;
  }
}

void Prizes::save(JsonObject out) const {
  out["day"] = day_;
  out["earned"] = earned_;
  out["have"] = have_;
}

// A trip from before there were tokens has none of this.
void Prizes::restore(JsonObjectConst in) {
  day_ = in["day"] | 0u;
  earned_ = std::clamp(in["earned"] | 0, 0, kDailyTokens);
  have_ = (in["have"] | 0u) & ((1u << kCount) - 1);
}
