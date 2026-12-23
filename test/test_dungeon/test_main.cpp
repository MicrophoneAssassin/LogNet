#include <unity.h>

#include <string>
#include <vector>

#include "../support/delves.h"

void setUp() {}
void tearDown() {}

static JsonDocument movesOf(const Dungeon& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  return doc;
}

static std::string saved(const Dungeon& game) {
  JsonDocument doc;
  game.save(doc.to<JsonObject>());
  std::string out;
  serializeJson(doc, out);
  return out;
}

static bool tap(Dungeon& game, int seat, const std::string& json, Luck& luck) {
  JsonDocument move;
  deserializeJson(move, json);
  return game.apply(seat, move.as<JsonVariantConst>(), luck.ctx);
}

static std::string act(const Dungeon& game, const std::string& what) {
  return "{\"n\":" + std::to_string(seen(game, 0)["n"].as<int>()) + "," + what + "}";
}

// Walks bots forward until a delve is at `phase`, trying seeds until one gets there.
static Dungeon reach(const std::string& phase, const Party& party, uint32_t* seed) {
  for (*seed = 1; *seed < 500; (*seed)++) {
    Luck luck(*seed);
    Dungeon game;
    begin(game, party, luck);
    int players = static_cast<int>(party.size());
    for (int moves = 0; !game.over() && moves < 2000; moves++) {
      if (seen(game, 0)["phase"] == phase) return game;
      nextMove(game, players, luck);
    }
  }
  TEST_FAIL_MESSAGE("no delve reached that phase");
  return {};
}

// --- Rules -------------------------------------------------------------------

void test_a_delve_has_eight_rooms_two_fires_and_a_boss() {
  for (uint32_t seed = 1; seed < 100; seed++) {
    Luck luck(seed);
    Dungeon game;
    begin(game, partyOf("FSMF", 5), luck);
    std::vector<std::string> phases(Dungeon::kStages);
    while (!game.over()) {
      JsonDocument view = seen(game, 0);
      if (view["phase"] != "path") phases[view["stage"].as<int>()] = view["phase"].as<std::string>();
      nextMove(game, 4, luck);
    }
    if (game.outcome() != Dungeon::kWon) continue;
    TEST_ASSERT_EQUAL_STRING("camp", phases[3].c_str());
    TEST_ASSERT_EQUAL_STRING("camp", phases[7].c_str());
    TEST_ASSERT_EQUAL_STRING("fight", phases[10].c_str());
    int fights = 0;
    for (const std::string& phase : phases) fights += phase == "fight";
    TEST_ASSERT_EQUAL_INT(5, fights);  // four and the boss
    return;
  }
  TEST_FAIL_MESSAGE("nobody ever won");
}

void test_picks_wait_for_everyone_and_can_change() {
  uint32_t seed;
  Dungeon game = reach("fight", partyOf("FS"), &seed);
  Luck luck(seed);
  begin(game, partyOf("FS", 1, false), luck);
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"pick\":0"), luck));
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"pick\":1"), luck));
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"pick\":0"), luck));
  TEST_ASSERT_EQUAL_STRING("path", seen(game, 0)["phase"].as<const char*>());
  std::string old = act(game, "\"pick\":0");
  TEST_ASSERT_TRUE(tap(game, 1, old, luck));
  TEST_ASSERT_FALSE(tap(game, 1, old, luck));  // the choice has moved on
}

void test_a_split_party_rolls_for_it() {
  Luck luck(5);
  Dungeon game;
  begin(game, partyOf("FS", 1, false), luck);
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"pick\":0"), luck));
  TEST_ASSERT_TRUE(tap(game, 1, act(game, "\"pick\":1"), luck));
  TEST_ASSERT_TRUE(seen(game, 0)["phase"] != "path");
}

void test_a_split_ends_even_if_the_dice_always_tie() {
  uint32_t state = 0;
  GameContext stuck{[](void*) -> uint32_t { return 0; }, &state, 0};
  Dungeon game;
  game.setParty(partyOf("FS", 1, false));
  game.start(2, 0, stuck);
  for (int seat = 0; seat < 2; seat++) {
    JsonDocument legal = movesOf(game, seat);
    TEST_ASSERT_TRUE(game.apply(seat, legal[seat].as<JsonVariantConst>(), stuck));
  }
  TEST_ASSERT_TRUE(seen(game, 0)["phase"] != "path");
}

void test_hired_hands_leave_the_choosing_to_people() {
  Luck luck(5);
  Dungeon game;
  Party party = partyOf("FS", 1, false);
  party[1].hired = true;
  begin(game, party, luck);
  TEST_ASSERT_EQUAL_INT(2, movesOf(game, 0).size());
  TEST_ASSERT_EQUAL_INT(0, movesOf(game, 1).size());
}

