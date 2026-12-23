#include <unity.h>

#include <algorithm>
#include <cstdio>

#include "../support/fake_host.h"
#include "hub.h"
#include "world/chance.h"

static const std::string ANN = "ann-token-0123456789";
static const std::string BOB = "bob-token-0123456789";

void setUp() {}
void tearDown() {}

// A shop by itself, with repeatable luck.
struct Lake {
  Shop shop;
  Stores stores;
  Chance luck;
  uint32_t seed;
  uint32_t minute = 0;
  uint32_t uptime = 0;
  std::vector<std::string> journal;
  int soldInLines = 0;
  JsonDocument reply;

  explicit Lake(uint32_t seed = 1) : luck(seed, 0, 99), seed(seed) { shop.start(0); }

  std::string act(const std::string& json, const std::string& token = ANN, const std::string& name = "Ann") {
    JsonDocument in;
    deserializeJson(in, json);
    Report report;
    reply.clear();
    const char* refused = shop.act({token, name}, in.as<JsonObjectConst>(), momentAt(seed, minute), uptime,
                                   [this] { return luck.next(); }, stores, report, reply.to<JsonObject>());
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
    return refused ? refused : "";
  }
  void step(bool present) {
    Report report;
    shop.step(seed, minute / 10 + 1, momentAt(seed, minute), present, stores, report);
    soldInLines += report.sold;
    minute += 10;
  }
  std::string cast(int spot, int depth, int bait, const std::string& token = ANN) {
    return act("{\"do\":\"cast\",\"spot\":" + std::to_string(spot) + ",\"depth\":" + std::to_string(depth) +
               ",\"bait\":" + std::to_string(bait) + "}", token);
  }
  std::string pull(uint32_t id, bool landed, const std::string& token = ANN, const std::string& name = "Ann") {
    return act("{\"do\":\"pull\",\"cast\":" + std::to_string(id) + ",\"landed\":" + (landed ? "true" : "false") + "}", token, name);
  }
  // Returns which fish it was.
  int land(int spot = 0, int depth = 0, int bait = 0) {
    TEST_ASSERT_EQUAL_STRING("", cast(spot, depth, bait).c_str());
    TEST_ASSERT_EQUAL_STRING("", pull(reply["cast"], true).c_str());
    return reply["fish"];
  }
  JsonDocument view(const std::string& token = ANN) {
    JsonDocument doc;
    shop.describe(token, stores, doc.to<JsonObject>());
    return doc;
  }
  std::string saved() const {
    JsonDocument doc;
    shop.save(doc.to<JsonObject>());
    std::string out;
    serializeJson(doc, out);
    return out + std::to_string(stores.money) + "/" + std::to_string(shop.held(stores));
  }
};

// --- Fishing ---------------------------------------------------------------------

void test_a_cast_pays_once() {
  Lake lake;
  lake.cast(0, 0, 0);
  uint32_t id = lake.reply["cast"];
  TEST_ASSERT_TRUE(lake.reply["fish"].isNull());  // a surprise until it's landed
  lake.pull(id, true);
  std::string first = lake.reply.as<std::string>();
  std::string before = lake.saved();
  TEST_ASSERT_EQUAL(1, lake.shop.held(lake.stores));
  // The answer was lost, so the phone asks again.
  TEST_ASSERT_EQUAL_STRING("", lake.pull(id, true).c_str());
  TEST_ASSERT_EQUAL_STRING(first.c_str(), lake.reply.as<std::string>().c_str());
  TEST_ASSERT_EQUAL_STRING(before.c_str(), lake.saved().c_str());
  TEST_ASSERT_EQUAL_STRING("cast_gone", lake.pull(id + 2, true).c_str());
  TEST_ASSERT_EQUAL_STRING("cast_gone", lake.pull(id, true, BOB).c_str());
}

void test_bait_is_used_once_the_cast_is_over() {
  Lake lake;
  TEST_ASSERT_EQUAL(5, lake.view()["bait"][1]["left"].as<int>());
  std::string before = lake.saved();
  lake.cast(0, 0, 1);
  TEST_ASSERT_EQUAL_STRING(before.c_str(), lake.saved().c_str());  // a power cut now gives it back
  lake.pull(lake.reply["cast"], false);
  TEST_ASSERT_EQUAL(4, lake.view()["bait"][1]["left"].as<int>());
  // Casting again without pulling in loses the first.
  lake.cast(0, 0, 1);
  lake.cast(0, 0, 1);
  TEST_ASSERT_EQUAL(3, lake.view()["bait"][1]["left"].as<int>());
}

