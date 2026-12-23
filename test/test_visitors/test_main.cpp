// Visitors to the camp: rumors, trades and quests.

#include <unity.h>

#include <map>
#include <set>

#include "../support/fake_host.h"
#include "hub.h"

void setUp() {}
void tearDown() {}

static const std::string ANN = "ann-token-0123456789";
static const std::string NAME = "Ann";

struct Site {
  Visitors visitors;
  Shop shop;
  Stores stores;
  uint32_t seed;
  uint32_t minute = 0;
  bool kitchen = true;
  std::vector<std::string> journal;

  explicit Site(uint32_t seed = 1) : seed(seed) {
    shop.start(0);
    stores.wood = stores.food = 40;
    stores.money = 100;
    stores.materials = 10;
    stores.fish[1] = 3;
  }
  // As if every fish has been landed, but nothing learned.
  void landed() {
    JsonDocument doc;
    shop.save(doc.to<JsonObject>());
    for (int i = 0; i < kFish; i++) doc["caught"][i] = 1;
    TEST_ASSERT_TRUE(shop.restore(doc.as<JsonObjectConst>()));
  }
  void step() {
    Report report;
    visitors.step(seed, minute / 10 + 1, momentAt(seed, minute), kitchen, shop, report);
    minute += 10;
  }
  JsonDocument view() const {
    JsonDocument doc;
    visitors.describe(stores, doc.to<JsonObject>());
    return doc;
  }
  std::string answer(int choice) {
    JsonDocument seen = view(), in;
    in["visitor"] = seen["visitor"]["id"] | 0u;
    in["choice"] = choice;
    return act(in);
  }
  std::string act(const JsonDocument& in) {
    Report report;
    const char* refused = visitors.act({ANN, NAME}, in.as<JsonObjectConst>(), minute, stores, shop, report);
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
    return refused ? refused : "";
  }
  void did(Deed deed, int count) {
    Report report;
    report.deeds[deed] = count;
    visitors.did(report, stores);
    journal.insert(journal.end(), report.journal.begin(), report.journal.end());
  }
  // Sends everyone on until `who` comes.
  bool waitFor(const std::string& who) {
    for (int i = 0; i < 20000; i++) {
      JsonDocument seen = view();
      if (!seen["visitor"].isNull()) {
        if (seen["visitor"]["who"] == who) return true;
        answer(1);
      }
      step();
    }
    return false;
  }
  std::string saved() const {
    JsonDocument doc;
    visitors.save(doc.to<JsonObject>());
    std::string out;
    serializeJson(doc, out);
    return out;
  }
};

void test_visitors_come_by_day_and_leave() {
  int arrived = 0;
  std::string last;
  for (uint32_t seed = 1; seed <= 20; seed++) {
    Site site(seed);
    uint32_t since = 0;
    for (int i = 0; i < 240; i++) {  // forty hours
      bool before = !site.view()["visitor"].isNull();
      bool night = momentAt(seed, site.minute).night;
      site.step();
      bool after = !site.view()["visitor"].isNull();
      if (!before && after) {
        TEST_ASSERT_FALSE(night);
        since = site.minute;
        arrived++;
        std::string who = site.view()["visitor"]["who"];
        TEST_ASSERT_TRUE(who != last || site.view()["visitor"]["label"] == "Listen");
        last = who;
      }
      if (before && !after) TEST_ASSERT_EQUAL(Visitors::kStayMinutes, site.minute - since);
    }
    last.clear();
  }
  printf("%.1f visitors in a weekend, if nobody answers them\n", arrived / 20.0);
  TEST_ASSERT_TRUE(arrived >= 20 * 3 && arrived <= 20 * 9);
}

void test_every_visitor_turns_up() {
  Site site;
  site.landed();
  std::set<std::string> who;
  for (int i = 0; i < 20000; i++) {
    site.step();
    JsonDocument seen = site.view();
    if (seen["visitor"].isNull()) continue;
    who.insert(seen["visitor"]["who"].as<std::string>());
    site.answer(1);
  }
  TEST_ASSERT_EQUAL(4 + 6 + 8, who.size());
}

