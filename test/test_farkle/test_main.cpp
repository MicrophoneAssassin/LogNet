#include <unity.h>

#include <deque>
#include <random>
#include <vector>

#include "../support/bots.h"
#include "games/farkle.h"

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

// A roll landing on `dice`, one value for each die rolled.
static void rollTo(Game& game, int seat, std::initializer_list<int> dice) {
  feed(dice);
  TEST_ASSERT_TRUE(apply(game, seat, "\"roll\""));
}

static void take(Game& game, int seat, int mask) {
  TEST_ASSERT_TRUE(apply(game, seat, ("{\"take\":" + std::to_string(mask) + "}").c_str()));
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

static int takeValue(const Game& game, int mask) {
  JsonDocument seen = view(game);
  for (JsonVariantConst pair : seen["takes"].as<JsonArrayConst>()) {
    if (pair[0].as<int>() == mask) return pair[1].as<int>();
  }
  return 0;
}

// A saved state, for setting up the end of a game without playing it.
static std::string stateOf(int players, int turn, const char* dice, const char* scores, int held = 0,
                           bool rolled = false, int points = 0, int farkled = -1, int last = -1) {
  return "{\"players\":" + std::to_string(players) + ",\"starter\":0,\"turn\":" + std::to_string(turn) +
         ",\"held\":" + std::to_string(held) + ",\"rolled\":" + (rolled ? "true" : "false") +
         ",\"points\":" + std::to_string(points) + ",\"farkled\":" + std::to_string(farkled) +
         ",\"final\":" + std::to_string(last) + ",\"dice\":" + dice + ",\"scores\":" + scores + "}";
}

static bool has(const std::vector<std::string>& moves, const char* move) {
  for (const std::string& each : moves) {
    if (each == move) return true;
  }
  return false;
}

void test_starter_rolls_first() {
  for (int starter : {0, 1}) {
    Farkle game;
    game.start(2, starter, ctx);
    TEST_ASSERT_TRUE(legal(game, 1 - starter).empty());
    std::vector<std::string> moves = legal(game, starter);
    TEST_ASSERT_EQUAL(1, moves.size());  // nothing to bank before the first roll
    TEST_ASSERT_EQUAL_STRING("\"roll\"", moves[0].c_str());
    TEST_ASSERT_FALSE(apply(game, 1 - starter, "\"roll\""));
    TEST_ASSERT_FALSE(apply(game, starter, "\"bank\""));

    JsonDocument seen = view(game);
    TEST_ASSERT_EQUAL(starter, seen["turn"].as<int>());
    TEST_ASSERT_EQUAL(0, seen["dice"][0].as<int>());
    TEST_ASSERT_EQUAL(2, seen["scores"].size());
    TEST_ASSERT_EQUAL(10000, seen["target"].as<int>());
    TEST_ASSERT_TRUE(seen["farkled"].isNull());
    TEST_ASSERT_TRUE(seen["final"].isNull());
  }
}

struct ScoreCase {
  std::initializer_list<int> dice;
  int mask, expected;
};

void test_dice_score_their_own_ways() {
  ScoreCase cases[] = {
      {{1, 2, 3, 4, 6, 6}, 1, 100},   {{5, 2, 3, 4, 6, 6}, 1, 50},    {{1, 1, 2, 3, 4, 6}, 3, 200},
      {{1, 5, 2, 3, 4, 6}, 3, 150},   {{5, 5, 2, 3, 4, 6}, 3, 100},   {{2, 2, 2, 3, 4, 6}, 7, 200},
      {{1, 1, 1, 3, 4, 6}, 7, 1000},  {{3, 3, 3, 3, 4, 5}, 15, 600},  {{4, 4, 4, 4, 4, 2}, 31, 1600},
      {{6, 6, 6, 6, 6, 6}, 63, 4800}, {{1, 1, 1, 1, 1, 1}, 63, 8000}, {{5, 5, 5, 2, 3, 6}, 7, 500},
      {{1, 2, 3, 4, 5, 6}, 63, 1500}, {{2, 2, 3, 3, 4, 4}, 63, 1500}, {{1, 1, 2, 2, 3, 3}, 63, 1500},
      {{2, 3, 2, 3, 2, 3}, 63, 500},  {{2, 2, 2, 2, 3, 3}, 15, 400},  {{1, 1, 1, 1, 5, 5}, 63, 2100},
      // a die that doesn't score can't be set aside, and neither can part of a three
      {{1, 2, 3, 4, 6, 6}, 3, 0},     {{2, 2, 3, 3, 4, 4}, 3, 0},     {{2, 2, 2, 2, 3, 3}, 63, 0},
      {{1, 2, 3, 4, 5, 6}, 31, 0},    {{2, 2, 2, 3, 4, 1}, 32, 100},
      {{2, 2, 2, 5, 5, 5}, 63, 700},  {{2, 2, 2, 2, 2, 5}, 63, 850},  {{1, 1, 3, 3, 4, 4}, 63, 1500},
  };
  for (const ScoreCase& test : cases) {
    Farkle game;
    game.start(2, 0, ctx);
    rollTo(game, 0, test.dice);
    TEST_ASSERT_EQUAL(test.expected, takeValue(game, test.mask));
    if (test.expected == 0) {
      TEST_ASSERT_FALSE(apply(game, 0, ("{\"take\":" + std::to_string(test.mask) + "}").c_str()));
      continue;
    }
    take(game, 0, test.mask);
    TEST_ASSERT_EQUAL(test.expected, view(game)["points"].as<int>());
  }
}

void test_a_roll_without_points_is_a_farkle() {
  Farkle game;
  game.start(3, 0, ctx);
  rollTo(game, 0, {2, 3, 4, 6, 2, 3});
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["farkled"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["points"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["scores"][0].as<int>());
  TEST_ASSERT_EQUAL(2, seen["dice"][0].as<int>());  // still showing, for the others to see
  TEST_ASSERT_TRUE(legal(game, 0).empty());
  TEST_ASSERT_EQUAL(1, legal(game, 1).size());

  // Points already in the turn are lost too, and the dice set aside go back.
  rollTo(game, 1, {1, 2, 3, 4, 6, 6});
  take(game, 1, 1);
  TEST_ASSERT_TRUE(view(game)["farkled"].isNull());
  rollTo(game, 1, {2, 3, 4, 6, 6});
  seen = view(game);
  TEST_ASSERT_EQUAL(2, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(1, seen["farkled"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["points"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["held"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["dice"][0].as<int>());
  TEST_ASSERT_EQUAL(0, seen["scores"][1].as<int>());

  rollTo(game, 2, {1, 2, 3, 4, 6, 6});  // the notice goes with the next roll
  TEST_ASSERT_TRUE(view(game)["farkled"].isNull());
}

void test_you_set_aside_dice_before_rolling_again() {
  Farkle game;
  game.start(2, 0, ctx);
  rollTo(game, 0, {1, 2, 3, 4, 6, 6});
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["rolled"].as<bool>());
  std::vector<std::string> moves = legal(game, 0);
  TEST_ASSERT_EQUAL(1, moves.size());  // only the 1 scores
  TEST_ASSERT_EQUAL_STRING("{\"take\":1}", moves[0].c_str());
  TEST_ASSERT_EQUAL(1, seen["takes"].size());

  take(game, 0, 1);
  seen = view(game);
  TEST_ASSERT_FALSE(seen["rolled"].as<bool>());
  TEST_ASSERT_EQUAL(1, seen["held"].as<int>());
  TEST_ASSERT_EQUAL(100, seen["points"].as<int>());
  moves = legal(game, 0);
  TEST_ASSERT_EQUAL(1, moves.size());  // 100 is not enough to get on the board
  TEST_ASSERT_EQUAL_STRING("\"roll\"", moves[0].c_str());

  // Only the five dice not set aside roll.
  rollTo(game, 0, {5, 5, 3, 4, 4});
  seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["dice"][0].as<int>());
  TEST_ASSERT_EQUAL(5, seen["dice"][1].as<int>());
  TEST_ASSERT_EQUAL(4, seen["dice"][5].as<int>());
  TEST_ASSERT_EQUAL(0, takeValue(game, 1));  // already set aside
  TEST_ASSERT_EQUAL(0, takeValue(game, 3));
  TEST_ASSERT_EQUAL(100, takeValue(game, 6));
  TEST_ASSERT_EQUAL(3, legal(game, 0).size());  // either 5, or both
}

void test_rejects_bad_moves() {
  Farkle game;
  game.start(2, 0, ctx);
  std::string before = saved(game);
  for (const char* json : {"\"bank\"", "{\"take\":1}", "\"jump\"", "null", "0", "[]", "{}", "true", "{\"roll\":0}"}) {
    TEST_ASSERT_FALSE_MESSAGE(apply(game, 0, json), json);
  }
  TEST_ASSERT_FALSE(apply(game, 1, "\"roll\""));
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());

  rollTo(game, 0, {1, 2, 3, 4, 6, 6});
  before = saved(game);
  for (const char* json : {"\"roll\"", "\"bank\"", "{\"take\":2}", "{\"take\":3}", "{\"take\":0}", "{\"take\":64}",
                           "{\"take\":-1}", "{\"take\":\"1\"}", "{\"take\":1.5}", "{\"take\":1,\"x\":1}", "{}", "null"}) {
    TEST_ASSERT_FALSE_MESSAGE(apply(game, 0, json), json);
  }
  TEST_ASSERT_FALSE(apply(game, 1, "{\"take\":1}"));
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());

  take(game, 0, 1);
  before = saved(game);
  TEST_ASSERT_FALSE(apply(game, 0, "{\"take\":1}"));  // nothing rolled to set aside
  TEST_ASSERT_FALSE(apply(game, 1, "\"roll\""));
  TEST_ASSERT_EQUAL_STRING(before.c_str(), saved(game).c_str());
}

void test_you_need_500_to_get_on_the_board() {
  Farkle game;
  game.start(2, 0, ctx);
  rollTo(game, 0, {1, 1, 2, 3, 4, 6});
  take(game, 0, 3);  // 200
  TEST_ASSERT_FALSE(apply(game, 0, "\"bank\""));
  TEST_ASSERT_FALSE(has(legal(game, 0), "\"bank\""));
  rollTo(game, 0, {5, 5, 5, 2});  // four dice left
  take(game, 0, 4 | 8 | 16);      // 500, so 700
  TEST_ASSERT_EQUAL(700, view(game)["points"].as<int>());
  TEST_ASSERT_TRUE(has(legal(game, 0), "\"bank\""));
  TEST_ASSERT_TRUE(apply(game, 0, "\"bank\""));
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(700, seen["scores"][0].as<int>());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["points"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["held"].as<int>());

  rollTo(game, 1, {2, 3, 4, 6, 2, 3});  // seat 1 farkles
  rollTo(game, 0, {1, 2, 3, 4, 6, 6});
  take(game, 0, 1);
  TEST_ASSERT_TRUE(has(legal(game, 0), "\"bank\""));  // on the board, so 100 will do
  TEST_ASSERT_TRUE(apply(game, 0, "\"bank\""));
  TEST_ASSERT_EQUAL(800, view(game)["scores"][0].as<int>());
  TEST_ASSERT_FALSE(has(legal(game, 1), "\"bank\""));
}

void test_hot_dice_roll_all_six_again() {
  Farkle game;
  game.start(2, 0, ctx);
  rollTo(game, 0, {1, 1, 1, 5, 5, 5});
  take(game, 0, 63);  // 1000 and 500
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(1500, seen["points"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["held"].as<int>());
  TEST_ASSERT_FALSE(seen["rolled"].as<bool>());
  std::vector<std::string> moves = legal(game, 0);
  TEST_ASSERT_EQUAL(2, moves.size());  // roll or bank

  // All six are rolled again, and a Farkle on them loses everything.
  rollTo(game, 0, {2, 3, 4, 6, 2, 3});
  seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["scores"][0].as<int>());

  // Or roll on and carry the points.
  Farkle more;
  more.start(2, 0, ctx);
  rollTo(more, 0, {1, 1, 1, 5, 5, 5});
  take(more, 0, 63);
  rollTo(more, 0, {1, 2, 3, 4, 6, 6});
  take(more, 0, 1);
  TEST_ASSERT_EQUAL(1600, view(more)["points"].as<int>());
  TEST_ASSERT_EQUAL(1, view(more)["held"].as<int>());
}

void test_reaching_the_target_gives_everyone_one_more_turn() {
  Farkle game;
  game.start(3, 0, ctx);
  TEST_ASSERT_TRUE(restore(game, stateOf(3, 0, "[1,1,1,5,2,3]", "[9500,9000,9400]", 15, false, 600)));
  TEST_ASSERT_TRUE(apply(game, 0, "\"bank\""));
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(10100, seen["scores"][0].as<int>());
  TEST_ASSERT_EQUAL(0, seen["final"].as<int>());
  TEST_ASSERT_FALSE(game.over());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());

  rollTo(game, 1, {1, 2, 3, 4, 6, 6});
  take(game, 1, 1);
  TEST_ASSERT_TRUE(apply(game, 1, "\"bank\""));
  TEST_ASSERT_FALSE(game.over());
  rollTo(game, 2, {2, 3, 4, 6, 2, 3});  // the last player farkles
  TEST_ASSERT_TRUE(game.over());
  seen = view(game);
  TEST_ASSERT_TRUE(seen["turn"].isNull());
  TEST_ASSERT_EQUAL(1, seen["winners"].size());
  TEST_ASSERT_EQUAL(0, seen["winners"][0].as<int>());
  TEST_ASSERT_TRUE(legal(game, 0).empty());
  TEST_ASSERT_TRUE(legal(game, 2).empty());
  TEST_ASSERT_FALSE(apply(game, 0, "\"roll\""));

  // Someone can come from behind in the last round.
  Farkle pass;
  TEST_ASSERT_TRUE(restore(pass, stateOf(2, 1, "[0,0,0,0,0,0]", "[10100,9500]", 0, false, 0, -1, 0)));
  rollTo(pass, 1, {1, 1, 1, 2, 3, 4});
  take(pass, 1, 7);
  TEST_ASSERT_TRUE(apply(pass, 1, "\"bank\""));
  TEST_ASSERT_TRUE(pass.over());
  TEST_ASSERT_EQUAL(1, view(pass)["winners"].size());
  TEST_ASSERT_EQUAL(1, view(pass)["winners"][0].as<int>());

  // The same score is shared.
  Farkle tie;
  TEST_ASSERT_TRUE(restore(tie, stateOf(2, 1, "[0,0,0,0,0,0]", "[10000,9000]", 0, false, 0, -1, 0)));
  rollTo(tie, 1, {1, 1, 1, 2, 3, 4});
  take(tie, 1, 7);
  TEST_ASSERT_TRUE(apply(tie, 1, "\"bank\""));
  TEST_ASSERT_TRUE(tie.over());
  TEST_ASSERT_EQUAL(2, view(tie)["winners"].size());

  // Banking past the target in the last round does not move the finish.
  Farkle three;
  TEST_ASSERT_TRUE(restore(three, stateOf(3, 1, "[0,0,0,0,0,0]", "[10100,9500,9000]", 0, false, 0, -1, 0)));
  rollTo(three, 1, {1, 1, 1, 2, 3, 4});
  take(three, 1, 7);
  TEST_ASSERT_TRUE(apply(three, 1, "\"bank\""));
  TEST_ASSERT_FALSE(three.over());
  TEST_ASSERT_EQUAL(0, view(three)["final"].as<int>());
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
  Farkle game;
  game.start(3, 1, ctx);
  rollTo(game, 1, {2, 3, 4, 6, 2, 3});  // a Farkle
  std::string farkle = saved(game);
  rollTo(game, 2, {1, 5, 3, 4, 6, 6});
  std::string good = saved(game);

  Farkle copy;
  TEST_ASSERT_TRUE(restore(copy, good));
  TEST_ASSERT_EQUAL_STRING(good.c_str(), saved(copy).c_str());
  TEST_ASSERT_TRUE(restore(copy, farkle));
  TEST_ASSERT_EQUAL(1, view(copy)["farkled"].as<int>());
  TEST_ASSERT_TRUE(restore(copy, good));

  std::vector<std::string> bad = {
      "{}",
      "[]",
      mutated(good, "{\"players\":1}"),
      mutated(good, "{\"players\":5}"),
      mutated(good, "{\"players\":\"3\"}"),
      mutated(good, "{\"starter\":3}"),
      mutated(good, "{\"turn\":3}"),
      mutated(good, "{\"turn\":-1}"),
      mutated(good, "{\"held\":63}"),
      mutated(good, "{\"held\":64}"),
      mutated(good, "{\"held\":1}"),  // dice set aside but no points
      mutated(good, "{\"rolled\":1}"),
      mutated(good, "{\"points\":25}"),
      mutated(good, "{\"points\":-50}"),
      mutated(good, "{\"points\":\"50\"}"),
      mutated(good, "{\"dice\":[1,5,3,4,6]}"),
      mutated(good, "{\"dice\":[1,5,3,4,6,7]}"),
      mutated(good, "{\"dice\":[1,5,3,4,6,0]}"),  // rolled but not showing
      mutated(good, "{\"dice\":[2,3,4,6,2,3]}"),  // a roll with nothing to set aside
      mutated(good, "{\"dice\":[1,5,3,4,6,\"6\"]}"),
      mutated(good, "{\"scores\":[0,0]}"),
      mutated(good, "{\"scores\":[0,0,25]}"),
      mutated(good, "{\"scores\":[0,0,300]}"),  // never banked 500
      mutated(good, "{\"scores\":[0,0,-50]}"),
      mutated(good, "{\"scores\":[0,10000,0]}"),  // past the target with no last round
      mutated(good, "{\"final\":3}"),
      mutated(good, "{\"final\":0}"),  // the last round, but nobody is past the target
      mutated(good, "{\"farkled\":0}"),  // someone lost a turn, but the dice are rolled
      mutated(good, "{\"farkled\":\"0\"}"),
      mutated(farkle, "{\"farkled\":0}"),  // not the player before the one on turn
      mutated(farkle, "{\"farkled\":3}"),
      mutated(farkle, "{\"points\":100}"),
  };
  for (const std::string& json : bad) TEST_ASSERT_FALSE_MESSAGE(restore(copy, json), json.c_str());
  TEST_ASSERT_EQUAL_STRING(good.c_str(), saved(copy).c_str());  // a refusal changes nothing

  // A finished game has nothing in the cup.
  std::string over = stateOf(2, 0, "[0,0,0,0,0,0]", "[10100,9500]", 0, false, 0, -1, 0);
  TEST_ASSERT_TRUE(restore(copy, over));
  TEST_ASSERT_TRUE(copy.over());
  TEST_ASSERT_FALSE(restore(copy, mutated(over, "{\"points\":100}")));
  TEST_ASSERT_FALSE(restore(copy, mutated(over, "{\"rolled\":true,\"dice\":[1,1,1,1,1,1]}")));
}

// Random full games of 2 to 4, saved and restored before every move.
void test_random_games_survive_restore() {
  long moves = 0;
  for (int round = 0; round < 2000; round++) {
    Farkle game;
    int players = 2 + round % 3;
    int seat = round % players;
    game.start(players, seat, ctx);
    int guard = 0;
    while (!game.over()) {
      TEST_ASSERT_TRUE_MESSAGE(++guard < 100000, "the game never ends");
      std::string state = saved(game);
      Farkle copy;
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
      JsonDocument seen = view(game);
      if (!seen["turn"].isNull()) seat = seen["turn"];
    }
    TEST_ASSERT_TRUE(view(game)["winners"].size() >= 1);
    Farkle finished;
    TEST_ASSERT_TRUE(restore(finished, saved(game)));
    TEST_ASSERT_TRUE(finished.over());
  }
  TEST_ASSERT_TRUE(moves > 2000 * 10);
}

static GameContext botCtx{[](void*) -> uint32_t { return rng(); }, nullptr, 0};

// The move the bot makes for `seat`, which is on turn.
static std::string botChoice(Farkle& game, int seat) {
  JsonDocument legalMoves, seen;
  game.legalMoves(seat, legalMoves.to<JsonArray>());
  game.view(seat, seen.to<JsonObject>());
  size_t choice = game.bot()(seat, seen.as<JsonObjectConst>(), legalMoves.as<JsonArrayConst>(), botCtx);
  std::string text;
  serializeJson(legalMoves[choice], text);
  return text;
}

void test_bot_sets_aside_wisely() {
  Farkle game;
  game.start(2, 0, botCtx);
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 0).c_str());

  // A 1 and a 5: keep five dice rolling rather than cash in the 5 as well.
  rollTo(game, 0, {1, 5, 2, 2, 3, 6});
  TEST_ASSERT_EQUAL_STRING("{\"take\":1}", botChoice(game, 0).c_str());

  // A straight is taken whole.
  Farkle straight;
  straight.start(2, 0, botCtx);
  rollTo(straight, 0, {3, 1, 4, 5, 2, 6});
  TEST_ASSERT_EQUAL_STRING("{\"take\":63}", botChoice(straight, 0).c_str());

  // Three of a kind is worth more than the loose 5.
  Farkle three;
  three.start(2, 0, botCtx);
  rollTo(three, 0, {5, 5, 5, 2, 3, 6});
  TEST_ASSERT_EQUAL_STRING("{\"take\":7}", botChoice(three, 0).c_str());
}

