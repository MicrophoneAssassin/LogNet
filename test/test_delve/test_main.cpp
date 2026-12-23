// The dungeon through the hub: heroes, meals, rewards, and the power going at
// every save.

#include <unity.h>

#include <memory>

#include "../support/fake_host.h"
#include "games/catalog.h"

void setUp() {}
void tearDown() {}

static uint32_t fixedLuck(void* state) { return *static_cast<uint32_t*>(state); }

// Client 1 is Ann, 2 is Bob and so on, all on the dungeon's page.
struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;

  explicit Fixture(uint32_t luck = 7) {
    host.nextRandom = luck;
    restart();
  }
  void restart() {
    hub = std::make_unique<Hub>(host);
    addAllGames(*hub);
    host.sent.clear();
    const char* names[] = {"Ann", "Bob", "Cat"};
    for (uint32_t id = 1; id <= 3; id++) {
      std::string name = names[id - 1];
      hub->connected(id);
      hub->message(id, "{\"t\":\"hello\",\"token\":\"" + name + "-token-0123456789\",\"name\":\"" + name + "\"}");
      hub->message(id, "{\"t\":\"open\",\"game\":\"dungeon\"}");
      hub->message(id, "{\"t\":\"follow\",\"page\":\"dungeon\"}");
    }
  }
  JsonDocument room(uint32_t client = 1) { return host.last(client, "room"); }
  JsonDocument town(uint32_t client = 1) { return host.last(client, "dungeon"); }
  std::string state() { return room()["state"]; }
  std::string send(uint32_t client, const std::string& text) {
    host.sent[client].clear();
    hub->message(client, "{\"t\":\"open\",\"game\":\"dungeon\"}");
    hub->message(client, text);
    return host.last(client, "error")["code"] | "";
  }
  std::string table(uint32_t client, const std::string& type, const std::string& more = "") {
    return send(client, "{\"t\":\"" + type + "\",\"v\":" + room(client)["v"].as<std::string>() + more + "}");
  }
  std::string act(uint32_t client, const std::string& what) { return send(client, "{\"t\":\"do\"," + what + "}"); }
  JsonDocument saved(const std::string& key) {
    JsonDocument doc;
    deserializeJson(doc, host.files[key]);
    return doc;
  }
  void change(const std::string& key, const std::string& path, int value) {
    JsonDocument doc = saved(key);
    doc[path] = value;
    host.files[key].clear();
    serializeJson(doc, host.files[key]);
    restart();
  }
  // Ann and the bots each choose once. Returns whether anything moved.
  bool step(uint32_t people = 1) {
    host.nextRandom = host.nextRandom * 1664525u + 1013904223u;
    for (uint32_t client = 1; client <= people; client++) {
      JsonDocument view = room(client);
      if (view["state"] != "playing" || !waiting(client)) continue;
      int seat = view["you"];
      GameContext ctx{fixedLuck, &host.nextRandom, 0};
      size_t pick = Dungeon().bot()(seat, view["view"].as<JsonObjectConst>(), view["legal"].as<JsonArrayConst>(), ctx);
      std::string move;
      serializeJson(view["legal"][pick], move);
      TEST_ASSERT_EQUAL_STRING("", table(client, "act", ",\"move\":" + move).c_str());
      return true;
    }
    uint32_t before = room()["v"];
    host.now += 1000;
    hub->tick();
    return room()["v"] != before;
  }
  bool waiting(uint32_t client) {
    JsonDocument hubView = host.last(client, "hub");
    if (hubView.isNull()) {
      hub->message(client, "{\"t\":\"sit\",\"game\":\"nothing\"}");
      hub->message(client, "{\"t\":\"sit\",\"game\":\"yacht\",\"seat\":9}");  // refused, with the hub's state
      hubView = host.last(client, "hub");
    }
    for (JsonObjectConst game : hubView["games"].as<JsonArrayConst>()) {
      if (game["title"] == "Dungeon") return game["yourTurn"];
    }
    return false;
  }
  void begin(int bots = 2) {
    TEST_ASSERT_EQUAL_STRING("", table(1, "sit", ",\"seat\":0").c_str());
    for (int i = 1; i <= bots; i++) TEST_ASSERT_EQUAL_STRING("", table(1, "bot", ",\"seat\":" + std::to_string(i)).c_str());
    TEST_ASSERT_EQUAL_STRING("", table(1, "start").c_str());
    TEST_ASSERT_EQUAL_STRING("playing", state().c_str());
  }
};

