#include "world/shop.h"

#include <algorithm>
#include <cstring>

#include "world/chance.h"

namespace {

constexpr uint32_t kShopLuck = 2;  // keeps this apart from other uses of the seed

// What it costs to reach each level from the one before.
const std::vector<int> kPrices[Shop::kGears] = {
    {15, 30, 55, 80},  // rod
    {20, 40, 70},      // stockroom
    {25, 50, 75},      // boat: the rocks, deep water, the island
};
const char* const kGearNames[Shop::kGears][5] = {
    {"", "a steadier rod", "a graphite rod", "a lake rod", "a sturgeon rod"},
    {"", "more shelves", "an ice room", "a back room", ""},
    {"", "a rowboat", "an anchor for deep water", "an outboard motor", ""},
};
constexpr int kRoom[] = {12, 20, 32, 50};

constexpr int kPack = 5;
constexpr int kPackPrice[kBaits] = {0, 4, 7, 10, 18};
constexpr int kMaxBait = 95;

constexpr int kPricePercent[] = {75, 100, 130};
constexpr int kBuysPercent[] = {95, 60, 22};  // how many customers accept it

const char* const kCustomers[] = {"Marge", "Old Pete", "The camp cook", "Doris", "Ranger Lou", "The Hendersons", "Skip", "Aunt Vi"};
constexpr int kCustomerCount = sizeof kCustomers / sizeof *kCustomers;

std::string pounds(int tenths) {
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " lb";
}

std::string countOf(int count, int fish) {
  return std::to_string(count) + " " + (count == 1 ? kLake[fish].name : kLake[fish].plural);
}

// Reads a whole number from 0 up to, not including, `limit`. Returns false if
// it isn't one.
bool readIndex(JsonVariantConst in, int limit, int& out) {
  if (!in.is<int>() || in.as<int>() < 0 || in.as<int>() >= limit) return false;
  out = in;
  return true;
}

int shelfPrice(int fish, int level) {
  return std::max(1, (kLake[fish].price * kPricePercent[level] + 50) / 100);
}

template <size_t N>
void writeAll(const std::array<int, N>& from, JsonArray out) {
  for (int value : from) out.add(value);
}

// A save from before something was added is shorter, and the rest stays 0.
template <size_t N>
bool readAll(JsonVariantConst in, int max, std::array<int, N>& to) {
  if (!in.is<JsonArrayConst>() || in.size() > N) return false;
  for (size_t i = 0; i < in.size(); i++) {
    if (!in[i].is<int>() || in[i].as<int>() < 0 || in[i].as<int>() > max) return false;
    to[i] = in[i];
  }
  return true;
}

}  // namespace

int cheapestFish(const std::array<int, kFish>& fish, int price) {
  int best = -1;
  for (int i = 0; i < kFish; i++) {
    if (fish[i] > 0 && kLake[i].price >= price && (best < 0 || kLake[i].price < kLake[best].price)) best = i;
  }
  return best;
}

void Shop::start(uint32_t minute) {
  *this = Shop();
  price_.fill(1);
  bait_[kCorn] = kPack;
  // Something to do in the first ten minutes.
  postOrder(minute + 300, 2, 0, 0, 200);
}

int Shop::maxLevel(Gear gear) { return static_cast<int>(kPrices[gear].size()); }

int Shop::upgradePrice(Gear gear) const {
  return levels_[gear] < maxLevel(gear) ? kPrices[gear][levels_[gear]] : 0;
}

int Shop::upgradeWood(Gear gear, const Stores& stores) const {
  return stores.carpentry ? std::min(stores.wood, upgradePrice(gear) / 4) : 0;
}

void Shop::addBait(int bait, int count) {
  if (bait != kWorm) bait_[bait] = std::min(kMaxBait, bait_[bait] + count);
}

bool Shop::unknown(Chance& chance, int& fish, int& fact) const {
  std::vector<int> left;
  for (int i = 0; i < kFish * kFacts; i++) {
    if (caught_[i / kFacts] && !(known_[i / kFacts] >> i % kFacts & 1)) left.push_back(i);
  }
  if (left.empty()) return false;
  int pick = left[chance.below(static_cast<int>(left.size()))];
  fish = pick / kFacts;
  fact = pick % kFacts;
  return true;
}