void test_a_rumor_teaches_something_new() {
  Site site;
  site.landed();
  std::set<std::string> told;
  // Every fact there is, and then no more rumors.
  for (int i = 0; i < 200000 && told.size() < kFish * kFacts; i++) {
    site.step();
    JsonDocument seen = site.view();
    if (seen["visitor"].isNull()) continue;
    bool rumor = seen["visitor"]["label"] == "Listen";
    TEST_ASSERT_EQUAL_STRING("", site.answer(rumor ? 0 : 1).c_str());
    if (rumor) TEST_ASSERT_TRUE(told.insert(site.journal.back().substr(site.journal.back().find('"'))).second);
  }
  TEST_ASSERT_EQUAL(kFish * kFacts, told.size());
  JsonDocument book;
  site.shop.describe(ANN, site.stores, book.to<JsonObject>());
  for (JsonObjectConst fish : book["fish"].as<JsonArrayConst>()) TEST_ASSERT_FALSE(fish["hates"].isNull());
  for (int i = 0; i < 2000; i++) {
    site.step();
    TEST_ASSERT_TRUE(site.view()["visitor"]["label"] != "Listen");
    site.answer(1);
  }
}

void test_rumors_only_name_fish_that_were_landed() {
  Site site;
  TEST_ASSERT_FALSE(site.waitFor("A canoeist"));
}

void test_a_trade_happens_once() {
  Site site;
  TEST_ASSERT_TRUE(site.waitFor("A whittler"));
  JsonDocument tap;
  tap["visitor"] = site.view()["visitor"]["id"];
  tap["choice"] = 0;
  TEST_ASSERT_EQUAL_STRING("", site.act(tap).c_str());
  TEST_ASSERT_EQUAL(7, site.stores.materials);
  TEST_ASSERT_EQUAL(5, site.stores.tokens);
  TEST_ASSERT_EQUAL_STRING("visitor_gone", site.act(tap).c_str());
  TEST_ASSERT_EQUAL(7, site.stores.materials);
}

void test_every_trade_is_refused_without_the_goods() {
  for (const char* who : {"A whittler", "A traveling smith", "A boat builder", "A scout leader", "A boy with a jar", "A carnival worker"}) {
    Site site;
    TEST_ASSERT_TRUE(site.waitFor(who));
    Stores had = site.stores;
    site.stores = Stores();
    std::string before = site.saved();
    TEST_ASSERT_FALSE(site.view()["visitor"]["ok"].as<bool>());
    TEST_ASSERT_EQUAL_STRING("cannot_afford", site.answer(0).c_str());
    TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
    site.stores = had;
    TEST_ASSERT_TRUE(site.view()["visitor"]["ok"].as<bool>());
    TEST_ASSERT_EQUAL_STRING("", site.answer(0).c_str());
    int fish = 0;
    for (int count : site.stores.fish) fish += count;
    TEST_ASSERT_TRUE(site.stores.wood >= 0 && site.stores.food >= 0 && site.stores.money >= 0 && site.stores.materials >= 0 && fish >= 0);
  }
}

void test_a_quest_pays_once_when_done() {
  Site site;
  TEST_ASSERT_TRUE(site.waitFor("A schoolteacher"));
  site.did(kLanded, 9);  // before it was taken on
  TEST_ASSERT_EQUAL_STRING("", site.answer(0).c_str());
  TEST_ASSERT_TRUE(site.view()["visitor"].isNull());
  site.did(kLanded, 3);
  site.did(kFilled, 5);  // something else
  TEST_ASSERT_EQUAL(3, site.view()["quest"]["done"].as<int>());
  TEST_ASSERT_EQUAL(0, site.stores.tokens);
  site.did(kLanded, 1);
  site.did(kLanded, 4);
  TEST_ASSERT_EQUAL(4, site.stores.tokens);
  TEST_ASSERT_TRUE(site.view()["quest"].isNull());
}

void test_a_quest_runs_out_after_twelve_hours() {
  Site site;
  TEST_ASSERT_TRUE(site.waitFor("An old hunter"));
  site.answer(0);
  Stores before = site.stores;
  uint32_t taken = site.minute;
  while (!site.view()["quest"].isNull()) {
    TEST_ASSERT_FALSE(site.view()["visitor"]["reward"].is<const char*>());  // only one at a time
    site.step();
  }
  TEST_ASSERT_EQUAL(Visitors::kQuestMinutes, site.minute - taken);
  site.did(kBearsBeaten, 1);
  TEST_ASSERT_EQUAL(before.tokens, site.stores.tokens);
  TEST_ASSERT_EQUAL(before.gear, site.stores.gear);
}

void test_no_cooking_quest_without_a_kitchen() {
  Site site;
  site.kitchen = false;
  TEST_ASSERT_FALSE(site.waitFor("A lost family"));
}

