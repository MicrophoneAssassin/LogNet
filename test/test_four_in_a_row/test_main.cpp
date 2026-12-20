#include <unity.h>

#include <random>
#include <vector>

#include "../support/bots.h"
#include "games/four_in_a_row.h"

static GameContext ctx{[](void*) -> uint32_t { return 0; }, nullptr, 0};

void setUp() {}
void tearDown() {}

static bool play(Game& game, int seat, int column) {
  JsonDocument move;
  move.set(column);
  return game.apply(seat, move.as<JsonVariantConst>(), ctx);
}

// Plays the columns in order, taking turns from `seat`. Returns the next seat.
static int playAll(Game& game, int seat, std::initializer_list<int> columns) {
  for (int column : columns) {
    TEST_ASSERT_TRUE(play(game, seat, column));
    seat = 1 - seat;
  }
  return seat;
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

// A board as save() writes it, from a picture: '.' empty, 'x' seat 0, 'o' seat 1.
static std::string board(const char* rows, int starter, int last = -1) {
  std::string json = "{\"cells\":[";
  for (int i = 0; rows[i]; i++) {
    if (i) json += ",";
    json += rows[i] == 'x' ? "0" : rows[i] == 'o' ? "1" : "-1";
  }
  return json + "],\"starter\":" + std::to_string(starter) + ",\"last\":" + std::to_string(last) + "}";
}

void test_starter_moves_first() {
  for (int starter : {0, 1}) {
    FourInARow game;
    game.start(2, starter, ctx);
    TEST_ASSERT_EQUAL(7, legal(game, starter).size());
    TEST_ASSERT_EQUAL(0, legal(game, 1 - starter).size());
    TEST_ASSERT_FALSE(play(game, 1 - starter, 3));
    TEST_ASSERT_TRUE(play(game, starter, 3));
    TEST_ASSERT_EQUAL(7, legal(game, 1 - starter).size());
    JsonDocument seen = view(game);
    TEST_ASSERT_EQUAL(starter, seen["cells"][38].as<int>());  // bottom of the middle column
    TEST_ASSERT_EQUAL(38, seen["last"].as<int>());
    TEST_ASSERT_EQUAL(1 - starter, seen["turn"].as<int>());
  }
}

void test_discs_stack_and_columns_fill() {
  FourInARow game;
  game.start(2, 0, ctx);
  int seat = playAll(game, 0, {2, 2, 2, 2, 2, 2});
  JsonDocument seen = view(game);
  for (int row = 0; row < 6; row++) TEST_ASSERT_EQUAL((5 - row) % 2, seen["cells"][row * 7 + 2].as<int>());
  TEST_ASSERT_EQUAL(2, seen["last"].as<int>());
  std::string before = saved(game);
  TEST_ASSERT_FALSE(play(game, seat, 2));
  TEST_ASSERT_TRUE(legal(game, seat) == std::vector<int>({0, 1, 3, 4, 5, 6}));
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());
}

void test_rejects_bad_moves() {
  FourInARow game;
  game.start(2, 0, ctx);
  TEST_ASSERT_TRUE(play(game, 0, 3));
  std::string before = saved(game);
  TEST_ASSERT_FALSE(play(game, 0, 4));  // not your turn
  TEST_ASSERT_FALSE(play(game, 1, -1));
  TEST_ASSERT_FALSE(play(game, 1, 7));
  for (const char* json : {"null", "\"3\"", "1.5", "{}", "[0]", "true"}) {
    JsonDocument move;
    deserializeJson(move, json);
    TEST_ASSERT_FALSE_MESSAGE(game.apply(1, move.as<JsonVariantConst>(), ctx), json);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());
}

static void expectWin(FourInARow& game, int winner, std::initializer_list<int> line) {
  TEST_ASSERT_TRUE(game.over());
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(winner, seen["winner"].as<int>());
  TEST_ASSERT_TRUE(seen["turn"].isNull());
  TEST_ASSERT_EQUAL(line.size(), seen["line"].size());
  size_t i = 0;
  for (int cell : line) TEST_ASSERT_EQUAL(cell, seen["line"][i++].as<int>());
  TEST_ASSERT_EQUAL(0, legal(game, 0).size());
  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
  TEST_ASSERT_FALSE(play(game, 1 - winner, 0));
}

void test_wins_in_every_direction() {
  {
    FourInARow game;  // across
    game.start(2, 0, ctx);
    playAll(game, 0, {0, 0, 1, 1, 2, 2});
    TEST_ASSERT_FALSE(game.over());
    playAll(game, 0, {3});
    expectWin(game, 0, {35, 36, 37, 38});
  }
  {
    FourInARow game;  // up
    game.start(2, 1, ctx);
    playAll(game, 1, {6, 0, 6, 0, 6, 0, 6});
    expectWin(game, 1, {20, 27, 34, 41});
  }
  {
    FourInARow game;  // rising to the right
    game.start(2, 0, ctx);
    playAll(game, 0, {0, 1, 1, 2, 2, 3, 2, 3, 3, 6, 3});
    expectWin(game, 0, {17, 23, 29, 35});
  }
  {
    FourInARow game;  // rising to the left
    game.start(2, 0, ctx);
    playAll(game, 0, {6, 5, 5, 4, 4, 3, 4, 3, 3, 0, 3});
    expectWin(game, 0, {17, 25, 33, 41});
  }
  {
    FourInARow game;  // five across, filling the gap, marks all five
    game.start(2, 0, ctx);
    playAll(game, 0, {0, 0, 1, 1, 3, 3, 4, 4, 2});
    expectWin(game, 0, {35, 36, 37, 38, 39});
  }
}

