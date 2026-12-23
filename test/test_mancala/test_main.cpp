#include <unity.h>

#include <random>
#include <string>
#include <vector>

#include "../support/bots.h"
#include "games/mancala.h"

static GameContext ctx{[](void*) -> uint32_t { return 0; }, nullptr, 0};

void setUp() {}
void tearDown() {}

static bool play(Game& game, int seat, int pit) {
  JsonDocument move;
  move.set(pit);
  return game.apply(seat, move.as<JsonVariantConst>(), ctx);
}

static std::vector<int> legal(const Game& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  std::vector<int> moves;
  for (JsonVariantConst move : doc.as<JsonArrayConst>()) moves.push_back(move.as<int>());
  return moves;
}

static JsonDocument view(const Game& game) {
  JsonDocument doc;
  game.view(kSpectator, doc.to<JsonObject>());
  return doc;
}

static std::vector<int> pits(const Game& game) {
  JsonDocument seen = view(game);
  std::vector<int> cells;
  for (JsonVariantConst seeds : seen["pits"].as<JsonArrayConst>()) cells.push_back(seeds.as<int>());
  return cells;
}

static std::string saved(const Game& game) {
  JsonDocument doc;
  game.save(doc.to<JsonObject>());
  std::string out;
  serializeJson(doc, out);
  return out;
}

static bool restore(Game& game, const std::string& json) {
  JsonDocument doc;
  deserializeJson(doc, json);
  return game.restore(doc.as<JsonObjectConst>());
}

// A state as save() writes it, before any move has been marked.
static std::string state(const std::vector<int>& cells, int turn) {
  std::string json = "{\"pits\":[";
  for (size_t i = 0; i < cells.size(); i++) json += (i ? "," : "") + std::to_string(cells[i]);
  return json + "],\"turn\":" + std::to_string(turn) + ",\"from\":-1,\"to\":-1,\"took\":0}";
}

static void expectPits(const Game& game, const std::vector<int>& expected) {
  std::vector<int> cells = pits(game);
  TEST_ASSERT_EQUAL(expected.size(), cells.size());
  TEST_ASSERT_EQUAL_INT_ARRAY(expected.data(), cells.data(), expected.size());
}

void test_starter_moves_first() {
  for (int starter : {0, 1}) {
    Mancala game;
    game.start(2, starter, ctx);
    expectPits(game, {4, 4, 4, 4, 4, 4, 0, 4, 4, 4, 4, 4, 4, 0});
    TEST_ASSERT_EQUAL(6, legal(game, starter).size());
    TEST_ASSERT_EQUAL(0, legal(game, 1 - starter).size());
    TEST_ASSERT_FALSE(play(game, 1 - starter, 0));
    TEST_ASSERT_TRUE(view(game)["last"].isNull());
    TEST_ASSERT_EQUAL(starter, view(game)["turn"].as<int>());
  }
}

void test_last_seed_in_own_store_moves_again() {
  Mancala game;
  game.start(2, 0, ctx);
  TEST_ASSERT_TRUE(play(game, 0, 2));
  expectPits(game, {4, 4, 0, 5, 5, 5, 1, 4, 4, 4, 4, 4, 4, 0});
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["turn"].as<int>());
  TEST_ASSERT_TRUE(seen["last"]["again"].as<bool>());
  TEST_ASSERT_EQUAL(6, seen["last"]["to"].as<int>());
  TEST_ASSERT_TRUE(legal(game, 0) == std::vector<int>({0, 1, 3, 4, 5}));
  TEST_ASSERT_TRUE(play(game, 0, 0));
  TEST_ASSERT_EQUAL(1, view(game)["turn"].as<int>());
  TEST_ASSERT_FALSE(view(game)["last"]["again"].as<bool>());
}

void test_sowing_skips_the_other_store() {
  for (int seat : {0, 1}) {
    std::vector<int> cells(14, 0);
    int base = seat * 7;
    cells[base + 5] = 10;
    cells[base + 2] = 1;  // so the last seed makes no capture
    cells[(base + 7) % 14] = 37;
    Mancala game;
    TEST_ASSERT_TRUE(restore(game, state(cells, seat)));
    TEST_ASSERT_TRUE(play(game, seat, 5));
    std::vector<int> after = pits(game);
    TEST_ASSERT_EQUAL(1, after[base + 6]);
    TEST_ASSERT_EQUAL(0, after[(base + 13) % 14]);  // the other store
    TEST_ASSERT_EQUAL(1, after[base]);
    TEST_ASSERT_EQUAL(1, after[base + 1]);
    TEST_ASSERT_EQUAL(2, after[base + 2]);
  }
}