void test_two_people_cannot_share_the_last_bait() {
  Lake lake;
  for (int i = 0; i < 4; i++) lake.land(0, 0, 1);
  TEST_ASSERT_EQUAL_STRING("", lake.cast(0, 0, 1).c_str());
  TEST_ASSERT_EQUAL_STRING("no_bait", lake.cast(0, 0, 1, BOB).c_str());
  TEST_ASSERT_EQUAL_STRING("", lake.cast(0, 0, 0, BOB).c_str());
}

void test_boat_opens_the_lake() {
  Lake lake;
  lake.stores.money = 10000;
  TEST_ASSERT_EQUAL_STRING("no_boat", lake.cast(kRocks, 0, 0).c_str());
  lake.act("{\"do\":\"upgrade\",\"gear\":2,\"level\":1}");
  TEST_ASSERT_EQUAL_STRING("", lake.cast(kRocks, 0, 0).c_str());
  TEST_ASSERT_EQUAL_STRING("no_boat", lake.cast(kDock, kDeep, 0).c_str());
  lake.act("{\"do\":\"upgrade\",\"gear\":2,\"level\":2}");
  TEST_ASSERT_EQUAL_STRING("", lake.cast(kDock, kDeep, 0).c_str());
  TEST_ASSERT_EQUAL_STRING("no_boat", lake.cast(kIsland, 0, 0).c_str());
  lake.act("{\"do\":\"upgrade\",\"gear\":2,\"level\":3}");
  TEST_ASSERT_EQUAL_STRING("", lake.cast(kIsland, 0, 0).c_str());
}

void test_every_fish_can_be_caught_and_prefers_its_likes() {
  for (const Fish& fish : kLake) {
    Moment night = {70, true, fish.likes}, day = {10, false, fish.likes};
    Tackle right = {fish.spot, fish.depth, fish.bait};
    const Moment& now = fish.time == 2 ? night : day;
    int total = 0;
    for (const Fish& other : kLake) total += biteWeight(other, right, now);
    int percent = 100 * biteWeight(fish, right, now) / total;
    if (percent < 10) printf("%s bites only %d%% of the time\n", fish.name, percent);
    TEST_ASSERT_GREATER_OR_EQUAL(10, percent);
  }
  // Something bites everywhere, always.
  for (int at = 0; at < kSpots * kDepths * kBaits * 2 * kWeathers; at++) {
    Tackle tackle = {Spot(at % 4), Depth(at / 4 % 3), Bait(at / 12 % 5)};
    Moment now = {0, at / 60 % 2 == 1, Weather(at / 120)};
    int total = 0;
    for (const Fish& fish : kLake) total += biteWeight(fish, tackle, now);
    TEST_ASSERT_GREATER_THAN(0, total);
  }
}

void test_catches_teach_what_a_fish_likes() {
  Lake lake;
  lake.stores.money = 10000;
  lake.act("{\"do\":\"upgrade\",\"gear\":1,\"level\":1}");
  int learned = 0;
  for (int i = 0; i < 12; i++) {
    lake.land();
    learned += !lake.reply["learned"].isNull();
  }
  TEST_ASSERT_GREATER_THAN(2, learned);
  JsonDocument view = lake.view();
  for (int i = 0; i < kFish; i++) {
    if (view["fish"][i]["caught"].isNull()) TEST_ASSERT_TRUE(view["fish"][i]["name"].isNull());
    if (!view["fish"][i]["spot"].isNull()) TEST_ASSERT_EQUAL(kLake[i].spot, view["fish"][i]["spot"].as<int>());
  }
}

void test_records_name_who_they_beat() {
  Lake lake;
  int beaten = 0;
  for (int i = 0; i < 60; i++) {
    const std::string& token = i % 2 ? BOB : ANN;
    lake.cast(0, 0, 0, token);
    lake.pull(lake.reply["cast"], true, token, i % 2 ? "Bob" : "Ann");
    beaten += !lake.reply["beat"].isNull();
  }
  TEST_ASSERT_GREATER_THAN(0, beaten);
  int lines = 0;
  for (const std::string& line : lake.journal) lines += line.find(", beating ") != std::string::npos;
  TEST_ASSERT_EQUAL(beaten, lines);
}