void test_only_the_scout_sees_a_trap_and_only_the_mage_reads_a_door() {
  struct Case {
    const char* phase;
    const char* party;
    int reader;
  };
  for (Case c : {Case{"trap", "FSM", 1}, Case{"door", "FSM", 2}}) {
    uint32_t seed;
    Dungeon game = reach(c.phase, partyOf(c.party), &seed);
    for (int viewer = kSpectator; viewer < 3; viewer++) {
      JsonDocument view = seen(game, viewer);
      TEST_ASSERT_EQUAL(viewer == c.reader, view["secret"].is<int>());
      TEST_ASSERT_TRUE(view["said"].is<int>());  // the reader here is a hired hand
    }
  }
}

void test_a_person_keeps_the_secret_to_themselves() {
  uint32_t seed;
  Dungeon game = reach("trap", partyOf("FS", 1, false), &seed);
  TEST_ASSERT_FALSE(seen(game, 0)["said"].is<int>());
  TEST_ASSERT_TRUE(seen(game, 1)["secret"].is<int>());
}

void test_a_party_with_no_reader_is_never_stuck() {
  for (const char* phase : {"trap", "door"}) {
    uint32_t seed;
    Dungeon game = reach(phase, partyOf("FF"), &seed);
    Luck luck(seed);
    TEST_ASSERT_FALSE(seen(game, 0)["said"].is<int>());
    int stage = seen(game, 0)["stage"];
    while (seen(game, 0)["phase"] == phase) TEST_ASSERT_TRUE(nextMove(game, 2, luck));
    TEST_ASSERT_TRUE(seen(game, 0)["stage"].as<int>() > stage);
  }
}

void test_going_home_keeps_everything_and_going_deeper_keeps_half() {
  uint32_t seed = 1;
  Dungeon game = reach("camp", partyOf("FSMF", 5), &seed);
  Luck luck(seed);
  int pot = seen(game, 0)["pot"];
  TEST_ASSERT_TRUE(pot > 0);
  std::string before = saved(game);

  for (int seat = 0; seat < 4; seat++) TEST_ASSERT_TRUE(tap(game, seat, act(game, "\"pick\":0"), luck));
  TEST_ASSERT_EQUAL_INT(Dungeon::kHome, game.outcome());
  TEST_ASSERT_EQUAL_INT(pot, game.materials());

  JsonDocument doc;
  deserializeJson(doc, before);
  TEST_ASSERT_TRUE(game.restore(doc.as<JsonObjectConst>()));
  for (int seat = 0; seat < 4; seat++) TEST_ASSERT_TRUE(tap(game, seat, act(game, "\"pick\":1"), luck));
  TEST_ASSERT_EQUAL_INT(pot - pot / 2, game.materials());
  TEST_ASSERT_EQUAL_INT(pot / 2, seen(game, 0)["pot"].as<int>());
}

void test_losing_drops_only_what_was_carried() {
  int lost = 0;
  for (uint32_t seed = 1; seed < 300 && lost < 20; seed++) {
    Luck luck(seed);
    Dungeon game;
    begin(game, partyOf("MM"), luck, true);
    int banked = 0;
    while (!game.over()) {
      banked = game.materials();
      nextMove(game, 2, luck);
    }
    if (game.outcome() != Dungeon::kLost) continue;
    lost++;
    TEST_ASSERT_EQUAL_INT(banked, game.materials());
    TEST_ASSERT_EQUAL_INT(0, seen(game, 0)["pot"].as<int>());
  }
  TEST_ASSERT_TRUE(lost > 0);
}

void test_the_fighter_must_get_past_the_front_row() {
  for (uint32_t seed = 1; seed < 500; seed++) {
    Luck luck(seed);
    Dungeon game;
    begin(game, partyOf("FS", 1, false), luck);
    TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"pick\":0"), luck));
    TEST_ASSERT_TRUE(tap(game, 1, act(game, "\"pick\":0"), luck));
    JsonDocument view = seen(game, 0);
    if (view["phase"] != "fight" || view["enemies"][0]["front"] == view["enemies"][1]["front"]) continue;
    int back = view["enemies"][0]["front"].as<bool>() ? 1 : 0;
    std::string attack = act(game, "\"do\":\"attack\",\"at\":" + std::to_string(back));
    TEST_ASSERT_FALSE(tap(game, 0, attack, luck));
    TEST_ASSERT_TRUE(tap(game, 1, attack, luck));
    return;
  }
  TEST_FAIL_MESSAGE("no fight with both rows");
}

// Hitting everyone would make these stronger the bigger the party.
void test_a_blast_hits_the_two_weakest() {
  uint32_t seed;
  Dungeon game = reach("fight", partyOf("MMMM"), &seed);
  JsonDocument doc;
  deserializeJson(doc, saved(game));
  const int hp[] = {40, 31, 50, 32};
  for (int i = 0; i < 4; i++) {
    doc["enemies"][i][1] = hp[i];
    doc["enemies"][i][2] = 60;
    doc["heroes"][i][6] = 4;  // the die
    doc["heroes"][i][8] = 2;  // blasts left
    doc["heroes"][i][9] = 0;
  }
  TEST_ASSERT_TRUE(game.restore(doc.as<JsonObjectConst>()));
  Luck luck(1);
  int each = seen(game, 0)["party"][0]["big"];
  TEST_ASSERT_GREATER_THAN(0, each);
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"do\":\"skill\""), luck));
  for (int seat = 1; seat < 4; seat++) TEST_ASSERT_TRUE(tap(game, seat, act(game, "\"do\":\"guard\""), luck));
  JsonDocument view = seen(game, 0);
  TEST_ASSERT_EQUAL(40, view["enemies"][0]["hp"].as<int>());
  TEST_ASSERT_EQUAL(31 - each, view["enemies"][1]["hp"].as<int>());
  TEST_ASSERT_EQUAL(50, view["enemies"][2]["hp"].as<int>());
  TEST_ASSERT_EQUAL(32 - each, view["enemies"][3]["hp"].as<int>());
}

