#include <unity.h>

#include <deque>
#include <random>
#include <vector>

#include "../support/bots.h"
#include "games/yacht.h"

// Dice come from a queue when it has anything, so a test can choose the roll.
static std::mt19937 rng(45);
static std::deque<uint32_t> fed;
static GameContext ctx{[](void*) -> uint32_t {
                         if (fed.empty()) return rng();
                         uint32_t next = fed.front();
                         fed.pop_front();
                         return next;
                       },
                       nullptr, 0};

void setUp() { fed.clear(); }
void tearDown() {}

static void feed(std::initializer_list<int> dice) {
  for (int die : dice) fed.push_back(die - 1);
}

static bool apply(Game& game, int seat, const char* json) {
  JsonDocument move;
  deserializeJson(move, json);
  return game.apply(seat, move.as<JsonVariantConst>(), ctx);
}

// The first roll of a turn, landing on `dice`.
static void rollTo(Game& game, int seat, std::initializer_list<int> dice) {
  feed(dice);
  TEST_ASSERT_TRUE(apply(game, seat, "{\"roll\":0}"));
}

static void score(Game& game, int seat, int box) {
  TEST_ASSERT_TRUE(apply(game, seat, ("{\"score\":" + std::to_string(box) + "}").c_str()));
}

// A whole turn: roll `dice`, then write them in `box`.
static void turn(Game& game, int seat, std::initializer_list<int> dice, int box) {
  rollTo(game, seat, dice);
  score(game, seat, box);
}

static std::vector<std::string> legal(const Game& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  std::vector<std::string> moves;
  for (JsonVariantConst move : doc.as<JsonArrayConst>()) {
    std::string text;
    serializeJson(move, text);
    moves.push_back(text);
  }
  return moves;
}

static JsonDocument view(const Game& game, int viewer = kSpectator) {
  JsonDocument doc;
  game.view(viewer, doc.to<JsonObject>());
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

static int countOf(const std::vector<std::string>& moves, const char* prefix) {
  int count = 0;
  for (const std::string& move : moves) count += move.rfind(prefix, 0) == 0;
  return count;
}

void test_starter_rolls_first() {
  for (int starter : {0, 1}) {
    Yacht game;
    game.start(2, starter, ctx);
    TEST_ASSERT_TRUE(legal(game, 1 - starter).empty());
    std::vector<std::string> moves = legal(game, starter);
    TEST_ASSERT_EQUAL(1, moves.size());  // no boxes to fill before the first roll
    TEST_ASSERT_EQUAL_STRING("{\"roll\":0}", moves[0].c_str());
    TEST_ASSERT_FALSE(apply(game, 1 - starter, "{\"roll\":0}"));

    JsonDocument seen = view(game);
    TEST_ASSERT_EQUAL(starter, seen["turn"].as<int>());
    TEST_ASSERT_EQUAL(3, seen["rolls"].as<int>());
    TEST_ASSERT_EQUAL(0, seen["dice"][0].as<int>());
    TEST_ASSERT_EQUAL(2, seen["sheets"].size());
    TEST_ASSERT_TRUE(seen["sheets"][0][0].isNull());
  }
}

void test_three_rolls_then_you_must_score() {
  Yacht game;
  game.start(2, 0, ctx);
  rollTo(game, 0, {1, 2, 3, 4, 6});
  TEST_ASSERT_EQUAL(2, view(game)["rolls"].as<int>());
  TEST_ASSERT_EQUAL(31 + 12, legal(game, 0).size());  // 31 keeps (not all five), 12 boxes

  feed({5});
  TEST_ASSERT_TRUE(apply(game, 0, "{\"roll\":15}"));  // keep the first four
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["rolls"].as<int>());
  TEST_ASSERT_EQUAL(15, seen["kept"].as<int>());
  int expected[] = {1, 2, 3, 4, 5};
  for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL(expected[i], seen["dice"][i].as<int>());
  TEST_ASSERT_EQUAL(30, seen["potential"][9].as<int>());  // little straight
  TEST_ASSERT_EQUAL(0, seen["potential"][10].as<int>());

  feed({6, 6});
  TEST_ASSERT_TRUE(apply(game, 0, "{\"roll\":14}"));  // keep dice 2, 3 and 4
  seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["rolls"].as<int>());
  int after[] = {6, 2, 3, 4, 6};
  for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL(after[i], seen["dice"][i].as<int>());
  std::vector<std::string> moves = legal(game, 0);
  TEST_ASSERT_EQUAL(12, moves.size());
  TEST_ASSERT_EQUAL(0, countOf(moves, "{\"roll\""));
  TEST_ASSERT_FALSE(apply(game, 0, "{\"roll\":0}"));
}