std::string Shop::tell(int index, int fact) {
  static const char* const kSpotNames[] = {"by the dock", "in the reeds", "around the rocks", "off the island"};
  static const char* const kDepthNames[] = {"in shallow water", "at middling depth", "in deep water"};
  static const char* const kTimeNames[] = {"at any hour", "best by day", "best at night"};
  static const char* const kBaitNames[] = {"worms", "corn", "minnows", "crayfish", "fireflies"};
  static const char* const kWeatherNames[] = {"clear skies", "clouds", "rain", "wind", "fog"};
  known_[index] |= 1 << fact;
  const Fish& fish = kLake[index];
  std::string line = std::string("Look for ") + fish.plural + " ";
  if (fact == kKnowsSpot) return line + kSpotNames[fish.spot] + ".";
  if (fact == kKnowsDepth) return line + kDepthNames[fish.depth] + ".";
  line = fish.plural;
  line[0] = static_cast<char>(line[0] - 'a' + 'A');
  if (fact == kKnowsTime) return line + " bite " + kTimeNames[fish.time] + ".";
  if (fact == kKnowsBait) return line + " can't resist " + kBaitNames[fish.bait] + ".";
  if (fact == kKnowsLikes) return line + " love " + kWeatherNames[static_cast<int>(fish.likes)] + ".";
  return line + " hate " + kWeatherNames[static_cast<int>(fish.hates)] + ".";
}

void Shop::describeRecords(JsonArray out) const {
  for (int i = 0; i < kFish; i++) {
    if (records_[i].weight == 0) continue;
    JsonObject entry = out.add<JsonObject>();
    entry["title"] = pounds(records_[i].weight) + " " + kLake[i].name;
    entry["names"] = records_[i].name;
  }
}

int Shop::room() const { return kRoom[levels_[kStockroom]]; }

int Shop::held(const Stores& stores) const {
  int total = 0;
  for (int i = 0; i < kFish; i++) total += stores.fish[i] + shelf_[i];
  return total;
}

int Shop::baitLeft(int bait) const {
  if (bait == kWorm) return kMaxBait;
  int out = 0;
  for (const Cast& cast : casts_) out += cast.tackle.bait == bait;
  return bait_[bait] - out;
}

void Shop::postOrder(uint32_t due, int count, int who, int fish, int percent) {
  int pay = (kLake[fish].price * count * percent + 99) / 100;
  orders_.push_back({nextOrder_++, who, fish, count, pay, due});
}