// What a reward can change, as one line.
static std::string wealth(Fixture& f) {
  JsonDocument world = f.saved("world");
  std::string out = "materials " + world["materials"].as<std::string>() + ", gear " + world["gear"].as<std::string>() +
                    ", meals " + world["meals"].as<std::string>() + ", heroes";
  JsonArrayConst heroes = world["heroes"]["list"];
  for (JsonArrayConst hero : heroes) out += " " + hero[3].as<std::string>();
  return out;
}

// Before each step the power goes after none, one, two... of its saves. Whatever
// the table remembers, the world must have been paid exactly that much.
void test_a_power_cut_at_every_save_never_loses_or_doubles_a_reward() {
  int won = 0, lost = 0, cuts = 0;
  for (uint32_t luck = 1; luck <= 12; luck++) {
    Fixture f(luck);
    f.act(1, "\"do\":\"hero\",\"cls\":0");
    JsonDocument world = f.saved("world");
    world["meals"][2] = 2;
    f.host.files["world"].clear();
    serializeJson(world, f.host.files["world"]);
    f.restart();
    TEST_ASSERT_EQUAL_STRING("", f.act(1, "\"do\":\"pack\",\"meal\":3").c_str());
    f.table(1, "sit", ",\"seat\":0");
    f.table(1, "bot", ",\"seat\":1");
    f.table(1, "bot", ",\"seat\":2");

    bool begun = false;
    for (int steps = 0; f.state() != "over"; steps++) {
      TEST_ASSERT_LESS_THAN(1500, steps);
      auto files = f.host.files;
      uint32_t random = f.host.nextRandom, now = f.host.now;
      auto go = [&] {
        if (begun) return f.step();
        return f.table(1, "start").empty();
      };
      std::string before = wealth(f), tableBefore = f.host.files["room_dungeon"];
      TEST_ASSERT_TRUE(go());
      begun = true;
      std::string after = wealth(f), tableAfter = f.host.files["room_dungeon"];
      auto done = f.host.files;
      uint32_t randomAfter = f.host.nextRandom, nowAfter = f.host.now;
      // Only steps that pay anything save more than the table.
      for (int saves = 0; after != before && saves < 6; saves++) {
        cuts++;
        f.host.files = files;
        f.host.nextRandom = random;
        f.host.now = now;
        f.host.savesLeft = -1;
        f.restart();
        begun = steps > 0;
        f.host.savesLeft = saves;
        go();
        f.host.savesLeft = -1;
        f.restart();
        JsonDocument room = f.saved("room_dungeon");
        TEST_ASSERT_EQUAL(0, room["owed"].size());
        bool moved = f.saved("room_dungeon")["version"] != [&] { JsonDocument d; deserializeJson(d, tableBefore); return d["version"].as<uint32_t>(); }();
        TEST_ASSERT_EQUAL_STRING(moved ? after.c_str() : before.c_str(), wealth(f).c_str());
      }
      // Only the table's save fails, and then the power goes. It will play the
      // step again, so the world must not have been paid for it yet.
      if (after != before) {
        f.host.files = files;
        f.host.nextRandom = random;
        f.host.now = now;
        f.restart();
        begun = steps > 0;
        f.host.failKey = "room_dungeon";
        go();
        f.host.failKey = "";
        f.restart();
        TEST_ASSERT_EQUAL_STRING(before.c_str(), wealth(f).c_str());
      }
      f.host.files = done;
      f.host.nextRandom = randomAfter;
      f.host.now = nowAfter;
      f.restart();
      begun = true;
      TEST_ASSERT_EQUAL_STRING(after.c_str(), wealth(f).c_str());
    }
    JsonDocument end = f.saved("world");
    TEST_ASSERT_EQUAL(1, end["meals"][2].as<int>());  // eaten once
    bool win = f.room()["view"]["outcome"] == "won";
    (win ? won : lost)++;
    TEST_ASSERT_EQUAL(win ? 2 : 1, end["heroes"]["list"][0][3].as<int>());
    TEST_ASSERT_EQUAL(f.room()["view"]["banked"].as<int>(), end["materials"].as<int>());
    TEST_ASSERT_EQUAL(f.room()["view"]["bankedGear"].as<int>(), end["gear"].as<int>());
  }
  printf("delves won %d, lost %d, power cuts %d\n", won, lost, cuts);
  TEST_ASSERT_GREATER_THAN(1, won);
  TEST_ASSERT_GREATER_THAN(1, lost);
  TEST_ASSERT_GREATER_THAN(60, cuts);
}