void test_full_shop_lets_fish_go() {
  Lake lake;
  for (int i = 0; i < 12; i++) lake.land();
  TEST_ASSERT_TRUE(lake.reply["kept"].as<bool>());
  lake.land();
  TEST_ASSERT_FALSE(lake.reply["kept"].as<bool>());
  TEST_ASSERT_EQUAL(12, lake.shop.held(lake.stores));
}

// --- Selling ------------------------------------------------------------------------

void test_shelving_names_the_result() {
  Lake lake;
  lake.stores.fish[1] = 5;
  lake.act("{\"do\":\"shelf\",\"fish\":1,\"count\":3}");
  lake.act("{\"do\":\"shelf\",\"fish\":1,\"count\":3}");
  TEST_ASSERT_EQUAL(2, lake.stores.fish[1]);
  lake.act("{\"do\":\"shelf\",\"fish\":1,\"count\":99}");
  TEST_ASSERT_EQUAL(0, lake.stores.fish[1]);
  lake.act("{\"do\":\"shelf\",\"fish\":1,\"count\":-4}");
  TEST_ASSERT_EQUAL(5, lake.stores.fish[1]);
}

void test_first_sale_comes_at_once() {
  for (uint32_t seed = 1; seed < 50; seed++) {
    Lake lake(seed);
    lake.stores.fish[0] = 1;
    lake.act("{\"do\":\"shelf\",\"fish\":0,\"count\":1}");
    lake.step(true);
    TEST_ASSERT_EQUAL(3, lake.stores.money);
  }
}

void test_prices_trade_speed_for_profit() {
  int sold[3] = {}, money[3] = {};
  for (uint32_t seed = 1; seed <= 100; seed++) {
    for (int level = 0; level < 3; level++) {
      Lake lake(seed);
      lake.stores.fish[7] = 50;
      lake.act("{\"do\":\"shelf\",\"fish\":7,\"count\":50}");
      lake.act("{\"do\":\"price\",\"fish\":7,\"level\":" + std::to_string(level) + "}");
      for (int i = 0; i < 48; i++) lake.step(false);
      sold[level] += 50 - lake.shop.held(lake.stores);
      money[level] += lake.stores.money;
    }
  }
  printf("sold in 8 h: low %d, fair %d, high %d\n", sold[0] / 100, sold[1] / 100, sold[2] / 100);
  TEST_ASSERT_GREATER_THAN(sold[1], sold[0]);
  TEST_ASSERT_GREATER_THAN(sold[2], sold[1]);
  TEST_ASSERT_GREATER_THAN(money[0] / sold[0], money[1] / sold[1]);
  TEST_ASSERT_GREATER_THAN(money[1] / sold[1], money[2] / sold[2]);
}

void test_orders() {
  Lake lake;
  JsonDocument view = lake.view();
  TEST_ASSERT_EQUAL(1, view["orders"].size());
  std::string fill = "{\"do\":\"fill\",\"order\":" + view["orders"][0]["id"].as<std::string>() + "}";
  lake.stores.fish[0] = 1;
  TEST_ASSERT_EQUAL_STRING("no_fish", lake.act(fill).c_str());
  lake.stores.fish[0] = 3;
  lake.act("{\"do\":\"shelf\",\"fish\":0,\"count\":2}");  // it takes from both
  TEST_ASSERT_EQUAL_STRING("", lake.act(fill).c_str());
  TEST_ASSERT_EQUAL(12, lake.stores.money);
  TEST_ASSERT_EQUAL(1, lake.shop.held(lake.stores));
  TEST_ASSERT_EQUAL_STRING("order_gone", lake.act(fill).c_str());
  TEST_ASSERT_EQUAL(12, lake.stores.money);
}

