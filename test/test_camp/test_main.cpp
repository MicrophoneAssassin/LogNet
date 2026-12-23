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

// A camp and its shop, with repeatable luck.
struct Site {
  Camp camp;
  Shop shop;
  Stores stores;
  uint32_t seed;
  uint32_t minute = 0;
  std::vector<std::string> journal;

  explicit Site(uint32_t seed = 1) : seed(seed) {
    shop.start(0);
    camp.start(stores);
  }
  std::string act(const std::string& json, const std::string& token = ANN, const std::string& name = "Ann") {
    JsonDocument in;
    deserializeJson(in, json);
    Report report;
    settle();
    const char* refused = camp.act({token, name}, in.as<JsonObjectConst>(), momentAt(seed, minute), seed, stores, shop, report);
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
    return refused ? refused : "";
  }
  std::string job(int kind, int length, int build = 0, const std::string& token = ANN) {
    return act("{\"do\":\"job\",\"job\":" + std::to_string(kind) + ",\"length\":" + std::to_string(length) +
                   ",\"build\":" + std::to_string(build) + "}",
               token, token == ANN ? "Ann" : "Bob");
  }
  void settle() {
    Report report;
    camp.settle(minute, stores, report);
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
  }
  void step() {
    Report report;
    camp.step(seed, minute / 10 + 1, momentAt(seed, minute), stores, shop, report);
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
    minute += 10;
  }
  void pass(uint32_t minutes) {
    for (uint32_t end = minute + minutes; minute < end;) step();
  }
  // Puts up a building the slow way.
  void build(int which) {
    for (int i = 0; i < 20 && !camp.built(Camp::Building(which)); i++) {
      stores.wood = 100;
      TEST_ASSERT_EQUAL_STRING("", job(Camp::kBuild, 2, which).c_str());
      minute += 600;
      settle();
    }
    TEST_ASSERT_TRUE(camp.built(Camp::Building(which)));
  }
  JsonDocument view(const std::string& token = ANN) {
    JsonDocument doc;
    camp.describe(token, momentAt(seed, minute), stores, doc.to<JsonObject>());
    return doc;
  }
  std::string saved() const {
    JsonDocument doc;
    camp.save(doc.to<JsonObject>());
    shop.save(doc["shop"].to<JsonObject>());
    std::string out;
    serializeJson(doc, out);
    out += std::to_string(stores.money) + "/" + std::to_string(stores.wood) + "/" + std::to_string(stores.food);
    for (int count : stores.fish) out += "," + std::to_string(count);
    return out;
  }
};

// --- Jobs ------------------------------------------------------------------------

void test_first_job_is_done_in_ten_minutes() {
  Site site;
  int wood = site.stores.wood;
  TEST_ASSERT_EQUAL_STRING("", site.job(Camp::kChop, 0).c_str());
  site.minute = 9;
  site.settle();
  TEST_ASSERT_EQUAL(0, site.view()["ready"].as<int>());
  site.minute = 10;
  site.settle();
  TEST_ASSERT_EQUAL(1, site.view()["ready"].as<int>());
  TEST_ASSERT_EQUAL(wood, site.stores.wood);  // not until it is collected
  site.act("{\"do\":\"collect\"}", BOB, "Bob");  // anyone can
  TEST_ASSERT_EQUAL(wood + 6, site.stores.wood);
  site.act("{\"do\":\"collect\"}");
  TEST_ASSERT_EQUAL(wood + 6, site.stores.wood);
}

void test_one_job_at_a_time() {
  Site site;
  site.job(Camp::kChop, 1);
  std::string before = site.saved();
  TEST_ASSERT_EQUAL_STRING("", site.job(Camp::kChop, 1).c_str());  // the same tap again
  TEST_ASSERT_EQUAL_STRING("busy", site.job(Camp::kForage, 1).c_str());
  TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
  TEST_ASSERT_EQUAL_STRING("", site.job(Camp::kForage, 1, 0, BOB).c_str());
  // A new job puts away what the camper had brought.
  site.minute = 120;
  int wood = site.stores.wood;
  TEST_ASSERT_EQUAL_STRING("", site.job(Camp::kForage, 0).c_str());
  TEST_ASSERT_EQUAL(wood + 20, site.stores.wood);
}