void test_bot_banks_or_rolls_by_the_odds() {
  Farkle game;
  // Two dice left and 1050 in hand: bank.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 0, "[1,1,1,5,2,3]", "[0,0]", 15, false, 1050)));
  TEST_ASSERT_EQUAL_STRING("\"bank\"", botChoice(game, 0).c_str());
  // Four dice left and 300: roll.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 0, "[1,1,2,3,0,0]", "[0,0]", 3, false, 600)));
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 0).c_str());
  // Hot dice are always worth rolling.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 0, "[1,1,1,5,5,5]", "[0,0]", 0, false, 3000)));
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 0).c_str());
  // Not on the board yet, so it can't bank.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 0, "[1,1,1,5,2,3]", "[0,0]", 15, false, 300)));
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 0).c_str());
  // Past the target: bank.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 0, "[0,0,0,0,0,0]", "[9500,0]", 0, false, 600)));
  TEST_ASSERT_EQUAL_STRING("\"bank\"", botChoice(game, 0).c_str());
}

void test_bot_in_the_last_round_plays_to_pass_the_leader() {
  Farkle game;
  // 9000 plus 900 is still behind 10500, so keep rolling with two dice.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 1, "[1,1,1,5,2,3]", "[10500,9000]", 15, false, 900, -1, 0)));
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 1).c_str());
  // 9000 plus 1600 is ahead, so take it.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 1, "[1,1,1,5,2,3]", "[10500,9000]", 15, false, 1600, -1, 0)));
  TEST_ASSERT_EQUAL_STRING("\"bank\"", botChoice(game, 1).c_str());
  // Reaching the target is no good while the leader is further past it.
  TEST_ASSERT_TRUE(restore(game, stateOf(2, 1, "[1,1,1,5,2,3]", "[11000,9500]", 15, false, 900, -1, 0)));
  TEST_ASSERT_EQUAL_STRING("\"roll\"", botChoice(game, 1).c_str());
}