void test_short_orders_need_someone_there() {
  for (bool present : {false, true}) {
    int soon = 0, all = 0;
    for (uint32_t seed = 1; seed < 40; seed++) {
      Lake lake(seed);
      lake.land();
      uint32_t newest = 1;
      for (int i = 0; i < 150; i++) {
        lake.step(present);
        JsonDocument view = lake.view();
        TEST_ASSERT_LESS_OR_EQUAL(3, view["orders"].size());
        for (JsonObject order : view["orders"].as<JsonArray>()) {
          uint32_t due = order["due"];
          TEST_ASSERT_GREATER_THAN(lake.minute, due);
          if (order["id"].as<uint32_t>() <= newest) continue;
          newest = order["id"];
          all++;
          soon += due < lake.minute + Shop::kLongOrder;
          TEST_ASSERT_GREATER_OR_EQUAL(lake.minute + 40, due);
        }
      }
    }
    TEST_ASSERT_GREATER_THAN(50, all);
    if (present) TEST_ASSERT_GREATER_THAN(50, soon);
    else TEST_ASSERT_EQUAL(0, soon);
  }
}

void test_upgrades_name_the_result() {
  Lake lake;
  const std::string rod2 = "{\"do\":\"upgrade\",\"gear\":0,\"level\":1}";
  TEST_ASSERT_EQUAL_STRING("no_money", lake.act(rod2).c_str());
  lake.stores.money = 1000;
  TEST_ASSERT_EQUAL_STRING("bad_message", lake.act("{\"do\":\"upgrade\",\"gear\":0,\"level\":2}").c_str());
  lake.act(rod2);
  int left = lake.stores.money;
  TEST_ASSERT_EQUAL_STRING("", lake.act(rod2).c_str());
  TEST_ASSERT_EQUAL(left, lake.stores.money);
  TEST_ASSERT_EQUAL(1, lake.journal.size());
}

void test_buying_bait() {
  Lake lake;
  const std::string buy = "{\"do\":\"bait\",\"bait\":2,\"from\":0}";
  TEST_ASSERT_EQUAL_STRING("no_money", lake.act(buy).c_str());
  lake.stores.money = 100;
  lake.act(buy);
  lake.act(buy);  // the same tap again
  TEST_ASSERT_EQUAL(93, lake.stores.money);
  TEST_ASSERT_EQUAL(5, lake.view()["bait"][2]["left"].as<int>());
}

void test_nonsense_is_refused_and_changes_nothing() {
  Lake lake;
  lake.stores.money = 500;
  lake.land();
  std::string before = lake.saved();
  for (const char* text : {"{}", "{\"do\":\"dance\"}", "{\"do\":5}", "{\"do\":\"cast\"}",
                           "{\"do\":\"cast\",\"spot\":4,\"depth\":0,\"bait\":0}",
                           "{\"do\":\"cast\",\"spot\":0,\"depth\":-1,\"bait\":0}",
                           "{\"do\":\"cast\",\"spot\":\"0\",\"depth\":0,\"bait\":0}",
                           "{\"do\":\"pull\",\"cast\":1}", "{\"do\":\"pull\",\"cast\":-1,\"landed\":true}",
                           "{\"do\":\"shelf\",\"fish\":12,\"count\":1}", "{\"do\":\"shelf\",\"fish\":0}",
                           "{\"do\":\"price\",\"fish\":0,\"level\":3}", "{\"do\":\"bait\",\"bait\":0,\"from\":0}",
                           "{\"do\":\"upgrade\",\"gear\":3,\"level\":1}", "{\"do\":\"upgrade\",\"gear\":0}"}) {
    TEST_ASSERT_EQUAL_STRING_MESSAGE("bad_message", lake.act(text).c_str(), text);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), lake.saved().c_str());
}

// --- Whole trips -----------------------------------------------------------------------

void test_catching_up_matches_single_steps() {
  Lake many;
  many.stores.fish = {5, 3, 0, 0, 0, 2};
  for (int i : {0, 1, 5}) many.act("{\"do\":\"shelf\",\"fish\":" + std::to_string(i) + ",\"count\":9}");
  many.land();
  Lake saved = many;
  for (int i = 0; i < 72; i++) many.step(false);
  for (int i = 0; i < 72; i++) {
    // Pulling the plug before every step changes nothing.
    JsonDocument doc;
    saved.shop.save(doc.to<JsonObject>());
    saved.shop = Shop();
    TEST_ASSERT_TRUE(saved.shop.restore(doc.as<JsonObjectConst>()));
    saved.step(false);
  }
  TEST_ASSERT_EQUAL_STRING(many.saved().c_str(), saved.saved().c_str());
  TEST_ASSERT_GREATER_THAN(0, many.soldInLines);
  TEST_ASSERT_EQUAL(many.soldInLines, saved.soldInLines);
}