void test_two_people_and_a_hired_hand() {
  Fixture f(3);
  f.table(1, "sit", ",\"seat\":0");
  f.table(2, "sit", ",\"seat\":1");
  f.table(2, "bot", ",\"seat\":2");
  TEST_ASSERT_EQUAL_STRING("waiting", f.state().c_str());
  f.table(1, "start");
  JsonDocument room = f.room();
  TEST_ASSERT_EQUAL_STRING("Ann", room["view"]["party"][0]["name"]);
  TEST_ASSERT_FALSE(room["view"]["party"][1]["hired"].as<bool>());
  TEST_ASSERT_TRUE(room["view"]["party"][2]["hired"].as<bool>());
  // Between them they are one of each class.
  int classes = 0;
  JsonArrayConst party = room["view"]["party"];
  for (JsonObjectConst hero : party) classes |= 1 << hero["cls"].as<int>();
  TEST_ASSERT_EQUAL(7, classes);
  for (int steps = 0; f.state() != "over"; steps++) {
    TEST_ASSERT_LESS_THAN(1500, steps);
    TEST_ASSERT_TRUE(f.step(2));
  }
  TEST_ASSERT_EQUAL(2, f.saved("world")["heroes"]["list"].size());
}

// Four seats taken doesn't begin a delve, as there is a meal to choose.
void test_a_full_table_waits_for_start() {
  Fixture f;
  f.table(1, "sit", ",\"seat\":0");
  for (int seat = 1; seat < 4; seat++) f.table(1, "bot", ",\"seat\":" + std::to_string(seat));
  TEST_ASSERT_EQUAL_STRING("waiting", f.state().c_str());
  TEST_ASSERT_TRUE(f.room()["canStart"].as<bool>());
}

// The others may only have been waiting for whoever left.
void test_a_bot_takes_over_from_someone_who_had_not_picked() {
  Fixture f;
  f.table(1, "sit", ",\"seat\":0");
  f.table(2, "sit", ",\"seat\":1");
  f.table(1, "start");
  int n = f.room()["view"]["n"];
  TEST_ASSERT_EQUAL_STRING("", f.table(1, "act", ",\"move\":{\"n\":" + std::to_string(n) + ",\"pick\":0}").c_str());
  TEST_ASSERT_FALSE(f.waiting(1));
  TEST_ASSERT_TRUE(f.waiting(2));
  f.table(2, "leave");
  TEST_ASSERT_EQUAL_STRING("paused", f.state().c_str());
  TEST_ASSERT_EQUAL_STRING("", f.table(1, "bot", ",\"seat\":1").c_str());
  TEST_ASSERT_TRUE(f.room()["view"]["n"].as<int>() > n);
  for (int steps = 0; f.state() != "over"; steps++) {
    TEST_ASSERT_LESS_THAN(1500, steps);
    TEST_ASSERT_TRUE(f.step());
  }
}