// Each action names the result it wants, so doing it twice does nothing more:
//   {"do":"cast","spot":0,"depth":1,"bait":0}   reply "cast": the line is out
//   {"do":"pull","cast":77,"landed":true}       reply "catch": how it ended
//   {"do":"shelf","fish":3,"count":5}           how many are for sale
//   {"do":"price","fish":3,"level":2}           0 low, 1 fair, 2 high
//   {"do":"bait","bait":2,"from":5}             buy a pack, if there are still 5
//   {"do":"upgrade","gear":0,"level":2}
//   {"do":"fill","order":9}
const char* Shop::act(const Player& player, JsonObjectConst in, const Moment& now, uint32_t uptime,
                      const Random& random, Stores& stores, Report& report, JsonObject reply) {
  const char* what = in["do"] | "";
  auto is = [what](const char* name) { return strcmp(what, name) == 0; };
  if (is("cast")) return cast(player, in, now, uptime, random, reply);
  if (is("pull")) return pullIn(player, in, random, stores, report, reply);

  int fish = 0;
  if (is("shelf")) {
    if (!readIndex(in["fish"], kFish, fish) || !in["count"].is<int>()) return "bad_message";
    int total = stores.fish[fish] + shelf_[fish];
    shelf_[fish] = std::clamp(in["count"].as<int>(), 0, total);
    stores.fish[fish] = total - shelf_[fish];
    return nullptr;
  }
  if (is("price")) {
    int level = 0;
    if (!readIndex(in["fish"], kFish, fish) || !readIndex(in["level"], 3, level)) return "bad_message";
    price_[fish] = level;
    return nullptr;
  }
  if (is("bait")) {
    int bait = 0;
    if (!readIndex(in["bait"], kBaits, bait) || bait == kWorm) return "bad_message";
    if (in["from"] != bait_[bait]) return nullptr;  // someone else just bought or used some
    if (bait_[bait] + kPack > kMaxBait) return "enough";
    if (stores.money < kPackPrice[bait]) return "no_money";
    stores.money -= kPackPrice[bait];
    bait_[bait] += kPack;
    return nullptr;
  }
  if (is("upgrade")) {
    int index = 0;
    if (!readIndex(in["gear"], kGears, index) || !in["level"].is<int>()) return "bad_message";
    Gear gear = static_cast<Gear>(index);
    int wanted = in["level"];
    if (wanted <= levels_[gear]) return nullptr;
    if (wanted != levels_[gear] + 1 || wanted > maxLevel(gear)) return "bad_message";
    int wood = upgradeWood(gear, stores);
    int price = upgradePrice(gear) - wood;
    if (stores.money < price) return "no_money";
    stores.money -= price;
    stores.wood -= wood;
    levels_[gear] = wanted;
    std::string line = player.name + " bought " + kGearNames[gear][wanted] + " for $" + std::to_string(price) + ".";
    report.journal.push_back(line);
    report.news.push_back(line);
    return nullptr;
  }
  if (is("fill")) {
    auto order = std::find_if(orders_.begin(), orders_.end(),
                              [&](const Order& other) { return in["order"] == other.id; });
    if (order == orders_.end()) return "order_gone";
    int& cooler = stores.fish[order->fish];
    int& shelf = shelf_[order->fish];
    if (cooler + shelf < order->count) return "no_fish";
    int fromCooler = std::min(cooler, order->count);
    cooler -= fromCooler;
    shelf -= order->count - fromCooler;
    stores.money += order->pay;
    std::string line = player.name + " filled an order: " + countOf(order->count, order->fish) + " for $" + std::to_string(order->pay) + ".";
    report.journal.push_back(line);
    report.news.push_back(line);
    orders_.erase(order);
    report.deeds[kFilled]++;
    return nullptr;
  }
  return "bad_message";
}

const char* Shop::cast(const Player& player, JsonObjectConst in, const Moment& now, uint32_t uptime,
                       const Random& random, JsonObject reply) {
  int spot = 0, depth = 0, bait = 0;
  if (!readIndex(in["spot"], kSpots, spot) || !readIndex(in["depth"], kDepths, depth) ||
      !readIndex(in["bait"], kBaits, bait)) {
    return "bad_message";
  }
  int boat = levels_[kBoat];
  if ((spot == kRocks && boat < 1) || (depth == kDeep && boat < 2) || (spot == kIsland && boat < 3)) {
    return "no_boat";
  }
  // One line each. An old one is lost, along with any that were forgotten.
  for (size_t i = casts_.size(); i-- > 0;) {
    if (casts_[i].token == player.token || uptime - casts_[i].uptime > kCastMs) loseCast(i);
  }
  if (baitLeft(bait) <= 0) return "no_bait";

  Tackle tackle = {static_cast<Spot>(spot), static_cast<Depth>(depth), static_cast<Bait>(bait)};
  int total = 0;
  for (const Fish& fish : kLake) total += biteWeight(fish, tackle, now);
  int roll = static_cast<int>(random() % static_cast<uint32_t>(total));
  int fish = 0;
  while (roll >= biteWeight(kLake[fish], tackle, now)) roll -= biteWeight(kLake[fish++], tackle, now);

  // Mostly small ones: the average is a third of the way up.
  int percent = static_cast<int>(random() % 101);
  int size = percent * percent / 100;
  const Fish& hooked = kLake[fish];
  int weight = hooked.min + (hooked.max - hooked.min) * size / 100;
  int pull = std::clamp(hooked.fight * 14 + size / 5 - levels_[kRod] * 9, 5, 95);

  casts_.push_back({random() | 1, player.token, player.name, tackle, now, fish, weight, uptime});
  reply["t"] = "cast";
  reply["cast"] = casts_.back().id;
  reply["pull"] = pull;                   // 5 to 95, which is all the phone needs
  reply["wait"] = 1500 + random() % 4000;  // ms until it bites
  return nullptr;
}