void test_damaged_shop_is_refused() {
  Lake lake;
  JsonDocument good;
  lake.shop.save(good.to<JsonObject>());
  auto refused = [&](const char* key, const char* value) {
    JsonDocument doc = good, bad;
    deserializeJson(bad, value);
    doc[key] = bad;
    Shop shop;
    return !shop.restore(doc.as<JsonObjectConst>());
  };
  TEST_ASSERT_FALSE(refused("extra", "1"));
  TEST_ASSERT_FALSE(refused("caught", "[1,2]"));  // from before there were more fish
  TEST_ASSERT_TRUE(refused("levels", "[9,0,0]"));
  TEST_ASSERT_TRUE(refused("bait", "null"));
  TEST_ASSERT_TRUE(refused("shelf", "[-1]"));
  TEST_ASSERT_TRUE(refused("price", "[3]"));
  TEST_ASSERT_TRUE(refused("orders", "[[1,0,12,1,5,50]]"));
}

// Plays whole trips the way people might, about one cast a minute, and says
// when each upgrade comes. Prices are tuned against this.
struct Session {
  int hour;
  int minutes;
};

struct Trip {
  double upgrades[10];  // the hour each came, or 999
  int earned;
};

Trip playTrip(uint32_t seed, const std::vector<Session>& sessions, int hours) {
  Lake lake(seed);
  Trip trip;
  std::fill(std::begin(trip.upgrades), std::end(trip.upgrades), 999.0);
  int bought = 0, spent = 0;
  for (int minute = 0; minute < hours * 60; minute++) {
    lake.minute = minute;
    bool present = false;
    for (const Session& s : sessions) present |= minute >= s.hour * 60 && minute < s.hour * 60 + s.minutes;
    if (present) {
      // Picks the best of a few ideas, as someone who half knows the fish would.
      Moment now = momentAt(seed, minute);
      Tackle best{kDock, kShallow, kWorm};
      double bestWorth = -1;
      JsonDocument view = lake.view();
      for (int i = 0; i < 5; i++) {
        Tackle idea = {Spot(lake.luck.below(4)), Depth(lake.luck.below(3)), Bait(lake.luck.below(5))};
        int boat = lake.shop.level(Shop::kBoat);
        if ((idea.spot == kRocks && boat < 1) || (idea.depth == kDeep && boat < 2) || (idea.spot == kIsland && boat < 3)) continue;
        if (idea.bait != kWorm && view["bait"][int(idea.bait)]["left"].as<int>() == 0) {
          if (lake.stores.money < 4 * view["bait"][int(idea.bait)]["price"].as<int>()) continue;
          int cost = lake.stores.money;
          lake.act("{\"do\":\"bait\",\"bait\":" + std::to_string(idea.bait) + ",\"from\":0}");
          spent += cost - lake.stores.money;
        }
        double worth = 0, total = 0;
        for (const Fish& fish : kLake) {
          worth += biteWeight(fish, idea, now) * fish.price;
          total += biteWeight(fish, idea, now);
        }
        if (worth / total > bestWorth) bestWorth = worth / total, best = idea;
      }
      if (lake.cast(best.spot, best.depth, best.bait).empty()) {
        int pull = lake.reply["pull"];
        lake.pull(lake.reply["cast"], lake.luck.below(1000) < 950 - pull * 6);
      }
      view = lake.view();
      for (JsonObject order : view["orders"].as<JsonArray>()) lake.act("{\"do\":\"fill\",\"order\":" + order["id"].as<std::string>() + "}");
      for (int i = 0; i < kFish; i++) lake.act("{\"do\":\"shelf\",\"fish\":" + std::to_string(i) + ",\"count\":99}");
      int cheapest = -1;
      for (int g = 0; g < Shop::kGears; g++) {
        int price = lake.shop.upgradePrice(Shop::Gear(g));
        if (price && (cheapest < 0 || price < lake.shop.upgradePrice(Shop::Gear(cheapest)))) cheapest = g;
      }
      if (cheapest >= 0 && lake.stores.money >= lake.shop.upgradePrice(Shop::Gear(cheapest))) {
        spent += lake.shop.upgradePrice(Shop::Gear(cheapest));
        lake.act("{\"do\":\"upgrade\",\"gear\":" + std::to_string(cheapest) + ",\"level\":" + std::to_string(lake.shop.level(Shop::Gear(cheapest)) + 1) + "}");
        trip.upgrades[bought++] = minute / 60.0;
      }
    }
    if (minute % 10 == 9) {
      lake.minute = minute - 9;
      lake.step(present);
    }
  }
  trip.earned = lake.stores.money + spent;
  return trip;
}