void test_leaving_keeps_only_what_was_sent_home() {
  for (uint32_t luck = 1; luck < 60; luck++) {
    Fixture f(luck);
    f.begin();
    while (f.state() == "playing" && f.room()["view"]["banked"] == 0) f.step();
    if (f.state() != "playing") continue;
    int banked = f.room()["view"]["banked"];
    TEST_ASSERT_EQUAL(0, f.town()["materials"].as<int>());
    TEST_ASSERT_EQUAL_STRING("", f.table(1, "leave").c_str());
    TEST_ASSERT_EQUAL_STRING("waiting", f.state().c_str());
    TEST_ASSERT_EQUAL(banked, f.town()["materials"].as<int>());
    f.restart();
    TEST_ASSERT_EQUAL(banked, f.town()["materials"].as<int>());
    TEST_ASSERT_EQUAL(1, f.town()["heroes"][0]["level"].as<int>());
    return;
  }
  TEST_FAIL_MESSAGE("nobody reached a campfire");
}

void test_a_new_trip_ends_the_delve_even_if_the_power_goes() {
  for (int saves = -1; saves < 8; saves++) {
    Fixture f;
    f.begin();
    f.send(1, "{\"t\":\"trip\"}");
    std::string trip = f.host.last(1, "trip")["trip"].as<std::string>();
    f.host.nextRandom = 99;
    f.host.savesLeft = saves;
    f.send(1, "{\"t\":\"newtrip\",\"trip\":" + trip + ",\"trophy\":0,\"date\":\"2026-12-23\"}");
    f.host.savesLeft = -1;
    if (saves >= 0) f.restart();
    bool ended = f.saved("world")["seed"].as<std::string>() != trip;
    if (saves < 0) TEST_ASSERT_TRUE(ended);
    TEST_ASSERT_EQUAL_STRING(ended ? "waiting" : "playing", f.state().c_str());
    TEST_ASSERT_EQUAL_STRING("Ann", f.room()["seats"][0]["name"]);
  }
}

// If the world can't be saved, the table holds on to the reward and tries again.
void test_an_unpaid_reward_is_tried_again() {
  Fixture f;
  f.begin();
  JsonDocument room = f.saved("room_dungeon");
  JsonObject owed = room["owed"].to<JsonArray>().add<JsonObject>();
  owed["id"] = 5;
  owed["stake"] = room["stake"];
  owed["loot"]["materials"] = 4;
  f.host.files["room_dungeon"].clear();
  serializeJson(room, f.host.files["room_dungeon"]);
  f.host.failSaves = true;
  f.restart();
  f.host.failSaves = false;
  f.host.now += 11000;
  f.hub->tick();
  TEST_ASSERT_EQUAL(4, f.saved("world")["materials"].as<int>());
  TEST_ASSERT_EQUAL(0, f.saved("room_dungeon")["owed"].size());
  f.restart();
  TEST_ASSERT_EQUAL(4, f.town()["materials"].as<int>());
}

// While the trip can't be read, its delve and what is owed to it must wait.
void test_a_delve_waits_for_an_unreadable_world() {
  Fixture f;
  f.begin();
  JsonDocument room = f.saved("room_dungeon");
  JsonObject owed = room["owed"].to<JsonArray>().add<JsonObject>();
  owed["id"] = 5;
  owed["stake"] = room["stake"];
  owed["loot"]["materials"] = 4;
  f.host.files["room_dungeon"].clear();
  serializeJson(room, f.host.files["room_dungeon"]);
  std::string world = f.host.files["world"];
  f.change("world", "format", 2);
  f.restart();
  f.host.now += 11000;
  f.hub->tick();
  TEST_ASSERT_EQUAL_STRING("playing", f.state().c_str());
  TEST_ASSERT_EQUAL_STRING("unreadable", f.table(1, "leave").c_str());
  TEST_ASSERT_EQUAL(1, f.saved("room_dungeon")["owed"].size());
  f.host.files["world"] = world;
  f.restart();
  TEST_ASSERT_EQUAL_STRING("playing", f.state().c_str());
  TEST_ASSERT_EQUAL(4, f.town()["materials"].as<int>());
}

