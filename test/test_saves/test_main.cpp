// Saves from earlier versions, in test/saves. They must load, keep everything,
// and still mean the same. Never edit those files or drop one: add a folder for
// each release that players used. See "Saving" in docs/bobtown.md.

#include <unity.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include "../support/fake_host.h"
#include "games/catalog.h"
#include "games/dungeon_tables.h"

namespace fs = std::filesystem;

void setUp() {}
void tearDown() {}

struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;

  explicit Fixture(const fs::path& folder) {
    for (const auto& file : fs::directory_iterator(folder)) {
      std::ifstream in(file.path(), std::ios::binary);
      host.files[file.path().stem().string()].assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    restart();
  }
  void restart() {
    hub = std::make_unique<Hub>(host);
    addAllGames(*hub);
    hub->connected(1);
    tell("{\"t\":\"hello\",\"token\":\"ann-token-0123456789\",\"name\":\"Ann\"}");
  }
  void tell(const std::string& text) { hub->message(1, text); }
  JsonDocument page(const std::string& name) {
    host.sent.clear();
    tell("{\"t\":\"follow\",\"page\":\"" + name + "\"}");
    return host.last(1, name);
  }
  JsonDocument saved(const std::string& key) {
    JsonDocument doc;
    deserializeJson(doc, host.files[key]);
    return doc;
  }
  void put(const std::string& key, const JsonDocument& doc) {
    host.files[key].clear();
    serializeJson(doc, host.files[key]);
  }
};

// Whether everything in `was` is still in `now`, which may have more.
static bool kept(JsonVariantConst was, JsonVariantConst now) {
  if (was.is<JsonObjectConst>()) {
    for (JsonPairConst pair : was.as<JsonObjectConst>()) {
      if (!kept(pair.value(), now[pair.key()])) return false;
    }
    return now.is<JsonObjectConst>();
  }
  if (was.is<JsonArrayConst>()) {
    for (size_t i = 0; i < was.size(); i++) {
      if (!kept(was[i], now[i])) return false;
    }
    return now.is<JsonArrayConst>() && now.size() >= was.size();
  }
  return was == now;
}

static std::vector<fs::path> releases() {
  std::vector<fs::path> folders;
  for (const auto& entry : fs::directory_iterator("test/saves")) folders.push_back(entry.path());
  return folders;
}

void test_every_old_save_still_loads_whole() {
  TEST_ASSERT_GREATER_THAN(0, releases().size());
  for (const fs::path& folder : releases()) {
    Fixture f(folder);
    std::string name = folder.string();
    TEST_ASSERT_EQUAL_MESSAGE(0, f.host.logs.size(), name.c_str());
    JsonDocument world = f.saved("world"), room = f.saved("room_dungeon");
    f.page("shop");
    // Something that changes nothing, but saves.
    f.tell("{\"t\":\"do\",\"do\":\"price\",\"fish\":0,\"level\":" + world["shop"]["price"][0].as<std::string>() + "}");
    f.tell("{\"t\":\"hello\",\"token\":\"ann-token-0123456789\",\"name\":\"Annie\"}");
    f.tell("{\"t\":\"hello\",\"token\":\"ann-token-0123456789\",\"name\":\"Ann\"}");
    JsonDocument worldNow = f.saved("world"), roomNow = f.saved("room_dungeon");
    TEST_ASSERT_GREATER_THAN(world["clock"]["start"].as<int>(), worldNow["clock"]["start"].as<int>());
    TEST_ASSERT_GREATER_THAN(room["version"].as<int>(), roomNow["version"].as<int>());
    world["clock"].remove("start");
    room.remove("version");
    if (world["visitors"]["kind"] == 0) {  // nobody needs to know about one who has left
      for (const char* key : {"which", "leaves", "fish", "fact"}) world["visitors"].remove(key);
    }
    TEST_ASSERT_TRUE_MESSAGE(kept(world, worldNow), name.c_str());
    TEST_ASSERT_TRUE_MESSAGE(kept(room, roomNow), name.c_str());
    TEST_ASSERT_EQUAL(f.saved("shelf")["list"].size(), f.page("camp")["shelf"].size());
    JsonDocument journal = f.page("journal");
    TEST_ASSERT_GREATER_THAN(0, journal["list"].size());
    TEST_ASSERT_EQUAL(1, journal["trips"].size());
  }
}