void test_rejects_bad_moves() {
  Yacht game;
  game.start(2, 0, ctx);
  std::string before = saved(game);
  for (const char* json : {"{\"score\":0}", "{\"roll\":1}", "{\"roll\":-1}", "{\"roll\":31}", "null", "0", "\"roll\"",
                           "[]", "{}", "{\"roll\":\"0\"}", "{\"roll\":0.5}", "{\"roll\":0,\"score\":0}",
                           "{\"roll\":0,\"extra\":1}", "{\"scores\":0}"}) {
    TEST_ASSERT_FALSE_MESSAGE(apply(game, 0, json), json);
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());

  rollTo(game, 0, {1, 1, 1, 1, 1});
  before = saved(game);
  for (const char* json : {"{\"roll\":31}", "{\"roll\":32}", "{\"roll\":-1}", "{\"score\":-1}", "{\"score\":12}",
                           "{\"score\":\"0\"}", "{\"score\":1.5}"}) {
    TEST_ASSERT_FALSE_MESSAGE(apply(game, 0, json), json);
  }
  TEST_ASSERT_FALSE(apply(game, 1, "{\"score\":0}"));  // not your turn
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());

  score(game, 0, 0);
  before = saved(game);
  TEST_ASSERT_FALSE(apply(game, 0, "{\"roll\":0}"));
  rollTo(game, 1, {1, 1, 1, 1, 1});
  score(game, 1, 0);
  rollTo(game, 0, {2, 2, 2, 2, 2});
  TEST_ASSERT_FALSE(apply(game, 0, "{\"score\":0}"));  // a box already used
}

struct ScoreCase {
  std::initializer_list<int> dice;
  int box, expected;
};

void test_every_box_scores_its_own_way() {
  ScoreCase cases[] = {
      {{1, 1, 3, 4, 6}, 0, 2},   {{1, 1, 3, 4, 6}, 1, 0},   {{1, 1, 3, 4, 6}, 2, 3},
      {{2, 2, 2, 5, 6}, 1, 6},   {{4, 4, 4, 4, 4}, 3, 20},  {{5, 1, 5, 2, 5}, 4, 15},
      {{6, 6, 1, 6, 2}, 5, 18},  {{1, 1, 3, 4, 6}, 6, 15},  {{6, 6, 6, 6, 6}, 6, 30},
      {{2, 2, 2, 2, 5}, 7, 13},  {{3, 3, 3, 3, 3}, 7, 15},  {{2, 2, 2, 5, 5}, 7, 0},
      {{4, 4, 4, 2, 2}, 8, 16},  {{2, 3, 2, 3, 2}, 8, 12},  {{3, 3, 3, 3, 3}, 8, 0},
      {{3, 3, 3, 3, 2}, 8, 0},   {{1, 1, 2, 3, 4}, 8, 0},   {{5, 3, 1, 4, 2}, 9, 30},
      {{6, 5, 4, 3, 2}, 9, 0},   {{6, 5, 4, 3, 2}, 10, 30}, {{1, 2, 3, 4, 5}, 10, 0},
      {{1, 2, 3, 4, 6}, 9, 0},   {{1, 2, 3, 4, 6}, 10, 0},  {{1, 2, 3, 3, 4}, 9, 0},
      {{3, 3, 3, 3, 3}, 11, 50}, {{3, 3, 3, 3, 4}, 11, 0},
  };
  for (const ScoreCase& test : cases) {
    Yacht game;
    game.start(2, 0, ctx);
    rollTo(game, 0, test.dice);
    TEST_ASSERT_EQUAL(test.expected, view(game)["potential"][test.box].as<int>());
    score(game, 0, test.box);
    TEST_ASSERT_EQUAL(test.expected, view(game)["sheets"][0][test.box].as<int>());
  }
}