void test_captures() {
  for (int seat : {0, 1}) {
    int base = seat * 7, other = 7 - base;
    std::vector<int> cells(14, 0);
    cells[base] = 2;       // lands in the empty pit 2
    cells[base + 5] = 1;
    cells[other + 3] = 9;  // the pit facing it
    cells[other] = 36;
    Mancala game;
    TEST_ASSERT_TRUE(restore(game, state(cells, seat)));
    TEST_ASSERT_TRUE(play(game, seat, 0));
    std::vector<int> after = pits(game);
    TEST_ASSERT_EQUAL(10, after[base + 6]);
    TEST_ASSERT_EQUAL(0, after[base + 2]);
    TEST_ASSERT_EQUAL(0, after[other + 3]);
    TEST_ASSERT_EQUAL(10, view(game)["last"]["took"].as<int>());
    TEST_ASSERT_EQUAL(1 - seat, view(game)["turn"].as<int>());
  }
}

void test_no_capture_from_an_empty_or_far_pit() {
  // Nothing facing it.
  Mancala game;
  TEST_ASSERT_TRUE(restore(game, state({1, 0, 0, 0, 0, 1, 0, 46, 0, 0, 0, 0, 0, 0}, 0)));
  TEST_ASSERT_TRUE(play(game, 0, 0));
  expectPits(game, {0, 1, 0, 0, 0, 1, 0, 46, 0, 0, 0, 0, 0, 0});
  // Ending on the other side takes nothing.
  TEST_ASSERT_TRUE(restore(game, state({1, 0, 0, 0, 0, 2, 0, 0, 40, 0, 0, 0, 5, 0}, 0)));
  TEST_ASSERT_TRUE(play(game, 0, 5));
  TEST_ASSERT_EQUAL(1, pits(game)[7]);
  TEST_ASSERT_EQUAL(0, view(game)["last"]["took"].as<int>());
}

static void expectOver(Mancala& game, int winner) {
  TEST_ASSERT_TRUE(game.over());
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["turn"].isNull());
  if (winner < 0) {
    TEST_ASSERT_TRUE(seen["winner"].isNull());
  } else {
    TEST_ASSERT_EQUAL(winner, seen["winner"].as<int>());
  }
  TEST_ASSERT_EQUAL(0, legal(game, 0).size());
  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
}

void test_the_game_ends_and_sweeps() {
  Mancala game;
  // Emptying your own side gives the other player what is left on theirs.
  TEST_ASSERT_TRUE(restore(game, state({0, 0, 0, 0, 0, 1, 20, 3, 0, 0, 0, 0, 4, 20}, 0)));
  TEST_ASSERT_TRUE(play(game, 0, 5));
  expectPits(game, {0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0, 0, 27});
  expectOver(game, 1);
  TEST_ASSERT_FALSE(view(game)["last"]["again"].as<bool>());

  // A capture that empties the other side ends it too.
  TEST_ASSERT_TRUE(restore(game, state({1, 0, 1, 0, 0, 0, 22, 0, 0, 0, 0, 3, 0, 21}, 0)));
  TEST_ASSERT_TRUE(play(game, 0, 0));
  expectPits(game, {0, 0, 0, 0, 0, 0, 27, 0, 0, 0, 0, 0, 0, 21});
  expectOver(game, 0);

  // 24 each is a draw.
  TEST_ASSERT_TRUE(restore(game, state({0, 0, 0, 0, 0, 1, 23, 0, 0, 0, 0, 0, 2, 22}, 0)));
  TEST_ASSERT_TRUE(play(game, 0, 5));
  expectOver(game, -1);
}

void test_rejects_bad_moves() {
  Mancala game;
  game.start(2, 0, ctx);
  TEST_ASSERT_TRUE(play(game, 0, 2));
  std::string before = saved(game);
  TEST_ASSERT_FALSE(play(game, 0, 2));  // empty
  TEST_ASSERT_FALSE(play(game, 1, 0));  // not their turn
  TEST_ASSERT_FALSE(play(game, 0, -1));
  TEST_ASSERT_FALSE(play(game, 0, 6));
  for (const char* json : {"null", "\"3\"", "1.5", "{}", "[0]", "true"}) {
    JsonDocument move;
    deserializeJson(move, json);
    TEST_ASSERT_FALSE_MESSAGE(game.apply(0, move.as<JsonVariantConst>(), ctx), json);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());
}