// Saves hold places in these lists, so each entry must keep its place. Add new
// ones at the end, here too.
void test_numbers_in_saves_keep_their_meaning() {
  Fixture f("test/saves/0.0.5");
  JsonDocument world = f.saved("world");
  for (int i = 0; i < kFish; i++) {
    world["shop"]["caught"][i] = 1;
    world["shop"]["known"][i] = 1 << (i % kFacts);
    world["fish"][i] = 1;
  }
  world["shop"]["levels"][0] = 0;
  world["shop"]["levels"][1] = 0;
  world["shop"]["levels"][2] = 0;
  f.put("world", world);
  f.restart();
  JsonDocument shop = f.page("shop");
  const char* const fish[] = {"bluegill", "perch", "crappie", "bullhead", "carp", "smallmouth bass", "largemouth bass", "rainbow trout", "walleye", "catfish", "pike", "lake sturgeon"};
  int n = 0;
  for (const char* name : fish) TEST_ASSERT_EQUAL_STRING(name, shop["fish"][n++]["name"]);
  n = 0;
  for (const char* fact : {"spot", "depth", "time", "likesBait", "likes", "hates"}) TEST_ASSERT_FALSE_MESSAGE(shop["fish"][n++][fact].isNull(), fact);
  n = 0;
  for (const char* gear : {"a steadier rod", "more shelves", "a rowboat"}) TEST_ASSERT_EQUAL_STRING(gear, shop["gear"][n++]["next"]);
  n = 1;
  for (int price : {4, 7, 10, 18}) TEST_ASSERT_EQUAL(price, shop["bait"][n++]["price"].as<int>());  // corn, minnows, crayfish, fireflies

  JsonDocument camp = f.page("camp");
  n = 0;
  for (const char* name : {"woodshed", "kitchen", "smokehouse", "workshop"}) TEST_ASSERT_EQUAL_STRING(name, camp["buildings"][n++]["name"]);
  n = 0;
  for (const char* name : {"trail mix", "berry pancakes", "mushroom stew", "fried fish", "fish chowder", "shore dinner"}) TEST_ASSERT_EQUAL_STRING(name, camp["meals"][n++]["name"]);
  n = 0;
  for (const char* name : {"flag", "garden gnome", "lawn flamingo", "string of lights", "hammock", "red canoe", "carved bear", "arcade sign"}) TEST_ASSERT_EQUAL_STRING(name, camp["prizes"][n++]["name"]);
  n = 0;
  for (const char* name : {"Fighter", "Scout", "Mage"}) TEST_ASSERT_EQUAL_STRING(name, delve::kClassNames[n++]);

  // The rest are only sent one at a time.
  auto with = [&](auto change) {
    JsonDocument doc = world;
    change(doc);
    f.put("world", doc);
    f.restart();
    return f.page("camp");
  };
  n = 0;
  for (const char* label : {"Leave out a fish", "Toss it a snack", "Share lunch", "Sell 8 wood", "Weigh it down with a log", "Fill your hats", "Bait a jar with jam", "Pack a lunch and saw it up", "Buy a bucket, $6", "Swap food for wood", "Build up the fire", "Patch it up", "Take the fish", "Pack food and help", "Set out a few crumbs"}) {
    n++;
    JsonDocument page = with([&](JsonDocument& doc) { doc["camp"]["event"] = n; });
    TEST_ASSERT_EQUAL_STRING(label, page["event"]["choices"][0]["label"]);
  }
  n = 0;
  for (const char* task : {"Land 4 fish", "Land 2 fish at night", "Fill 2 orders at the shop", "Cook 2 meals", "Bring in 24 wood", "Bring in 12 food", "Bring back 4 materials from the woods", "Beat the Hollow Bear"}) {
    JsonDocument page = with([&](JsonDocument& doc) { doc["visitors"]["quest"] = n; });
    TEST_ASSERT_EQUAL_STRING(task, page["quest"]["task"]);
    n++;
  }
  const std::vector<std::vector<const char*>> visitors = {
      {"A retired angler", "A canoeist", "A birdwatcher", "The mail carrier"},
      {"A whittler", "A traveling smith", "A boat builder", "A scout leader", "A boy with a jar", "A carnival worker"},
      {"A schoolteacher", "A night owl", "A cafe owner", "A lost family", "A trail keeper", "A botanist", "A collector", "An old hunter"}};
  for (size_t kind = 0; kind < visitors.size(); kind++) {
    for (size_t which = 0; which < visitors[kind].size(); which++) {
      JsonDocument page = with([&](JsonDocument& doc) {
        doc["visitors"]["kind"] = kind + 1;
        doc["visitors"]["which"] = which;
      });
      TEST_ASSERT_EQUAL_STRING(visitors[kind][which], page["visitor"]["who"]);
    }
  }
  n = 0;
  for (const char* who : {"Marge", "Old Pete", "The camp cook", "Doris", "Ranger Lou", "The Hendersons", "Skip", "Aunt Vi"}) {
    with([&](JsonDocument& doc) { doc["shop"]["orders"][0][1] = n; });
    TEST_ASSERT_EQUAL_STRING(who, f.page("shop")["orders"][0]["who"]);
    n++;
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_old_save_still_loads_whole);
  RUN_TEST(test_numbers_in_saves_keep_their_meaning);
  return UNITY_END();
}