void test_turns_pass_and_dice_reset() {
  Yacht game;
  game.start(3, 1, ctx);
  turn(game, 1, {1, 1, 1, 1, 1}, 0);
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(2, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(3, seen["rolls"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["dice"][0].as<int>());
  TEST_ASSERT_TRUE(seen["potential"][0].isNull());
  turn(game, 2, {1, 1, 1, 1, 1}, 0);
  turn(game, 0, {1, 1, 1, 1, 1}, 0);
  TEST_ASSERT_EQUAL(1, view(game)["turn"].as<int>());
  TEST_ASSERT_EQUAL(3, view(game)["players"].as<int>());
  TEST_ASSERT_EQUAL(1, legal(game, 1).size());
}

// Every seat fills the boxes in order, each scoring the dice from `faces`.
static void playOut(Yacht& game, int players, int starter, std::initializer_list<int> faces) {
  std::vector<int> face(faces);
  for (int round = 0; round < 12; round++) {
    for (int i = 0; i < players; i++) {
      int seat = (starter + i) % players;
      int die = face[seat];
      turn(game, seat, {die, die, die, die, die}, round);
    }
  }
}

void test_game_ends_with_totals_and_winner() {
  Yacht game;
  game.start(2, 0, ctx);
  playOut(game, 2, 0, {1, 2});
  TEST_ASSERT_TRUE(game.over());
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["turn"].isNull());
  // All ones: ones 5, choice 5, four of a kind 5, yacht 50. All twos: 10 in each of
  // those, and yacht 50, with no bonus for either.
  TEST_ASSERT_EQUAL(65, seen["totals"][0].as<int>());
  TEST_ASSERT_EQUAL(80, seen["totals"][1].as<int>());
  TEST_ASSERT_EQUAL(5, seen["upper"][0].as<int>());
  TEST_ASSERT_EQUAL(0, seen["bonus"][0].as<int>());
  TEST_ASSERT_EQUAL(1, seen["winners"].size());
  TEST_ASSERT_EQUAL(1, seen["winners"][0].as<int>());
  TEST_ASSERT_TRUE(legal(game, 0).empty());
  TEST_ASSERT_TRUE(legal(game, 1).empty());
  TEST_ASSERT_FALSE(apply(game, 0, "{\"roll\":0}"));
  TEST_ASSERT_TRUE(seen["potential"][0].isNull());

  Yacht tie;
  tie.start(2, 1, ctx);
  playOut(tie, 2, 1, {3, 3});
  seen = view(tie);
  TEST_ASSERT_EQUAL(2, seen["winners"].size());
}

void test_upper_bonus_at_63() {
  Yacht game;
  game.start(2, 0, ctx);
  // Three of each face is 63 exactly. Seat 0 gets it, and seat 1 has only pairs.
  for (int box = 0; box < 6; box++) {
    int face = box + 1;
    int other = face == 6 ? 5 : 6;
    turn(game, 0, {face, face, face, other, other}, box);
    turn(game, 1, {face, face, other, other, other == 6 ? 5 : 6}, box);
  }
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(63, seen["upper"][0].as<int>());
  TEST_ASSERT_EQUAL(35, seen["bonus"][0].as<int>());
  TEST_ASSERT_EQUAL(0, seen["bonus"][1].as<int>());
  TEST_ASSERT_TRUE(seen["upper"][1].as<int>() < 63);
  TEST_ASSERT_EQUAL(63 + 35, seen["totals"][0].as<int>());
}

static std::string mutated(const std::string& json, const char* edit) {
  JsonDocument doc;
  deserializeJson(doc, json);
  JsonDocument change;
  deserializeJson(change, edit);
  for (JsonPair pair : change.as<JsonObject>()) doc[pair.key()] = pair.value();
  std::string out;
  serializeJson(doc, out);
  return out;
}

void test_restore_rejects_nonsense() {
  Yacht game;
  game.start(3, 1, ctx);
  turn(game, 1, {2, 2, 2, 2, 2}, 1);
  rollTo(game, 2, {1, 2, 3, 4, 6});
  std::string good = saved(game);

  Yacht copy;
  TEST_ASSERT_TRUE(restore(copy, good));
  TEST_ASSERT_EQUAL_STRING(good.c_str(), saved(copy).c_str());

  std::vector<std::string> bad = {
      "{}",
      "[]",
      mutated(good, "{\"players\":1}"),
      mutated(good, "{\"players\":5}"),
      mutated(good, "{\"players\":\"3\"}"),
      mutated(good, "{\"starter\":3}"),
      mutated(good, "{\"turn\":3}"),
      mutated(good, "{\"turn\":0}"),  // seat 2 has gone no further than seat 0, but seat 1 is ahead
      mutated(good, "{\"turn\":1}"),
      mutated(good, "{\"rolls\":4}"),
      mutated(good, "{\"rolls\":-1}"),
      mutated(good, "{\"rolls\":3}"),  // dice showing but the turn not begun
      mutated(good, "{\"dice\":[1,2,3,4]}"),
      mutated(good, "{\"dice\":[1,2,3,4,7]}"),
      mutated(good, "{\"dice\":[1,2,3,4,0]}"),
      mutated(good, "{\"dice\":[1,2,3,4,\"6\"]}"),
      mutated(good, "{\"kept\":31}"),
      mutated(good, "{\"kept\":-1}"),
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      // two boxes filled by someone who has had one turn
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[-1,10,2,-1,-1,-1,-1,-1,-1,-1,-1,-1],"
                    "[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      // a score the box can't hold
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[-1,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],"
                    "[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],"
                    "[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,40],"
                    "[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[-1,10,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
      mutated(good, "{\"sheets\":[[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1],[-1,10,-1,-1,-1,-1,-1,-1,-1,-1,-1],"
                    "[-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1]]}"),
  };
  for (const std::string& json : bad) TEST_ASSERT_FALSE_MESSAGE(restore(copy, json), json.c_str());
  TEST_ASSERT_EQUAL_STRING(good.c_str(), saved(copy).c_str());  // a refusal changes nothing

  // A finished game must have nothing left to roll.
  Yacht done;
  done.start(2, 0, ctx);
  playOut(done, 2, 0, {1, 2});
  std::string over = saved(done);
  TEST_ASSERT_TRUE(restore(copy, over));
  TEST_ASSERT_TRUE(copy.over());
  TEST_ASSERT_FALSE(restore(copy, mutated(over, "{\"rolls\":2,\"dice\":[1,1,1,1,1]}")));
  TEST_ASSERT_FALSE(restore(copy, mutated(over, "{\"turn\":1}")));
}

// Random full games of 2 to 4, saved and restored before every move.
void test_random_games_survive_restore() {
  int moves = 0;
  for (int round = 0; round < 2000; round++) {
    Yacht game;
    int players = 2 + round % 3;
    int seat = round % players;
    game.start(players, seat, ctx);
    int turnsLeft = players * 12;
    while (!game.over()) {
      std::string state = saved(game);
      Yacht copy;
      TEST_ASSERT_TRUE(restore(copy, state));
      TEST_ASSERT_EQUAL_STRING(state.c_str(), saved(copy).c_str());
      TEST_ASSERT_TRUE(legal(game, seat) == legal(copy, seat));
      for (int other = 0; other < players; other++) {
        if (other != seat) TEST_ASSERT_EQUAL(0, legal(copy, other).size());
      }
      game = copy;

      std::vector<std::string> options = legal(game, seat);
      TEST_ASSERT_TRUE(options.size() > 0);
      std::string pick = options[rng() % options.size()];
      TEST_ASSERT_TRUE(apply(game, seat, pick.c_str()));
      moves++;
      if (pick.rfind("{\"score\"", 0) == 0) {
        turnsLeft--;
        seat = view(game)["turn"] | 0;
      }
    }
    TEST_ASSERT_EQUAL(0, turnsLeft);
    TEST_ASSERT_TRUE(view(game)["winners"].size() >= 1);
    Yacht finished;
    TEST_ASSERT_TRUE(restore(finished, saved(game)));
    TEST_ASSERT_TRUE(finished.over());
  }
  TEST_ASSERT_TRUE(moves > 2000 * 24);
}

static GameContext botCtx{[](void*) -> uint32_t { return rng(); }, nullptr, 0};

// A move the bot makes from `seat`, which is on turn with the dice as rolled.
static std::string botChoice(Yacht& game, int seat) {
  JsonDocument legalMoves, seen;
  game.legalMoves(seat, legalMoves.to<JsonArray>());
  game.view(seat, seen.to<JsonObject>());
  size_t choice = game.bot()(seat, seen.as<JsonObjectConst>(), legalMoves.as<JsonArrayConst>(), botCtx);
  std::string text;
  serializeJson(legalMoves[choice], text);
  return text;
}

void test_bot_rolls_first_and_keeps_what_matters() {
  Yacht game;
  game.start(2, 0, botCtx);
  TEST_ASSERT_EQUAL_STRING("{\"roll\":0}", botChoice(game, 0).c_str());

  // Four sixes and a stray: keep the sixes and roll the other die.
  rollTo(game, 0, {6, 6, 2, 6, 6});
  TEST_ASSERT_EQUAL_STRING("{\"roll\":27}", botChoice(game, 0).c_str());

  // A made straight is taken rather than rolled away.
  Yacht straight;
  straight.start(2, 0, botCtx);
  rollTo(straight, 0, {3, 1, 4, 5, 2});
  TEST_ASSERT_EQUAL_STRING("{\"score\":9}", botChoice(straight, 0).c_str());

  // All five alike is a Yacht.
  Yacht five;
  five.start(2, 0, botCtx);
  rollTo(five, 0, {4, 4, 4, 4, 4});
  TEST_ASSERT_EQUAL_STRING("{\"score\":11}", botChoice(five, 0).c_str());
}

void test_bot_scores_its_last_box() {
  // With one box open it can only roll for the Yacht or fill it, and a turn must end.
  Yacht game;
  game.start(2, 0, botCtx);
  for (int box = 0; box < 11; box++) {
    turn(game, 0, {1, 1, 1, 1, 1}, box);
    turn(game, 1, {1, 1, 1, 1, 1}, box);
  }
  for (int step = 0; step < 4 && view(game)["turn"].as<int>() == 0; step++) {
    std::string move = botChoice(game, 0);
    TEST_ASSERT_TRUE(apply(game, 0, move.c_str()));
  }
  TEST_ASSERT_EQUAL(1, view(game)["turn"].as<int>());
  TEST_ASSERT_FALSE(view(game)["sheets"][0][11].isNull());
}

void test_bot_games() {
  int wins = 0, rounds = 200;
  for (int round = 0; round < rounds; round++) {
    Yacht game;
    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || botMove(game, 1, botCtx));

    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || randomMove(game, 1, botCtx));
    JsonDocument seen = view(game);
    wins += seen["totals"][0].as<int>() > seen["totals"][1].as<int>();
  }
  TEST_ASSERT_TRUE(wins >= 195);

  // A table of four bots plays to the end, and a good score is well above what chance gives.
  Yacht table;
  table.start(4, 2, botCtx);
  while (!table.over()) {
    bool moved = false;
    for (int seat = 0; seat < 4 && !moved; seat++) moved = botMove(table, seat, botCtx);
    TEST_ASSERT_TRUE(moved);
  }
  JsonDocument seen = view(table);
  for (int seat = 0; seat < 4; seat++) TEST_ASSERT_TRUE(seen["totals"][seat].as<int>() > 150);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starter_rolls_first);
  RUN_TEST(test_three_rolls_then_you_must_score);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_every_box_scores_its_own_way);
  RUN_TEST(test_turns_pass_and_dice_reset);
  RUN_TEST(test_game_ends_with_totals_and_winner);
  RUN_TEST(test_upper_bonus_at_63);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_games_survive_restore);
  RUN_TEST(test_bot_rolls_first_and_keeps_what_matters);
  RUN_TEST(test_bot_scores_its_last_box);
  RUN_TEST(test_bot_games);
  return UNITY_END();
}