// The bait is gone however it ended.
void Shop::loseCast(size_t index) {
  int& bait = bait_[casts_[index].tackle.bait];
  bait = std::max(0, bait - 1);
  casts_.erase(casts_.begin() + index);
}

const char* Shop::pullIn(const Player& player, JsonObjectConst in, const Random& random,
                         Stores& stores, Report& report, JsonObject reply) {
  if (!in["cast"].is<uint32_t>() || !in["landed"].is<bool>()) return "bad_message";
  uint32_t id = in["cast"];
  for (const Outcome& past : outcomes_) {
    if (past.token != player.token || past.cast != id) continue;
    JsonDocument doc;
    deserializeJson(doc, past.json);
    reply.set(doc.as<JsonObjectConst>());
    return nullptr;
  }
  auto found = std::find_if(casts_.begin(), casts_.end(), [&](const Cast& cast) {
    return cast.token == player.token && cast.id == id;
  });
  if (found == casts_.end()) return "cast_gone";
  Cast cast = *found;
  loseCast(found - casts_.begin());

  reply["t"] = "catch";
  reply["cast"] = id;
  reply["landed"] = in["landed"];
  if (in["landed"]) land(player, cast, random, stores, report, reply);

  outcomes_.erase(std::remove_if(outcomes_.begin(), outcomes_.end(),
                                 [&](const Outcome& past) { return past.token == player.token; }),
                  outcomes_.end());
  std::string json;
  serializeJson(reply, json);
  outcomes_.push_back({player.token, id, json});
  if (outcomes_.size() > 16) outcomes_.erase(outcomes_.begin());
  return nullptr;
}

void Shop::land(const Player& player, const Cast& cast, const Random& random, Stores& stores,
                Report& report, JsonObject reply) {
  int fish = cast.fish;
  bool kept = held(stores) < room();
  if (kept) stores.fish[fish]++;
  caught_[fish]++;
  report.deeds[kLanded]++;
  if (cast.moment.night) report.deeds[kLandedAtNight]++;
  reply["fish"] = fish;
  reply["name"] = kLake[fish].name;
  reply["weight"] = cast.weight;
  reply["kept"] = kept;
  reply["first"] = caught_[fish] == 1;

  // Each catch teaches one thing about the fish, if there was one to learn.
  int fresh = factsShown(kLake[fish], cast.tackle, cast.moment) & ~known_[fish];
  if (fresh) {
    int fact = static_cast<int>(random() % kFacts);
    while (!(fresh >> fact & 1)) fact = (fact + 1) % kFacts;
    known_[fish] |= 1 << fact;
    reply["learned"] = fact;
  }

  Record& record = records_[fish];
  if (cast.weight <= record.weight) return;
  std::string line = player.name + " landed a " + pounds(cast.weight) + " " + kLake[fish].name;
  if (record.weight == 0) {
    line += ", the first of the trip.";
  } else if (record.token != player.token) {
    line += ", beating " + record.name + "'s " + pounds(record.weight) + ".";
    reply["beat"] = record.name;
  } else {
    line = "";  // your own record: nice, but not news
  }
  reply["record"] = record.weight > 0;
  if (!line.empty()) {
    report.journal.push_back(line);
    report.news.push_back(line);
  }
  record = {cast.weight, player.token, player.name};
}