void test_bot_games() {
  int wins = 0, rounds = 200;
  for (int round = 0; round < rounds; round++) {
    Farkle game;
    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || botMove(game, 1, botCtx));

    game.start(2, round & 1, botCtx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, botCtx) || randomMove(game, 1, botCtx));
    JsonDocument seen = view(game);
    wins += seen["scores"][0].as<int>() > seen["scores"][1].as<int>();
  }
  TEST_ASSERT_TRUE(wins >= 195);

  // A table of four bots plays to the end, with a winner past the target.
  for (int round = 0; round < 20; round++) {
    Farkle table;
    table.start(4, round & 3, botCtx);
    while (!table.over()) {
      bool moved = false;
      for (int seat = 0; seat < 4 && !moved; seat++) moved = botMove(table, seat, botCtx);
      TEST_ASSERT_TRUE(moved);
    }
    JsonDocument seen = view(table);
    TEST_ASSERT_TRUE(seen["scores"][seen["winners"][0].as<int>()].as<int>() >= 10000);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starter_rolls_first);
  RUN_TEST(test_dice_score_their_own_ways);
  RUN_TEST(test_a_roll_without_points_is_a_farkle);
  RUN_TEST(test_you_set_aside_dice_before_rolling_again);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_you_need_500_to_get_on_the_board);
  RUN_TEST(test_hot_dice_roll_all_six_again);
  RUN_TEST(test_reaching_the_target_gives_everyone_one_more_turn);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_games_survive_restore);
  RUN_TEST(test_bot_sets_aside_wisely);
  RUN_TEST(test_bot_banks_or_rolls_by_the_odds);
  RUN_TEST(test_bot_in_the_last_round_plays_to_pass_the_leader);
  RUN_TEST(test_bot_games);
  return UNITY_END();
}