// As after an update that gives heroes less health than the save has.
void test_a_refused_delve_still_pays_what_it_owes() {
  Fixture f;
  f.begin();
  JsonDocument room = f.saved("room_dungeon");
  JsonObject owed = room["owed"].to<JsonArray>().add<JsonObject>();
  owed["id"] = 5;
  owed["stake"] = room["stake"];
  owed["loot"]["materials"] = 4;
  room["state"]["heroes"][0][4] = 999;
  f.host.files["room_dungeon"].clear();
  serializeJson(room, f.host.files["room_dungeon"]);
  std::string before = f.host.files["room_dungeon"];
  for (int i = 0; i < 2; i++) {  // and only once
    f.restart();
    TEST_ASSERT_EQUAL(4, f.town()["materials"].as<int>());
    TEST_ASSERT_EQUAL_STRING("waiting", f.state().c_str());
    TEST_ASSERT_EQUAL_STRING("Ann", f.room()["seats"][0]["name"]);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), f.host.files["room_dungeon_bad"].c_str());
  TEST_ASSERT_EQUAL_STRING("", f.table(1, "start").c_str());
  TEST_ASSERT_EQUAL_STRING("playing", f.state().c_str());
}

// Nothing is paid until the table that owes it is saved.
void test_a_reward_waits_for_the_table_to_be_saved() {
  Fixture f;
  f.act(1, "\"do\":\"hero\",\"cls\":0");
  JsonDocument world = f.saved("world");
  world["meals"][2] = 1;
  f.host.files["world"].clear();
  serializeJson(world, f.host.files["world"]);
  f.restart();
  f.act(1, "\"do\":\"pack\",\"meal\":3");
  f.host.failKey = "room_dungeon";
  f.begin();
  TEST_ASSERT_EQUAL(1, f.saved("world")["meals"][2].as<int>());
  f.host.failKey = "";
  f.host.now += 11000;
  f.hub->tick();
  TEST_ASSERT_EQUAL(0, f.saved("world")["meals"][2].as<int>());
  TEST_ASSERT_EQUAL(0, f.saved("room_dungeon")["owed"].size());
}

// The party list can't go by name, as two people may share one.
void test_each_hero_says_which_seat_it_is_in() {
  Fixture f;
  f.hub->message(2, "{\"t\":\"hello\",\"token\":\"Bob-token-0123456789\",\"name\":\"Ann\"}");
  f.act(1, "\"do\":\"hero\",\"cls\":0");
  f.act(2, "\"do\":\"hero\",\"cls\":2");
  TEST_ASSERT_TRUE(f.town()["heroes"][0]["seat"].isNull());
  f.table(2, "sit", ",\"seat\":0");
  f.table(1, "sit", ",\"seat\":1");
  TEST_ASSERT_EQUAL(1, f.town()["heroes"][0]["seat"].as<int>());
  TEST_ASSERT_EQUAL(0, f.town()["heroes"][1]["seat"].as<int>());
  f.table(2, "leave");
  TEST_ASSERT_TRUE(f.town()["heroes"][1]["seat"].isNull());
}