void Shop::step(uint32_t seed, uint32_t number, const Moment& now, bool present, Stores& stores,
                Report& report) {
  Chance chance(seed, number, kShopLuck);

  // Customers mostly come by day, and stay home in the rain.
  int roll = chance.below(100);
  int customers = now.night ? roll < 25 : roll < 30 ? 2 : roll < 78 ? 1 : 0;
  if (now.weather == Weather::Rain && customers > 0) customers -= chance.below(100) < 40;
  if (!everSold_ && present) customers = std::max(customers, 1);
  for (int i = 0; i < customers; i++) {
    int kinds = static_cast<int>(std::count_if(shelf_.begin(), shelf_.end(), [](int n) { return n > 0; }));
    if (kinds == 0) break;
    int pick = chance.below(kinds);
    int fish = 0;
    while (shelf_[fish] == 0 || pick-- > 0) fish++;
    if (chance.below(100) >= kBuysPercent[price_[fish]] && everSold_) continue;
    int bought = std::min(shelf_[fish], 1 + (chance.below(100) < 30));
    int paid = bought * shelfPrice(fish, price_[fish]);
    shelf_[fish] -= bought;
    stores.money += paid;
    soldToday_ += bought;
    earnedToday_ += paid;
    everSold_ = true;
  }

  // One line a day, however the day was worked out.
  uint32_t end = now.minute + 10;
  if (end % kDayMinutes == 0 && soldToday_ > 0) {
    report.sold = soldToday_;
    report.earned = earnedToday_;
    soldToday_ = earnedToday_ = 0;
  }

  orders_.erase(std::remove_if(orders_.begin(), orders_.end(),
                               [end](const Order& order) { return order.due <= end; }),
                orders_.end());
  // They only ask for what they have seen here.
  std::vector<int> seen;
  for (int i = 0; i < kFish; i++) {
    if (caught_[i]) seen.push_back(i);
  }
  if (seen.empty() || orders_.size() >= static_cast<size_t>(kOrders) || chance.below(100) >= 30) return;
  int fish = seen[chance.below(static_cast<int>(seen.size()))];
  int who = chance.below(kCustomerCount);
  bool soon = chance.below(100) < 55;
  int extra = chance.below(3);
  int price = kLake[fish].price;
  int bigger = levels_[kStockroom];  // a bigger shop gets bigger orders
  int base = price >= 40 ? 1 : price >= 14 ? 1 + extra / 2 : 2 + extra;
  if (soon) {
    if (!present) return;
    uint32_t due = nextTurn(end);
    if (due < end + 40) due = nextTurn(due);
    postOrder(due, base, who, fish, 210);
  } else {
    postOrder(end + kLongOrder + 60 * chance.below(7), base + (price >= 40 ? 0 : 1 + bigger), who, fish, 180);
  }
}

void Shop::describe(const std::string& token, const Stores& stores, JsonObject out) const {
  out["t"] = "shop";
  JsonArray gears = out["gear"].to<JsonArray>();
  for (int i = 0; i < kGears; i++) {
    Gear gear = static_cast<Gear>(i);
    JsonObject entry = gears.add<JsonObject>();
    entry["level"] = levels_[i];
    if (int price = upgradePrice(gear)) {
      int wood = upgradeWood(gear, stores);
      entry["price"] = price - wood;
      if (wood) entry["wood"] = wood;
      entry["next"] = kGearNames[i][levels_[i] + 1];
    }
  }
  out["room"] = room();
  out["held"] = held(stores);
  JsonArray baits = out["bait"].to<JsonArray>();
  for (int i = 0; i < kBaits; i++) {
    JsonObject entry = baits.add<JsonObject>();
    if (i == kWorm) continue;
    entry["left"] = bait_[i];
    entry["price"] = kPackPrice[i];
  }
  out["pack"] = kPack;

  JsonArray list = out["fish"].to<JsonArray>();
  for (int i = 0; i < kFish; i++) {
    const Fish& fish = kLake[i];
    JsonObject entry = list.add<JsonObject>();
    if (!caught_[i]) continue;  // a surprise until someone lands one
    entry["name"] = fish.name;
    entry["caught"] = caught_[i];
    entry["cooler"] = stores.fish[i];
    entry["shelf"] = shelf_[i];
    entry["level"] = price_[i];
    JsonArray prices = entry["prices"].to<JsonArray>();
    for (int level = 0; level < 3; level++) prices.add(shelfPrice(i, level));
    entry["best"] = records_[i].weight;
    entry["by"] = records_[i].name;
    entry["mine"] = records_[i].token == token;
    if (known_[i] >> kKnowsSpot & 1) entry["spot"] = fish.spot;
    if (known_[i] >> kKnowsDepth & 1) entry["depth"] = fish.depth;
    if (known_[i] >> kKnowsTime & 1) entry["time"] = fish.time;
    if (known_[i] >> kKnowsBait & 1) entry["likesBait"] = fish.bait;
    if (known_[i] >> kKnowsLikes & 1) entry["likes"] = weatherName(fish.likes);
    if (known_[i] >> kKnowsHates & 1) entry["hates"] = weatherName(fish.hates);
  }

  JsonArray orders = out["orders"].to<JsonArray>();
  for (const Order& order : orders_) {
    JsonObject entry = orders.add<JsonObject>();
    entry["id"] = order.id;
    entry["who"] = kCustomers[order.who];
    entry["fish"] = order.fish;
    entry["what"] = countOf(order.count, order.fish);
    entry["count"] = order.count;
    entry["have"] = stores.fish[order.fish] + shelf_[order.fish];
    entry["pay"] = order.pay;
    entry["due"] = order.due;
  }
  JsonArray fishing = out["fishing"].to<JsonArray>();
  for (const Cast& cast : casts_) {
    if (cast.token == token) continue;
    JsonObject entry = fishing.add<JsonObject>();
    entry["name"] = cast.name;
    entry["spot"] = cast.tackle.spot;
  }
}