void test_saving_and_nonsense() {
  Site site;
  TEST_ASSERT_TRUE(site.waitFor("A botanist"));
  site.answer(0);
  site.did(kFoodIn, 5);
  TEST_ASSERT_TRUE(site.waitFor("A boat builder") || true);
  JsonDocument doc;
  site.visitors.save(doc.to<JsonObject>());
  std::string before = site.saved();
  site.visitors.restore(doc.as<JsonObjectConst>());
  TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
  for (const char* bad : {"{}", "{\"visitor\":1}", "{\"visitor\":1,\"choice\":2}", "{\"visitor\":\"a\",\"choice\":0}"}) {
    JsonDocument in;
    deserializeJson(in, bad);
    TEST_ASSERT_EQUAL_STRING("bad_message", site.act(in).c_str());
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), site.saved().c_str());
  for (const char* damaged : {"null", "{\"kind\":9,\"which\":3}", "{\"kind\":2,\"which\":77,\"quest\":99}", "{\"kind\":1,\"which\":0,\"fish\":50}"}) {
    JsonDocument in;
    deserializeJson(in, damaged);
    site.visitors.restore(in.as<JsonObjectConst>());
    TEST_ASSERT_TRUE(site.view()["visitor"].isNull());
    TEST_ASSERT_TRUE(site.view()["quest"].isNull());
  }
}

// --- Through the hub ---------------------------------------------------------------

struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;
  Fixture() {
    host.nextRandom = 12345;
    restart();
  }
  void restart() {
    hub = std::make_unique<Hub>(host);
    host.sent.clear();
    hub->connected(1);
    say("{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Ann\"}");
    say("{\"t\":\"follow\",\"page\":\"camp\"}");
  }
  void say(const std::string& text) { hub->message(1, text); }
  JsonDocument world() {
    JsonDocument doc;
    deserializeJson(doc, host.files["world"]);
    return doc;
  }
  void quest(int which) {
    JsonDocument doc = world();
    doc["visitors"]["quest"] = which;
    doc["visitors"]["done"] = 0;
    doc["visitors"]["due"] = 100000;
    host.files["world"].clear();
    serializeJson(doc, host.files["world"]);
    restart();
  }
};

// The camp and the shop really do report what was done.
void test_deeds_reach_the_quest() {
  Fixture f;
  f.quest(0);  // land 4 fish
  for (int i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL(0, f.world()["tokens"].as<int>());
    f.say("{\"t\":\"do\",\"do\":\"cast\",\"spot\":0,\"depth\":1,\"bait\":0}");
    std::string cast = f.host.last(1, "cast")["cast"].as<std::string>();
    std::string pull = "{\"t\":\"do\",\"do\":\"pull\",\"cast\":" + cast + ",\"landed\":true}";
    f.say(pull);
    f.say(pull);  // the answer got lost, so it is asked again
    f.host.nextRandom += 1000;
  }
  TEST_ASSERT_EQUAL(4, f.world()["tokens"].as<int>());

  f.quest(5);  // 12 food
  f.say("{\"t\":\"do\",\"do\":\"job\",\"job\":1,\"length\":1}");
  f.host.now += 200 * 60000;
  f.hub->tick();
  TEST_ASSERT_EQUAL(4, f.world()["tokens"].as<int>());
  f.say("{\"t\":\"do\",\"do\":\"collect\"}");
  TEST_ASSERT_EQUAL(8, f.world()["tokens"].as<int>());
}

void test_catching_up_matches_single_steps() {
  std::string files[2];
  for (int way = 0; way < 2; way++) {
    Fixture f;
    // Nobody watching, so the shop's orders come out the same both ways.
    f.say("{\"t\":\"follow\",\"page\":\"\"}");
    for (int i = 0; i < 72; i++) {
      f.host.now += 600000;
      if (way) f.hub->tick();
    }
    f.hub->tick();
    JsonDocument doc = f.world();
    serializeJson(doc["visitors"], files[way]);
  }
  TEST_ASSERT_EQUAL_STRING(files[0].c_str(), files[1].c_str());
  TEST_ASSERT_TRUE(files[0].find("\"id\":0") == std::string::npos);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_visitors_come_by_day_and_leave);
  RUN_TEST(test_every_visitor_turns_up);
  RUN_TEST(test_a_rumor_teaches_something_new);
  RUN_TEST(test_rumors_only_name_fish_that_were_landed);
  RUN_TEST(test_a_trade_happens_once);
  RUN_TEST(test_every_trade_is_refused_without_the_goods);
  RUN_TEST(test_a_quest_pays_once_when_done);
  RUN_TEST(test_a_quest_runs_out_after_twelve_hours);
  RUN_TEST(test_no_cooking_quest_without_a_kitchen);
  RUN_TEST(test_saving_and_nonsense);
  RUN_TEST(test_deeds_reach_the_quest);
  RUN_TEST(test_catching_up_matches_single_steps);
  return UNITY_END();
}