void test_short_jobs_pay_more_per_hour() {
  Site site;
  JsonDocument view = site.view();
  for (const char* kind : {"chop", "forage", "work"}) {
    for (int i = 1; i < Camp::kLengths; i++) {
      TEST_ASSERT_GREATER_THAN(view[kind][i - 1].as<int>(), view[kind][i].as<int>());
      TEST_ASSERT_GREATER_THAN(view[kind][i].as<int>() * int(Camp::kMinutes[i - 1]),
                               view[kind][i - 1].as<int>() * int(Camp::kMinutes[i]));
    }
  }
}

void test_foraging_brings_food_and_bait() {
  Site site;
  int food = site.stores.food;
  site.job(Camp::kForage, 1);
  site.minute = 200;
  site.act("{\"do\":\"collect\"}");
  TEST_ASSERT_EQUAL(food + 12, site.stores.food);
  JsonDocument shop;
  site.shop.describe(ANN, site.stores, shop.to<JsonObject>());
  TEST_ASSERT_EQUAL(3, shop["bait"][2]["left"].as<int>() + shop["bait"][3]["left"].as<int>() + shop["bait"][4]["left"].as<int>());
}

void test_storage_has_a_limit() {
  Site site;
  site.stores.wood = 30;
  site.job(Camp::kChop, 2);
  site.minute = 700;
  site.act("{\"do\":\"collect\"}");
  TEST_ASSERT_EQUAL(40, site.stores.wood);
  site.build(Camp::kWoodshed);
  TEST_ASSERT_EQUAL(100, site.camp.woodMax());
}

// --- Buildings ----------------------------------------------------------------------

void test_building_is_paid_once_and_two_are_faster() {
  Site site;
  site.stores.wood = 5;
  TEST_ASSERT_EQUAL_STRING("no_wood", site.job(Camp::kBuild, 0, Camp::kWoodshed).c_str());
  site.stores.wood = 20;
  site.job(Camp::kBuild, 0, Camp::kWoodshed);
  TEST_ASSERT_EQUAL(8, site.stores.wood);
  site.job(Camp::kBuild, 0, Camp::kWoodshed, BOB);
  TEST_ASSERT_EQUAL(8, site.stores.wood);
  site.minute = 10;
  site.settle();
  TEST_ASSERT_TRUE(site.camp.built(Camp::kWoodshed));  // 20 and 20 of 40
  TEST_ASSERT_EQUAL_STRING("The woodshed is built!", site.journal.back().c_str());
  TEST_ASSERT_EQUAL_STRING("built", site.job(Camp::kBuild, 0, Camp::kWoodshed).c_str());
  TEST_ASSERT_EQUAL(0, site.view()["ready"].as<int>());  // nothing to collect
}

void test_workshop_pays_part_of_shop_upgrades_in_wood() {
  Site site;
  TEST_ASSERT_EQUAL(0, site.shop.upgradeWood(Shop::kRod, site.stores));
  site.build(Camp::kWorkshop);
  TEST_ASSERT_TRUE(site.stores.carpentry);
  site.stores.wood = 50;
  site.stores.money = 12;  // a $15 rod
  JsonDocument in;
  deserializeJson(in, "{\"do\":\"upgrade\",\"gear\":0,\"level\":1}");
  Report report;
  JsonDocument reply;
  TEST_ASSERT_NULL(site.shop.act({ANN, "Ann"}, in.as<JsonObjectConst>(), momentAt(1, 0), 0, [] { return 0u; },
                                 site.stores, report, reply.to<JsonObject>()));
  TEST_ASSERT_EQUAL(0, site.stores.money);
  TEST_ASSERT_EQUAL(47, site.stores.wood);
}

void test_money_hurries_a_job() {
  Site site;
  site.job(Camp::kChop, 2);
  std::string hurry = "{\"do\":\"hurry\",\"who\":0,\"end\":" + site.view()["campers"][0]["end"].as<std::string>() + "}";
  TEST_ASSERT_EQUAL_STRING("no_money", site.act(hurry).c_str());
  site.stores.money = 100;
  site.act(hurry);
  TEST_ASSERT_EQUAL(100 - 48, site.stores.money);
  TEST_ASSERT_EQUAL(1, site.view()["ready"].as<int>());
  site.act(hurry);  // again
  TEST_ASSERT_EQUAL(100 - 48, site.stores.money);
}