void Shop::save(JsonObject out) const {
  writeAll(levels_, out["levels"].to<JsonArray>());
  writeAll(bait_, out["bait"].to<JsonArray>());
  writeAll(shelf_, out["shelf"].to<JsonArray>());
  writeAll(price_, out["price"].to<JsonArray>());
  writeAll(caught_, out["caught"].to<JsonArray>());
  writeAll(known_, out["known"].to<JsonArray>());
  JsonArray records = out["records"].to<JsonArray>();
  for (const Record& record : records_) {
    JsonArray entry = records.add<JsonArray>();
    if (record.weight == 0) continue;
    entry.add(record.weight);
    entry.add(record.token);
    entry.add(record.name);
  }
  JsonArray orders = out["orders"].to<JsonArray>();
  for (const Order& order : orders_) {
    JsonArray entry = orders.add<JsonArray>();
    entry.add(order.id);
    entry.add(order.who);
    entry.add(order.fish);
    entry.add(order.count);
    entry.add(order.pay);
    entry.add(order.due);
  }
  out["nextOrder"] = nextOrder_;
  out["sold"] = soldToday_;
  out["earned"] = earnedToday_;
  out["everSold"] = everSold_;
}

bool Shop::restore(JsonObjectConst in) {
  Shop shop;
  shop.price_.fill(1);
  constexpr int kMany = 1000000;
  if (!readAll(in["levels"], kMany, shop.levels_) || !readAll(in["bait"], kMaxBait, shop.bait_) ||
      !readAll(in["shelf"], kMany, shop.shelf_) || !readAll(in["price"], 2, shop.price_) ||
      !readAll(in["caught"], kMany, shop.caught_) || !readAll(in["known"], (1 << kFacts) - 1, shop.known_)) {
    return false;
  }
  for (int i = 0; i < kGears; i++) {
    if (shop.levels_[i] > maxLevel(static_cast<Gear>(i))) return false;
  }
  JsonArrayConst records = in["records"];
  for (size_t i = 0; i < records.size() && i < records_.size(); i++) {
    shop.records_[i] = {records[i][0] | 0, records[i][1] | "", records[i][2] | ""};
  }
  for (JsonArrayConst entry : in["orders"].as<JsonArrayConst>()) {
    Order order = {entry[0] | 0u, 0, 0, entry[3] | 0, entry[4] | 0, entry[5] | 0u};
    if (!readIndex(entry[1], kCustomerCount, order.who) || !readIndex(entry[2], kFish, order.fish) || order.count < 1) {
      return false;
    }
    shop.orders_.push_back(order);
  }
  shop.nextOrder_ = in["nextOrder"] | 1u;
  shop.soldToday_ = in["sold"] | 0;
  shop.earnedToday_ = in["earned"] | 0;
  shop.everSold_ = in["everSold"] | false;
  *this = std::move(shop);
  return true;
}