void test_full_board_is_a_draw() {
  FourInARow game;
  game.start(2, 0, ctx);
  playAll(game, 0, {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 4, 3, 3,
                    3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6});
  TEST_ASSERT_FALSE(game.over());
  playAll(game, 1, {6});
  TEST_ASSERT_TRUE(game.over());
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["winner"].isNull());
  TEST_ASSERT_TRUE(seen["turn"].isNull());
}

void test_restore_rejects_nonsense() {
  const char* empty =
      "......."
      "......."
      "......."
      "......."
      "......."
      ".......";
  FourInARow game;
  TEST_ASSERT_TRUE(restore(game, board(empty, 1)));
  TEST_ASSERT_TRUE(view(game)["last"].isNull());
  std::vector<std::string> bad = {
      "{}",
      "{\"cells\":[],\"starter\":0}",
      board(empty, 2),
      // floating disc
      board("......." "......." "......." "......." "...x..." ".......", 0),
      // seat 1 ahead of seat 0, who started
      board("......." "......." "......." "......." "......." "...o...", 0),
      // two discs ahead
      board("......." "......." "......." "......." "......." "..xx...", 0),
      // both players have four
      board("......." "......." "o......" "o......" "o......" "oxxxx..", 1),
      // the latest disc is buried, or belongs to the player whose turn it is
      board("......." "......." "......." "......." "...o..." "...x...", 0, 38),
      board("......." "......." "......." "......." "......." "...xo..", 0, 38),
      board("......." "......." "......." "......." "......." "...x...", 0, 99),
  };
  std::string text = board(empty, 0);
  bad.push_back(text.replace(text.find("-1"), 2, "\"x\""));
  for (const std::string& json : bad) TEST_ASSERT_FALSE_MESSAGE(restore(game, json), json.c_str());

  // An older save with no "last" loads without the marker.
  std::string old = board("......." "......." "......." "......." "......." "...x...", 0);
  old.replace(old.find(",\"last\":-1"), 10, "");
  TEST_ASSERT_TRUE(restore(game, old));
  TEST_ASSERT_TRUE(view(game)["last"].isNull());
  TEST_ASSERT_EQUAL(1, view(game)["turn"].as<int>());
}

// Random full games, saved and restored before every move.
void test_random_games_survive_restore() {
  std::mt19937 rng(45);
  int draws = 0;
  for (int round = 0; round < 2000; round++) {
    FourInARow game;
    int seat = round & 1;
    game.start(2, seat, ctx);
    int moves = 0;
    while (!game.over()) {
      std::string state = saved(game);
      FourInARow copy;
      TEST_ASSERT_TRUE(restore(copy, state));
      TEST_ASSERT_EQUAL_STRING(state.c_str(), saved(copy).c_str());
      TEST_ASSERT_TRUE(legal(game, seat) == legal(copy, seat));
      TEST_ASSERT_EQUAL(0, legal(copy, 1 - seat).size());
      game = copy;
      std::vector<int> options = legal(game, seat);
      TEST_ASSERT_TRUE(options.size() > 0);
      TEST_ASSERT_TRUE(play(game, seat, options[rng() % options.size()]));
      seat = 1 - seat;
      moves++;
    }
    TEST_ASSERT_TRUE(moves >= 7 && moves <= 42);
    draws += view(game)["winner"].isNull();
    FourInARow finished;
    TEST_ASSERT_TRUE(restore(finished, saved(game)));
    TEST_ASSERT_TRUE(finished.over());
  }
  TEST_ASSERT_TRUE(draws < 100);
}

static std::mt19937 botRng(45);
static GameContext botCtx{[](void*) -> uint32_t { return botRng(); }, nullptr, 0};

void test_bot_wins_and_blocks() {
  struct { std::initializer_list<int> moves; int expected, orElse; } cases[] = {
      {{0, 6, 1, 6, 2, 6}, 38, 38},  // wins across rather than block the column
      {{0, 6, 1, 6, 5, 6}, 20, 20},  // blocks the column
      {{3, 3, 2}, 36, 39},           // stops two across becoming an open three
  };
  for (const auto& test : cases) {
    FourInARow game;
    game.start(2, 0, botCtx);
    int seat = playAll(game, 0, test.moves);
    TEST_ASSERT_TRUE(botMove(game, seat, botCtx));
    JsonDocument seen = view(game);
    TEST_ASSERT_TRUE(seen["cells"][test.expected] == seat || seen["cells"][test.orElse] == seat);
  }
}

void test_bot_games() {
  int wins = 0;
  for (int round = 0; round < 200; round++) {
    FourInARow game;
    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || botMove(game, 1, botCtx));

    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || randomMove(game, 1, botCtx));
    wins += view(game)["winner"] == 0;
  }
  TEST_ASSERT_TRUE(wins > 195);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starter_moves_first);
  RUN_TEST(test_discs_stack_and_columns_fill);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_wins_in_every_direction);
  RUN_TEST(test_full_board_is_a_draw);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_games_survive_restore);
  RUN_TEST(test_bot_wins_and_blocks);
  RUN_TEST(test_bot_games);
  return UNITY_END();
}