void test_each_hero_rerolls_once_a_fight() {
  uint32_t seed;
  Dungeon game = reach("fight", partyOf("FS", 1, false), &seed);
  Luck luck(seed);
  if (seen(game, 0)["party"][0]["rerolls"] == 0) return;
  TEST_ASSERT_TRUE(tap(game, 0, act(game, "\"do\":\"reroll\""), luck));
  TEST_ASSERT_FALSE(tap(game, 0, act(game, "\"do\":\"reroll\""), luck));
}

void test_a_save_loads_at_every_move() {
  for (uint32_t seed = 1; seed <= 20; seed++) {
    Luck luck(seed), other(seed);
    Dungeon game, copy;
    Party party = partyOf(seed % 2 ? "FSM" : "MSFF", 1 + seed % 5);
    begin(game, party, luck, seed % 3 == 0, static_cast<Dungeon::Meal>(seed % Dungeon::kMealCount));
    begin(copy, party, other);
    int players = static_cast<int>(party.size());
    while (!game.over()) {
      JsonDocument doc;
      deserializeJson(doc, saved(game));
      TEST_ASSERT_TRUE(copy.restore(doc.as<JsonObjectConst>()));
      TEST_ASSERT_EQUAL_STRING(saved(game).c_str(), saved(copy).c_str());
      nextMove(game, players, luck);
    }
  }
}

void test_a_bad_save_is_refused() {
  Luck luck(1);
  Dungeon game;
  begin(game, partyOf("FS"), luck);
  std::string good = saved(game);
  for (const char* key : {"players", "phase", "stage", "n", "map", "heroes"}) {
    JsonDocument doc;
    deserializeJson(doc, good);
    doc[key] = -1;
    TEST_ASSERT_FALSE(game.restore(doc.as<JsonObjectConst>()));
    TEST_ASSERT_EQUAL_STRING(good.c_str(), saved(game).c_str());
  }
}

void test_a_save_that_would_get_stuck_is_refused() {
  uint32_t seed;
  Dungeon game = reach("fight", partyOf("FS"), &seed);
  JsonDocument doc;
  deserializeJson(doc, saved(game));
  for (JsonArray hero : doc["heroes"].as<JsonArray>()) hero[4] = 0;  // nobody standing
  TEST_ASSERT_FALSE(game.restore(doc.as<JsonObjectConst>()));

  Luck luck(1);
  begin(game, partyOf("FS"), luck);
  deserializeJson(doc, saved(game));
  doc["heroes"][0][11] = 2;  // a third path
  TEST_ASSERT_FALSE(game.restore(doc.as<JsonObjectConst>()));
}

void test_random_players_always_finish() {
  for (uint32_t seed = 1; seed <= 200; seed++) {
    Luck luck(seed);
    Dungeon game;
    begin(game, partyOf("MFS", 1, false), luck);
    for (int moves = 0; !game.over(); moves++) {
      TEST_ASSERT_TRUE(moves < 20000);
      randomMove(game, static_cast<int>(luck.ctx.next() % 3), luck.ctx);
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_delve_has_eight_rooms_two_fires_and_a_boss);
  RUN_TEST(test_picks_wait_for_everyone_and_can_change);
  RUN_TEST(test_a_split_party_rolls_for_it);
  RUN_TEST(test_a_split_ends_even_if_the_dice_always_tie);
  RUN_TEST(test_hired_hands_leave_the_choosing_to_people);
  RUN_TEST(test_only_the_scout_sees_a_trap_and_only_the_mage_reads_a_door);
  RUN_TEST(test_a_person_keeps_the_secret_to_themselves);
  RUN_TEST(test_a_party_with_no_reader_is_never_stuck);
  RUN_TEST(test_going_home_keeps_everything_and_going_deeper_keeps_half);
  RUN_TEST(test_losing_drops_only_what_was_carried);
  RUN_TEST(test_the_fighter_must_get_past_the_front_row);
  RUN_TEST(test_a_blast_hits_the_two_weakest);
  RUN_TEST(test_each_hero_rerolls_once_a_fight);
  RUN_TEST(test_a_save_loads_at_every_move);
  RUN_TEST(test_a_bad_save_is_refused);
  RUN_TEST(test_a_save_that_would_get_stuck_is_refused);
  RUN_TEST(test_random_players_always_finish);
  return UNITY_END();
}
