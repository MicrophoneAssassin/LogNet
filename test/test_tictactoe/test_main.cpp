#include <unity.h>

#include <random>
#include <vector>

#include "../support/bots.h"
#include "games/tictactoe.h"

static GameContext ctx{[](void*) -> uint32_t { return 0; }, nullptr, 0};

void setUp() {}
void tearDown() {}

static bool play(Game& game, int seat, int cell) {
  JsonDocument move;
  move.set(cell);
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

void test_starter_moves_first() {
  for (int starter : {0, 1}) {
    TicTacToe game;
    game.start(2, starter, ctx);
    TEST_ASSERT_EQUAL(9, legal(game, starter).size());
    TEST_ASSERT_EQUAL(0, legal(game, 1 - starter).size());
    TEST_ASSERT_FALSE(play(game, 1 - starter, 0));
    TEST_ASSERT_TRUE(play(game, starter, 0));
    TEST_ASSERT_EQUAL(8, legal(game, 1 - starter).size());
  }
}

void test_rejects_bad_moves() {
  TicTacToe game;
  game.start(2, 0, ctx);
  TEST_ASSERT_TRUE(play(game, 0, 4));
  std::string before = saved(game);
  TEST_ASSERT_FALSE(play(game, 1, 4));
  TEST_ASSERT_FALSE(play(game, 1, -1));
  TEST_ASSERT_FALSE(play(game, 1, 9));
  for (const char* json : {"null", "\"3\"", "1.5", "{}", "[0]", "true"}) {
    JsonDocument move;
    deserializeJson(move, json);
    TEST_ASSERT_FALSE_MESSAGE(game.apply(1, move.as<JsonVariantConst>(), ctx), json);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());
}

void test_every_line_wins() {
  const int lines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6},
                           {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
  for (const auto& line : lines) {
    TicTacToe game;
    game.start(2, 1, ctx);
    std::vector<int> others;
    for (int i = 0; i < 9; i++) {
      if (i != line[0] && i != line[1] && i != line[2]) others.push_back(i);
    }
    TEST_ASSERT_TRUE(play(game, 1, line[0]));
    TEST_ASSERT_TRUE(play(game, 0, others[0]));
    TEST_ASSERT_TRUE(play(game, 1, line[1]));
    TEST_ASSERT_TRUE(play(game, 0, others[1]));
    TEST_ASSERT_FALSE(game.over());
    TEST_ASSERT_TRUE(play(game, 1, line[2]));
    TEST_ASSERT_TRUE(game.over());
    JsonDocument seen = view(game);
    TEST_ASSERT_EQUAL(1, seen["winner"].as<int>());
    TEST_ASSERT_TRUE(seen["turn"].isNull());
    for (int i = 0; i < 3; i++) TEST_ASSERT_EQUAL(line[i], seen["line"][i].as<int>());
    TEST_ASSERT_EQUAL(0, legal(game, 0).size());
    TEST_ASSERT_FALSE(play(game, 0, others[2]));
  }
}

void test_draw() {
  TicTacToe game;
  game.start(2, 0, ctx);
  int seat = 0;
  for (int cell : {0, 1, 2, 4, 3, 5, 7, 6, 8}) {
    TEST_ASSERT_TRUE(play(game, seat, cell));
    seat = 1 - seat;
  }
  TEST_ASSERT_TRUE(game.over());
  TEST_ASSERT_TRUE(view(game)["winner"].isNull());
}

void test_restore_rejects_nonsense() {
  TicTacToe game;
  for (const char* json : {
           "{}",
           "{\"cells\":[],\"starter\":0}",
           "{\"cells\":[-1,-1,-1,-1,-1,-1,-1,-1,-1],\"starter\":2}",
           "{\"cells\":[-1,-1,-1,-1,-1,-1,-1,-1,-1]}",
           "{\"cells\":[2,-1,-1,-1,-1,-1,-1,-1,-1],\"starter\":0}",
           "{\"cells\":[\"x\",-1,-1,-1,-1,-1,-1,-1,-1],\"starter\":0}",
           "{\"cells\":[0,0,-1,-1,-1,-1,-1,-1,-1],\"starter\":0}",
           "{\"cells\":[1,-1,-1,-1,-1,-1,-1,-1,-1],\"starter\":0}",
       }) {
    TEST_ASSERT_FALSE_MESSAGE(restore(game, json), json);
  }
}

// Random full games, saved and restored before every move.
void test_random_games_survive_restore() {
  std::mt19937 rng(45);
  for (int round = 0; round < 2000; round++) {
    TicTacToe game;
    int seat = round & 1;
    game.start(2, seat, ctx);
    int moves = 0;
    while (!game.over()) {
      std::string state = saved(game);
      TicTacToe copy;
      TEST_ASSERT_TRUE(restore(copy, state));
      TEST_ASSERT_EQUAL_STRING(state.c_str(), saved(copy).c_str());
      TEST_ASSERT_TRUE(legal(game, seat) == legal(copy, seat));
      TEST_ASSERT_EQUAL(0, legal(copy, 1 - seat).size());
      game = copy;
      std::vector<int> options = legal(game, seat);
      TEST_ASSERT_EQUAL(9 - moves, options.size());
      TEST_ASSERT_TRUE(play(game, seat, options[rng() % options.size()]));
      seat = 1 - seat;
      moves++;
    }
    TEST_ASSERT_TRUE(moves >= 5 && moves <= 9);
    TicTacToe finished;
    TEST_ASSERT_TRUE(restore(finished, saved(game)));
    TEST_ASSERT_TRUE(finished.over());
  }
}

static std::mt19937 botRng(45);
static GameContext botCtx{[](void*) -> uint32_t { return botRng(); }, nullptr, 0};

void test_bot_wins_and_blocks() {
  struct { const char* state; int expected; } cases[] = {
      {"{\"cells\":[0,0,-1,1,1,-1,-1,-1,-1],\"starter\":0}", 2},   // wins rather than blocks
      {"{\"cells\":[0,0,-1,1,-1,-1,-1,-1,-1],\"starter\":0}", 2},  // blocks
      {"{\"cells\":[0,-1,-1,1,0,-1,-1,-1,-1],\"starter\":0}", 8},
  };
  for (const auto& test : cases) {
    TicTacToe game;
    TEST_ASSERT_TRUE(restore(game, test.state));
    int seat = view(game)["turn"];
    TEST_ASSERT_TRUE(botMove(game, seat, botCtx));
    TEST_ASSERT_EQUAL(seat, view(game)["cells"][test.expected].as<int>());
  }
}

void test_bot_games() {
  int wins = 0, losses = 0;
  for (int round = 0; round < 1000; round++) {
    TicTacToe game;
    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || botMove(game, 1, botCtx));

    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || randomMove(game, 1, botCtx));
    JsonDocument seen = view(game);
    wins += seen["winner"] == 0;
    losses += seen["winner"] == 1;
  }
  TEST_ASSERT_TRUE(wins > 700);
  TEST_ASSERT_TRUE(losses > 0);  // it can be beaten
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starter_moves_first);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_every_line_wins);
  RUN_TEST(test_draw);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_games_survive_restore);
  RUN_TEST(test_bot_wins_and_blocks);
  RUN_TEST(test_bot_games);
  return UNITY_END();
}