void test_restore_rejects_nonsense() {
  std::vector<int> start = {4, 4, 4, 4, 4, 4, 0, 4, 4, 4, 4, 4, 4, 0};
  Mancala game;
  TEST_ASSERT_TRUE(restore(game, state(start, 1)));
  auto with = [&](int cell, int seeds) {
    std::vector<int> cells = start;
    cells[cell] = seeds;
    return state(cells, 0);
  };
  auto marked = [&](const std::string& mark) {
    std::string json = state(start, 0);
    return json.substr(0, json.find("\"from\"")) + mark + "}";
  };
  std::vector<std::string> bad = {
      "{}",
      state({}, 0),
      state(start, 2),
      with(0, 5),   // one seed too many
      with(0, -1),
      state({0, 0, 0, 0, 0, 0, 24, 4, 4, 4, 4, 4, 4, 0}, 0),  // ended but not swept
      marked("\"from\":6,\"to\":7,\"took\":0"),   // a store can't be sown
      marked("\"from\":0,\"to\":14,\"took\":0"),
      marked("\"from\":0,\"to\":1,\"took\":-1"),
      marked("\"from\":-1,\"to\":3,\"took\":0"),
  };
  for (const std::string& json : bad) TEST_ASSERT_FALSE_MESSAGE(restore(game, json), json.c_str());
}

// Random full games, saved and restored before every move.
void test_random_games_survive_restore() {
  std::mt19937 rng(48);
  for (int round = 0; round < 2000; round++) {
    Mancala game;
    game.start(2, round & 1, ctx);
    int moves = 0;
    while (!game.over()) {
      std::string before = saved(game);
      Mancala copy;
      TEST_ASSERT_TRUE(restore(copy, before));
      TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(copy).c_str());
      game = copy;
      int seat = view(game)["turn"];
      std::vector<int> options = legal(game, seat);
      TEST_ASSERT_TRUE(options.size() > 0);
      TEST_ASSERT_EQUAL(0, legal(game, 1 - seat).size());
      TEST_ASSERT_TRUE(play(game, seat, options[rng() % options.size()]));
      TEST_ASSERT_TRUE(++moves < 500);
    }
    std::vector<int> cells = pits(game);
    TEST_ASSERT_EQUAL(48, cells[6] + cells[13]);
    Mancala finished;
    TEST_ASSERT_TRUE(restore(finished, saved(game)));
    TEST_ASSERT_TRUE(finished.over());
  }
}

static std::mt19937 botRng(48);
static GameContext botCtx{[](void*) -> uint32_t { return botRng(); }, nullptr, 0};

void test_bot_takes_a_free_turn_and_a_capture() {
  Mancala game;
  // Pit 3 ends in the store.
  TEST_ASSERT_TRUE(restore(game, state({0, 2, 0, 3, 0, 0, 20, 1, 1, 1, 1, 1, 1, 17}, 0)));
  TEST_ASSERT_TRUE(botMove(game, 0, botCtx));
  TEST_ASSERT_TRUE(view(game)["last"]["again"].as<bool>());
  // Takes the ten seeds facing pit 2.
  TEST_ASSERT_TRUE(restore(game, state({2, 0, 0, 1, 0, 0, 15, 1, 1, 1, 10, 1, 1, 15}, 0)));
  TEST_ASSERT_TRUE(botMove(game, 0, botCtx));
  TEST_ASSERT_EQUAL(11, view(game)["last"]["took"].as<int>());
}

void test_bot_games() {
  int wins = 0;
  for (int round = 0; round < 200; round++) {
    Mancala game;
    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || botMove(game, 1, botCtx));

    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || randomMove(game, 1, botCtx));
    wins += view(game)["winner"] == 0;
  }
  TEST_ASSERT_TRUE(wins > 190);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starter_moves_first);
  RUN_TEST(test_last_seed_in_own_store_moves_again);
  RUN_TEST(test_sowing_skips_the_other_store);
  RUN_TEST(test_captures);
  RUN_TEST(test_no_capture_from_an_empty_or_far_pit);
  RUN_TEST(test_the_game_ends_and_sweeps);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_games_survive_restore);
  RUN_TEST(test_bot_takes_a_free_turn_and_a_capture);
  RUN_TEST(test_bot_games);
  return UNITY_END();
}