// --- The kitchen and smokehouse -------------------------------------------------------

void test_cooking_names_the_result() {
  Site site;
  const std::string chowder = "{\"do\":\"cook\",\"meal\":4,\"from\":0}";
  TEST_ASSERT_EQUAL_STRING("not_built", site.act(chowder).c_str());
  site.build(Camp::kKitchen);
  site.stores.food = 20;
  site.stores.fish = {1};
  TEST_ASSERT_EQUAL_STRING("no_fish", site.act(chowder).c_str());
  TEST_ASSERT_EQUAL(1, site.stores.fish[0]);
  site.stores.fish = {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
  TEST_ASSERT_EQUAL_STRING("", site.act(chowder).c_str());
  site.act(chowder);
  TEST_ASSERT_EQUAL(1, site.stores.meals[4]);
  TEST_ASSERT_EQUAL(14, site.stores.food);
  TEST_ASSERT_EQUAL(1, site.stores.fish[11]);  // the cheapest go first
  TEST_ASSERT_EQUAL(0, site.stores.fish[0]);
}

void test_smoking_fish() {
  Site site;
  site.stores.fish = {2};
  const std::string smoke = "{\"do\":\"smoke\",\"fish\":0,\"from\":2}";
  TEST_ASSERT_EQUAL_STRING("not_built", site.act(smoke).c_str());
  site.build(Camp::kSmokehouse);
  site.stores.food = 0;
  site.act(smoke);
  site.act(smoke);
  TEST_ASSERT_EQUAL(1, site.stores.fish[0]);
  TEST_ASSERT_EQUAL(2, site.stores.food);
}

// --- Events ------------------------------------------------------------------------

void test_events_wait_then_take_the_mild_choice() {
  int seen = 0, ignored = 0, chosen = 0;
  for (uint32_t seed = 1; seed < 200; seed++) {
    Site site(seed);
    site.stores = Stores();
    site.stores.wood = seed % 40;
    site.stores.food = seed % 30;
    site.stores.money = seed % 10;
    site.stores.fish[0] = seed % 3;
    for (int i = 0; i < 300; i++) {
      size_t lines = site.journal.size();
      uint32_t open = site.camp.event();
      site.step();
      ignored += site.journal.size() > lines && site.journal.back().rfind("Nobody answered.", 0) == 0;
      if (site.camp.event() && site.camp.event() != open) {
        seen++;
        JsonDocument view = site.view();
        std::string id = view["event"]["id"].as<std::string>();
        if (i % 2) {
          bool ok = view["event"]["choices"][0]["ok"];
          std::string refused = site.act("{\"do\":\"answer\",\"event\":" + id + ",\"choice\":0}");
          TEST_ASSERT_EQUAL_STRING(ok ? "" : "cannot_afford", refused.c_str());
          if (ok) {
            chosen++;
            TEST_ASSERT_EQUAL_STRING("event_gone", site.act("{\"do\":\"answer\",\"event\":" + id + ",\"choice\":1}").c_str());
          }
        }
      }
      TEST_ASSERT_TRUE(site.stores.wood >= 0 && site.stores.food >= 0 && site.stores.money >= 0 && site.stores.fish[0] >= 0);
    }
  }
  printf("events: %d, ignored %d, chosen %d\n", seen, ignored, chosen);
  TEST_ASSERT_GREATER_THAN(1000, seen);
  TEST_ASSERT_GREATER_THAN(300, ignored);
  TEST_ASSERT_GREATER_THAN(200, chosen);
}

void test_sleeping_loses_nothing_built() {
  for (uint32_t seed = 1; seed < 60; seed++) {
    Site site(seed);
    for (int i = 0; i < Camp::kBuildings; i++) site.build(i);
    site.pass(8 * 60);
    for (int i = 0; i < Camp::kBuildings; i++) TEST_ASSERT_TRUE(site.camp.built(Camp::Building(i)));
  }
}

void test_catching_up_matches_single_steps() {
  Site many(3);
  many.stores.wood = 40;
  many.stores.fish = {4, 2};
  many.job(Camp::kChop, 2);
  many.job(Camp::kBuild, 2, Camp::kWoodshed, BOB);
  Site saved = many;
  for (int i = 0; i < 72; i++) many.step();
  for (int i = 0; i < 72; i++) {
    // Pulling the plug before every step changes nothing.
    JsonDocument doc;
    saved.camp.save(doc.to<JsonObject>());
    saved.camp = Camp();
    TEST_ASSERT_TRUE(saved.camp.restore(doc.as<JsonObjectConst>(), saved.stores));
    saved.step();
  }
  TEST_ASSERT_EQUAL_STRING(many.saved().c_str(), saved.saved().c_str());
  TEST_ASSERT_EQUAL(many.journal.size(), saved.journal.size());
}

void test_nonsense_is_refused_and_changes_nothing() {
  Site site;
  site.job(Camp::kChop, 0, 0, BOB);
  std::string before = site.saved();
  for (const char* text : {"{\"do\":\"job\"}", "{\"do\":\"job\",\"job\":3,\"length\":0}",
                           "{\"do\":\"job\",\"job\":0,\"length\":3}", "{\"do\":\"job\",\"job\":2,\"length\":0}",
                           "{\"do\":\"job\",\"job\":2,\"length\":0,\"build\":4}", "{\"do\":\"hurry\",\"who\":1,\"end\":10}",
                           "{\"do\":\"hurry\",\"who\":-1,\"end\":10}", "{\"do\":\"cook\",\"meal\":6,\"from\":0}",
                           "{\"do\":\"smoke\",\"fish\":12,\"from\":0}", "{\"do\":\"answer\",\"event\":1,\"choice\":2}"}) {
    TEST_ASSERT_EQUAL_STRING_MESSAGE("bad_message", site.act(text).c_str(), text);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
}

void test_damaged_camp_is_refused() {
  Site site;
  for (const char* text : {"{\"campers\":[[\"t\",\"n\",true,false,9,0,0,1,0,0,0]]}", "{\"event\":99}",
                           "{\"campers\":[[1]]}"}) {
    JsonDocument doc;
    deserializeJson(doc, text);
    Camp camp;
    TEST_ASSERT_FALSE_MESSAGE(camp.restore(doc.as<JsonObjectConst>(), site.stores), text);
  }
}

// --- Whole trips -----------------------------------------------------------------------

struct Session {
  int hour;
  int minutes;
};

struct Trip {
  double built[Camp::kBuildings];  // the hour each was finished, or 999
  int meals;
};

// One or two people who collect, answer, and give their campers whatever gets
// the next building up, picking a length to suit how long they will be gone.
Trip playTrip(uint32_t seed, const std::vector<Session>& sessions, int hours, int people) {
  Site site(seed);
  Trip trip;
  std::fill(std::begin(trip.built), std::end(trip.built), 999.0);
  for (int minute = 0; minute < hours * 60; minute++) {
    site.minute = minute;
    int left = 0, gap = hours * 60;
    bool present = false;
    for (const Session& s : sessions) {
      int from = s.hour * 60, to = from + s.minutes;
      // The last look is on the way out, to set up a long job.
      if (minute >= from && minute <= to) left = to - minute;
      if (minute >= from && minute <= to) present = true;
      if (from > minute) gap = std::min(gap, from - minute);
    }
    if (present) {
      site.act("{\"do\":\"collect\"}");
      if (site.camp.event()) {
        std::string id = std::to_string(site.camp.event());
        if (!site.act("{\"do\":\"answer\",\"event\":" + id + ",\"choice\":0}").empty()) {
          site.act("{\"do\":\"answer\",\"event\":" + id + ",\"choice\":1}");
        }
      }
      for (int person = 0; person < people; person++) {
        const std::string& token = person ? BOB : ANN;
        JsonDocument view = site.view(token);
        bool busy = false;
        for (JsonObject camper : view["campers"].as<JsonArray>()) {
          busy |= camper["mine"].as<bool>() && !camper["job"].isNull() && !camper["done"].as<bool>();
        }
        if (busy) continue;
        int length = left >= 10 ? 0 : gap > 300 ? 2 : gap > 60 ? 1 : 0;
        int next = 0;
        while (next < Camp::kBuildings && site.camp.built(Camp::Building(next))) next++;
        bool building = next < Camp::kBuildings;
        if (building && (view["buildings"][next]["paid"].as<bool>() || site.stores.wood >= Camp::wood(Camp::Building(next)))) {
          // No longer than it takes to finish.
          int remaining = Camp::work(Camp::Building(next)) - view["buildings"][next]["progress"].as<int>();
          while (length > 0 && view["work"][length - 1].as<int>() >= remaining) length--;
          site.job(Camp::kBuild, length, next, token);
        } else if (building || site.stores.wood < site.camp.woodMax() / 2) {
          site.job(Camp::kChop, length, 0, token);
        } else {
          site.job(Camp::kForage, length, 0, token);
        }
      }
      JsonDocument view = site.view();
      for (int meal = 5; meal >= 0; meal--) {
        if (view["meals"][meal]["count"].as<int>() < 2 && view["meals"][meal]["ok"].as<bool>()) {
          site.act("{\"do\":\"cook\",\"meal\":" + std::to_string(meal) + ",\"from\":" +
                   view["meals"][meal]["count"].as<std::string>() + "}");
          break;
        }
      }
    }
    site.settle();
    for (int i = 0; i < Camp::kBuildings; i++) {
      if (trip.built[i] == 999.0 && site.camp.built(Camp::Building(i))) trip.built[i] = minute / 60.0;
    }
    if (minute % 10 == 9) {
      site.minute = minute - 9;
      site.step();
    }
  }
  trip.meals = 0;
  for (int count : site.stores.meals) trip.meals += count;
  return trip;
}

Trip middleTrip(const char* name, const std::vector<Session>& sessions, int people, int hours = 42) {
  constexpr int kTrips = 41;
  std::vector<Trip> trips;
  for (int i = 0; i < kTrips; i++) trips.push_back(playTrip(1000 + i, sessions, hours, people));
  auto median = [&](auto get) {
    std::vector<double> values;
    for (const Trip& trip : trips) values.push_back(get(trip));
    std::nth_element(values.begin(), values.begin() + kTrips / 2, values.end());
    return values[kTrips / 2];
  };
  Trip middle;
  printf("%-7s", name);
  for (int i = 0; i < Camp::kBuildings; i++) {
    middle.built[i] = median([i](const Trip& trip) { return trip.built[i]; });
    if (middle.built[i] < 999) printf(" %6.1f", middle.built[i]);
    else printf("      -");
  }
  middle.meals = static_cast<int>(median([](const Trip& trip) { return double(trip.meals); }));
  printf("   %d meals\n", middle.meals);
  return middle;
}

// Friday 6 pm is hour 0, so Saturday runs from 6 to 30 and Sunday noon is 42.
static const std::vector<Session> kNormal = {{0, 30}, {3, 15}, {14, 10}, {19, 20}, {25, 25}, {27, 10}, {38, 15}};

void test_pacing_of_a_weekend() {
  printf("hour the woodshed, kitchen, smokehouse and workshop are built\n");
  Trip light = middleTrip("light", {{0, 20}, {16, 10}, {25, 15}, {38, 10}}, 1);
  Trip solo = middleTrip("solo", kNormal, 1);
  Trip two = middleTrip("two", kNormal, 2);
  Trip heavy = middleTrip("heavy", {{0, 50}, {3, 30}, {14, 30}, {18, 40}, {22, 30}, {25, 60}, {38, 40}}, 2);
  // Even a light weekend gets something built.
  TEST_ASSERT_TRUE(light.built[Camp::kWoodshed] < 14);
  TEST_ASSERT_TRUE(light.built[Camp::kKitchen] < 42);
  // Alone or not: the first building on Friday and the kitchen by Saturday morning.
  for (const Trip& trip : {solo, two}) {
    TEST_ASSERT_TRUE(trip.built[Camp::kWoodshed] < 1);
    TEST_ASSERT_TRUE(trip.built[Camp::kKitchen] < 15);
  }
  TEST_ASSERT_TRUE(solo.built[Camp::kSmokehouse] < 30);
  // Two people finish by Sunday noon, and even playing a lot not on Friday.
  TEST_ASSERT_TRUE(two.built[Camp::kWorkshop] < 42);
  TEST_ASSERT_TRUE(two.built[Camp::kWorkshop] > 14);
  TEST_ASSERT_TRUE(heavy.built[Camp::kWorkshop] > 14);
}

void test_a_full_week_never_gets_stuck() {
  std::vector<Session> week;
  for (int day = 0; day < 7; day++) {
    week.push_back({day * 24 + 1, 15});
    week.push_back({day * 24 + 13, 15});
  }
  for (uint32_t seed = 1; seed < 30; seed++) {
    Trip trip = playTrip(seed, week, 7 * 24, 1);
    for (double hour : trip.built) TEST_ASSERT_TRUE(hour < 999);
    TEST_ASSERT_GREATER_THAN(0, trip.meals);
  }
}

// --- Trim ----------------------------------------------------------------------------------

void test_materials_trim_a_finished_building_once() {
  Site site;
  site.stores.materials = Camp::trim(Camp::kWoodshed) - 1;
  std::string trim = "{\"do\":\"trim\",\"build\":0}";
  TEST_ASSERT_EQUAL_STRING("not_built", site.act(trim).c_str());
  site.build(Camp::kWoodshed);
  std::string before = site.saved();
  TEST_ASSERT_EQUAL_STRING("no_materials", site.act(trim).c_str());
  for (const char* build : {"-1", "4", "\"0\"", "null"}) {
    TEST_ASSERT_EQUAL_STRING("bad_message", site.act(std::string("{\"do\":\"trim\",\"build\":") + build + "}").c_str());
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
  TEST_ASSERT_EQUAL(Camp::trim(Camp::kWoodshed) - 1, site.stores.materials);

  site.stores.materials = Camp::trim(Camp::kWoodshed) + 2;
  TEST_ASSERT_EQUAL_STRING("", site.act(trim).c_str());
  TEST_ASSERT_EQUAL(2, site.stores.materials);
  TEST_ASSERT_EQUAL_STRING("Ann trimmed the woodshed with finds from the woods.", site.journal.back().c_str());
  size_t lines = site.journal.size();
  site.stores.materials = 50;
  TEST_ASSERT_EQUAL_STRING("", site.act(trim, BOB, "Bob").c_str());  // a second tap
  TEST_ASSERT_EQUAL(50, site.stores.materials);
  TEST_ASSERT_EQUAL(lines, site.journal.size());
  JsonDocument view = site.view();
  TEST_ASSERT_TRUE(view["buildings"][0]["trimmed"].as<bool>());
  TEST_ASSERT_FALSE(view["buildings"][1]["trimmed"].as<bool>());
}

void test_trim_is_saved_and_older_saves_have_none() {
  Site site;
  site.build(Camp::kWoodshed);
  site.stores.materials = 50;
  site.act("{\"do\":\"trim\",\"build\":0}");
  JsonDocument doc;
  site.camp.save(doc.to<JsonObject>());
  Site loaded;
  TEST_ASSERT_TRUE(loaded.camp.restore(doc.as<JsonObjectConst>(), loaded.stores));
  TEST_ASSERT_TRUE(loaded.view()["buildings"][0]["trimmed"].as<bool>());
  doc.remove("trimmed");
  TEST_ASSERT_TRUE(loaded.camp.restore(doc.as<JsonObjectConst>(), loaded.stores));
  TEST_ASSERT_TRUE(loaded.camp.built(Camp::kWoodshed));
  TEST_ASSERT_FALSE(loaded.view()["buildings"][0]["trimmed"].as<bool>());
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
    hub->connected(1);
    tell("{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Ann\",\"time\":1766400000000}");
    tell("{\"t\":\"follow\",\"page\":\"camp\"}");
  }
  void restart() {
    hub = std::make_unique<Hub>(host);
    join();
  }
  void tell(const std::string& text) { hub->message(1, text); }
  uint32_t trip() {
    tell("{\"t\":\"trip\"}");
    return host.last(1, "trip")["trip"];
  }
  std::string newTrip(uint32_t trip, int trophy = 0) {
    return "{\"t\":\"newtrip\",\"trip\":" + std::to_string(trip) + ",\"trophy\":" + std::to_string(trophy) +
           ",\"date\":\"2026-12-23\"}";
  }
  void job(const char* kind) {
    tell(std::string("{\"t\":\"do\",\"do\":\"job\",\"length\":0,\"build\":0,\"job\":") + kind + "}");
    host.now += 11 * 60000;
    hub->tick();
  }
  // Chops enough for the woodshed, then works on it.
  void build() {
    job("0");
    tell("{\"t\":\"do\",\"do\":\"job\",\"job\":2,\"length\":0,\"build\":0}");
    host.now += 11 * 60000;
    hub->tick();
  }
};

void test_new_trip_keeps_a_trophy_and_the_journal() {
  Fixture f;
  f.build();
  uint32_t first = f.trip();
  f.tell(f.newTrip(first));
  uint32_t second = f.trip();
  TEST_ASSERT_TRUE(second != first);
  f.tell(f.newTrip(first));  // the same tap again
  TEST_ASSERT_EQUAL(second, f.trip());
  JsonDocument camp = f.host.last(1, "camp");
  TEST_ASSERT_EQUAL(1, camp["shelf"].size());
  TEST_ASSERT_EQUAL_STRING("A trip to Bobtown", camp["shelf"][0]["title"]);
  TEST_ASSERT_EQUAL_STRING("Ann", camp["shelf"][0]["names"]);
  TEST_ASSERT_EQUAL(8, camp["wood"].as<int>());
  TEST_ASSERT_EQUAL(0, camp["campers"].size());

  f.restart();
  f.tell("{\"t\":\"follow\",\"page\":\"journal\"}");
  JsonDocument now = f.host.last(1, "journal");
  TEST_ASSERT_EQUAL(1, now["list"].size());
  TEST_ASSERT_EQUAL(1, now["trips"].size());
  f.tell("{\"t\":\"follow\",\"page\":\"journal\",\"past\":1}");
  JsonDocument old = f.host.last(1, "journal");
  TEST_ASSERT_EQUAL(0, old["past"].as<int>());
  TEST_ASSERT_EQUAL_STRING("The trip began.", old["list"][0]["text"]);
}

void test_only_three_old_journals_are_kept() {
  Fixture f;
  for (int i = 0; i < 5; i++) f.tell(f.newTrip(f.trip()));
  f.tell("{\"t\":\"follow\",\"page\":\"journal\"}");
  JsonDocument journal = f.host.last(1, "journal");
  TEST_ASSERT_EQUAL(3, journal["trips"].size());
  TEST_ASSERT_EQUAL(4, journal["trips"][0]["n"].as<int>());
  size_t bytes = 0;
  for (const auto& file : f.host.files) {
    if (file.first.rfind("past_", 0) == 0 || file.first == "shelf") bytes += file.second.size();
  }
  TEST_ASSERT_LESS_THAN(80 * 1024, bytes);
}

void test_bad_new_trips_are_refused() {
  Fixture f;
  uint32_t trip = f.trip();
  for (std::string text : {f.newTrip(trip, 1), f.newTrip(trip, -1), std::string("{\"t\":\"newtrip\"}"),
                           "{\"t\":\"newtrip\",\"trip\":" + std::to_string(trip) + ",\"trophy\":0,\"date\":\"soon\"}"}) {
    f.host.sent.clear();
    f.tell(text);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("bad_message", f.host.last(1, "error")["code"], text.c_str());
    TEST_ASSERT_EQUAL(trip, f.trip());
  }
}

// Whenever the plug is pulled, the old trip is still there, or it is on the
// shelf and in the old journals and the new one has begun.
void test_new_trip_survives_a_power_cut_at_every_save() {
  bool finished = false;
  for (int saves = 0; !finished; saves++) {
    TEST_ASSERT_LESS_THAN(20, saves);
    Fixture f;
    f.build();
    uint32_t first = f.trip();
    f.host.savesLeft = saves;
    f.tell(f.newTrip(first));
    finished = f.host.savesLeft > 0;  // it needed no more than this
    f.host.savesLeft = -1;
    f.restart();
    JsonDocument camp = f.host.last(1, "camp");
    if (f.trip() == first) {
      TEST_ASSERT_TRUE(camp["buildings"][0]["paid"].as<bool>());
      f.tell("{\"t\":\"follow\",\"page\":\"journal\"}");
      TEST_ASSERT_GREATER_THAN(1, f.host.last(1, "journal")["list"].size());
      continue;
    }
    TEST_ASSERT_EQUAL(1, camp["shelf"].size());
    TEST_ASSERT_FALSE(camp["buildings"][0]["paid"].as<bool>());
    f.tell("{\"t\":\"follow\",\"page\":\"journal\",\"past\":1}");
    TEST_ASSERT_GREATER_THAN(1, f.host.last(1, "journal")["list"].size());
  }
}

// A new trip that couldn't be saved changes nothing, so the next try is free to
// keep a different trophy.
void test_a_failed_new_trip_can_pick_again() {
  for (int saves = 0; saves < 3; saves++) {
    Fixture f;
    f.build();
    f.job("2");  // the rest of the woodshed, which makes a second trophy
    uint32_t first = f.trip();
    f.host.savesLeft = saves;
    f.tell(f.newTrip(first, 0));
    TEST_ASSERT_EQUAL_STRING("not_saved", f.host.last(1, "error")["code"]);
    TEST_ASSERT_EQUAL(first, f.trip());
    f.host.savesLeft = -1;
    f.tell(f.newTrip(first, 1));
    JsonDocument camp = f.host.last(1, "camp");
    TEST_ASSERT_EQUAL(1, camp["shelf"].size());
    TEST_ASSERT_EQUAL_STRING("The woodshed at camp", camp["shelf"][0]["title"]);
  }
}

void test_a_save_from_before_the_camp_still_loads() {
  Fixture f;
  JsonDocument doc;
  deserializeJson(doc, f.host.files["world"]);
  for (const char* key : {"camp", "wood", "food", "meals", "trips"}) doc.remove(key);
  doc["money"] = 33;
  std::string old;
  serializeJson(doc, old);
  f.host.files["world"] = old;
  f.restart();
  TEST_ASSERT_EQUAL(33, f.host.last(1, "world")["money"].as<int>());
  TEST_ASSERT_EQUAL(8, f.host.last(1, "camp")["wood"].as<int>());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_job_is_done_in_ten_minutes);
  RUN_TEST(test_one_job_at_a_time);
  RUN_TEST(test_short_jobs_pay_more_per_hour);
  RUN_TEST(test_foraging_brings_food_and_bait);
  RUN_TEST(test_storage_has_a_limit);
  RUN_TEST(test_building_is_paid_once_and_two_are_faster);
  RUN_TEST(test_workshop_pays_part_of_shop_upgrades_in_wood);
  RUN_TEST(test_money_hurries_a_job);
  RUN_TEST(test_cooking_names_the_result);
  RUN_TEST(test_smoking_fish);
  RUN_TEST(test_events_wait_then_take_the_mild_choice);
  RUN_TEST(test_sleeping_loses_nothing_built);
  RUN_TEST(test_catching_up_matches_single_steps);
  RUN_TEST(test_nonsense_is_refused_and_changes_nothing);
  RUN_TEST(test_damaged_camp_is_refused);
  RUN_TEST(test_materials_trim_a_finished_building_once);
  RUN_TEST(test_trim_is_saved_and_older_saves_have_none);
  RUN_TEST(test_pacing_of_a_weekend);
  RUN_TEST(test_a_full_week_never_gets_stuck);
  RUN_TEST(test_new_trip_keeps_a_trophy_and_the_journal);
  RUN_TEST(test_only_three_old_journals_are_kept);
  RUN_TEST(test_bad_new_trips_are_refused);
  RUN_TEST(test_new_trip_survives_a_power_cut_at_every_save);
  RUN_TEST(test_a_failed_new_trip_can_pick_again);
  RUN_TEST(test_a_save_from_before_the_camp_still_loads);
  return UNITY_END();
}