// The middle result of many trips.
Trip middleTrip(const char* name, const std::vector<Session>& sessions, int hours = 42) {
  constexpr int kTrips = 61;
  std::vector<Trip> trips;
  for (int i = 0; i < kTrips; i++) trips.push_back(playTrip(1000 + i, sessions, hours));
  Trip middle;
  auto median = [&](auto get) {
    std::vector<double> values;
    for (const Trip& trip : trips) values.push_back(get(trip));
    std::nth_element(values.begin(), values.begin() + kTrips / 2, values.end());
    return values[kTrips / 2];
  };
  printf("%-7s", name);
  for (int i = 0; i < 10; i++) {
    middle.upgrades[i] = median([i](const Trip& trip) { return trip.upgrades[i]; });
    if (middle.upgrades[i] < 999) printf(" %5.1f", middle.upgrades[i]);
    else printf("     -");
  }
  middle.earned = static_cast<int>(median([](const Trip& trip) { return double(trip.earned); }));
  printf("   $%d\n", middle.earned);
  return middle;
}

// Friday 6 pm is hour 0, so Saturday runs from 6 to 30 and Sunday noon is 42.
void test_pacing_of_a_weekend() {
  printf("hour each upgrade comes, and money earned\n");
  Trip light = middleTrip("light", {{0, 20}, {16, 10}, {25, 15}, {38, 10}});
  Trip normal = middleTrip("normal", {{0, 30}, {3, 15}, {14, 10}, {19, 20}, {25, 25}, {27, 10}, {38, 15}});
  Trip heavy = middleTrip("heavy", {{0, 50}, {3, 30}, {14, 30}, {18, 40}, {22, 30}, {25, 60}, {38, 40}});
  // Everyone gets something on Friday, and a light weekend still gets somewhere.
  TEST_ASSERT_TRUE(light.upgrades[0] < 1);
  TEST_ASSERT_TRUE(light.upgrades[4] < 42);
  // Most of them on Saturday, the last on Sunday morning.
  TEST_ASSERT_TRUE(normal.upgrades[0] < 0.5);
  TEST_ASSERT_TRUE(normal.upgrades[6] < 30);
  TEST_ASSERT_TRUE(normal.upgrades[9] < 42);
  TEST_ASSERT_TRUE(normal.upgrades[9] > 26);
  // Even playing a lot doesn't use it all up before Saturday evening.
  TEST_ASSERT_TRUE(heavy.upgrades[9] > 20);
}

// --- In the hub ----------------------------------------------------------------------------

struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;
  Fixture() {
    host.nextRandom = 7;
    hub = std::make_unique<Hub>(host);
    join();
  }
  void join() {
    host.sent.clear();
    int client = 1;
    for (const auto& who : {std::make_pair(ANN, "Ann"), std::make_pair(BOB, "Bob")}) {
      hub->connected(client);
      tell(client, "{\"t\":\"hello\",\"token\":\"" + who.first + "\",\"name\":\"" + who.second + "\"}");
      tell(client++, "{\"t\":\"follow\",\"page\":\"shop\"}");
    }
  }
  void tell(uint32_t client, const std::string& text) { hub->message(client, text); }
  void land(uint32_t client) {
    tell(client, "{\"t\":\"do\",\"do\":\"cast\",\"spot\":0,\"depth\":0,\"bait\":0}");
    tell(client, "{\"t\":\"do\",\"do\":\"pull\",\"landed\":true,\"cast\":" + host.last(client, "cast")["cast"].as<std::string>() + "}");
  }
};