void test_heroes() {
  Fixture f;
  TEST_ASSERT_EQUAL_STRING("bad_message", f.act(1, "\"do\":\"hero\",\"cls\":3").c_str());
  TEST_ASSERT_EQUAL_STRING("bad_message", f.act(1, "\"do\":\"fit\",\"gear\":1").c_str());
  TEST_ASSERT_EQUAL_STRING("", f.act(1, "\"do\":\"hero\",\"cls\":2").c_str());
  TEST_ASSERT_EQUAL_STRING("no_gear", f.act(1, "\"do\":\"fit\",\"gear\":1").c_str());
  TEST_ASSERT_EQUAL_STRING("no_meal", f.act(1, "\"do\":\"pack\",\"meal\":1").c_str());
  TEST_ASSERT_EQUAL_STRING("bad_message", f.act(1, "\"do\":\"pack\",\"meal\":7").c_str());
  f.change("world", "gear", 2);
  int health = f.town()["heroes"][0]["health"];
  f.act(1, "\"do\":\"fit\",\"gear\":1");
  f.act(1, "\"do\":\"fit\",\"gear\":1");  // the same tap again
  TEST_ASSERT_EQUAL(1, f.town()["gear"].as<int>());
  TEST_ASSERT_EQUAL(health + 2, f.town()["heroes"][0]["health"].as<int>());

  // Latecomers start one level below the highest.
  JsonDocument world = f.saved("world");
  world["heroes"]["list"][0][3] = 4;
  f.host.files["world"].clear();
  serializeJson(world, f.host.files["world"]);
  f.restart();
  f.act(2, "\"do\":\"hero\",\"cls\":0");
  TEST_ASSERT_EQUAL(3, f.town()["heroes"][1]["level"].as<int>());

  // A new phone takes over the old one's hero, once however often it is tapped.
  for (int tap = 0; tap < 2; tap++) TEST_ASSERT_EQUAL_STRING("", f.act(2, "\"do\":\"claim\",\"who\":0").c_str());
  JsonDocument bob = f.town(2);
  TEST_ASSERT_TRUE(bob["heroes"][0]["mine"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("Bob", bob["heroes"][0]["name"]);
  TEST_ASSERT_EQUAL_STRING("Ann", bob["heroes"][1]["name"]);
  TEST_ASSERT_TRUE(f.town(1)["heroes"][1]["mine"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("bad_message", f.act(3, "\"do\":\"claim\",\"who\":2").c_str());
  // Nobody's token goes to the phones.
  std::string sent;
  serializeJson(bob, sent);
  TEST_ASSERT_TRUE(sent.find("token") == std::string::npos);
}

void test_a_trip_from_before_the_dungeon_still_loads() {
  Fixture f;
  JsonDocument doc = f.saved("world");
  for (const char* key : {"heroes", "materials", "gear", "paid"}) doc.remove(key);
  doc["money"] = 33;
  f.host.files["world"].clear();
  serializeJson(doc, f.host.files["world"]);
  f.restart();
  TEST_ASSERT_EQUAL(33, f.host.last(1, "world")["money"].as<int>());
  f.begin();
}

void test_the_world_stays_small_with_many_heroes() {
  Fixture f;
  JsonDocument doc = f.saved("world");
  JsonArray list = doc["heroes"]["list"].to<JsonArray>();
  for (size_t i = 0; i < Heroes::kMax; i++) {
    JsonArray hero = list.add<JsonArray>();
    hero.add(std::string(62, 'x') + std::to_string(10 + i));
    hero.add("Sixteen letters!");
    for (int value : {1, 5, 3}) hero.add(value);
  }
  JsonArray paid = doc["paid"].to<JsonArray>();
  for (size_t i = 0; i < World::kPaid; i++) paid.add(4000000000u + i);
  std::string out;
  serializeJson(doc, out);
  // What the shop and camp may take is checked in their own tests.
  TEST_ASSERT_LESS_THAN(World::kMaxSave / 2, out.size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_power_cut_at_every_save_never_loses_or_doubles_a_reward);
  RUN_TEST(test_two_people_and_a_hired_hand);
  RUN_TEST(test_a_full_table_waits_for_start);
  RUN_TEST(test_a_bot_takes_over_from_someone_who_had_not_picked);
  RUN_TEST(test_leaving_keeps_only_what_was_sent_home);
  RUN_TEST(test_a_new_trip_ends_the_delve_even_if_the_power_goes);
  RUN_TEST(test_an_unpaid_reward_is_tried_again);
  RUN_TEST(test_a_delve_waits_for_an_unreadable_world);
  RUN_TEST(test_a_refused_delve_still_pays_what_it_owes);
  RUN_TEST(test_a_reward_waits_for_the_table_to_be_saved);
  RUN_TEST(test_each_hero_says_which_seat_it_is_in);
  RUN_TEST(test_heroes);
  RUN_TEST(test_a_trip_from_before_the_dungeon_still_loads);
  RUN_TEST(test_the_world_stays_small_with_many_heroes);
  return UNITY_END();
}