void test_everyone_shares_the_shop_and_it_survives_a_restart() {
  Fixture f;
  f.land(1);
  TEST_ASSERT_EQUAL(1, f.host.last(2, "shop")["held"].as<int>());
  TEST_ASSERT_TRUE(f.host.last(2, "catch").isNull());
  TEST_ASSERT_TRUE(f.host.last(1, "news").isNull());  // Ann can see it already
  TEST_ASSERT_EQUAL_STRING("Ann landed", f.host.last(2, "news")["text"].as<std::string>().substr(0, 10).c_str());
  // Bob is mid-cast when the plug is pulled.
  f.tell(2, "{\"t\":\"do\",\"do\":\"cast\",\"spot\":0,\"depth\":0,\"bait\":1}");
  TEST_ASSERT_EQUAL_STRING("Bob", f.host.last(1, "shop")["fishing"][0]["name"]);
  f.hub = std::make_unique<Hub>(f.host);
  f.join();
  JsonDocument shop = f.host.last(2, "shop");
  TEST_ASSERT_EQUAL(1, shop["held"].as<int>());
  TEST_ASSERT_EQUAL(5, shop["bait"][1]["left"].as<int>());
  TEST_ASSERT_EQUAL(0, shop["fishing"].size());
}

void test_refusals_and_strangers() {
  Fixture f;
  f.host.sent.clear();
  f.tell(1, "{\"t\":\"do\",\"do\":\"upgrade\",\"gear\":0,\"level\":1}");
  TEST_ASSERT_EQUAL_STRING("no_money", f.host.last(1, "error")["code"]);
  TEST_ASSERT_FALSE(f.host.last(1, "shop").isNull());
  TEST_ASSERT_EQUAL(0, f.host.sent[2].size());
  f.tell(2, "{\"t\":\"follow\",\"page\":\"\"}");
  f.tell(2, "{\"t\":\"do\",\"do\":\"cast\",\"spot\":0,\"depth\":0,\"bait\":0}");
  TEST_ASSERT_EQUAL_STRING("bad_message", f.host.last(2, "error")["code"]);
}

void test_the_busiest_world_save_is_small() {
  Fixture f;
  for (int i = 0; i < 16; i++) {
    f.hub->connected(10 + i);
    f.tell(10 + i, "{\"t\":\"hello\",\"token\":\"0123456789abcdef0123456789abcd" + std::to_string(10 + i) + "\",\"name\":\"Sixteen letters!\",\"time\":1766400000000}");
  }
  f.land(1);
  size_t size = f.host.files["world"].size();
  // Plus a record by someone else for each of the other fish, and full counts.
  TEST_ASSERT_LESS_THAN(World::kMaxSave / 2, size + kFish * 70 + 300);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_cast_pays_once);
  RUN_TEST(test_bait_is_used_once_the_cast_is_over);
  RUN_TEST(test_two_people_cannot_share_the_last_bait);
  RUN_TEST(test_boat_opens_the_lake);
  RUN_TEST(test_every_fish_can_be_caught_and_prefers_its_likes);
  RUN_TEST(test_catches_teach_what_a_fish_likes);
  RUN_TEST(test_records_name_who_they_beat);
  RUN_TEST(test_full_shop_lets_fish_go);
  RUN_TEST(test_shelving_names_the_result);
  RUN_TEST(test_first_sale_comes_at_once);
  RUN_TEST(test_prices_trade_speed_for_profit);
  RUN_TEST(test_orders);
  RUN_TEST(test_short_orders_need_someone_there);
  RUN_TEST(test_upgrades_name_the_result);
  RUN_TEST(test_buying_bait);
  RUN_TEST(test_nonsense_is_refused_and_changes_nothing);
  RUN_TEST(test_catching_up_matches_single_steps);
  RUN_TEST(test_damaged_shop_is_refused);
  RUN_TEST(test_pacing_of_a_weekend);
  RUN_TEST(test_everyone_shares_the_shop_and_it_survives_a_restart);
  RUN_TEST(test_refusals_and_strangers);
  RUN_TEST(test_the_busiest_world_save_is_small);
  return UNITY_END();
}
