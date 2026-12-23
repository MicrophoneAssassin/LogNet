// Arcade tokens: every other game pays once when it is finished, the daily
// limit, what tokens buy, and the power going at every save.

#include <unity.h>

#include <memory>

#include "../support/delves.h"
#include "../support/fake_host.h"
#include "games/catalog.h"

void setUp() {}
void tearDown() {}

static const std::string ANN = "ann-token-0123456789";
static const std::string BOB = "bob-token-0123456789";

struct LuckyHost : FakeHost {
  uint32_t state = 12345;
  uint32_t random() override { return xorshift(&state); }
};

// Two random players could take forever over some games, so people here play as the
// game's own bot would.
static Bot botFor(const std::string& id) {
  std::unique_ptr<Game> games[] = {std::make_unique<FortyFives>(), std::make_unique<TicTacToe>(), std::make_unique<FourInARow>(), std::make_unique<Yacht>(),
                                   std::make_unique<Farkle>(), std::make_unique<Cribbage>(), std::make_unique<Mancala>()};
  for (const auto& game : games) {
    if (id == game->id()) return game->bot();
  }
  TEST_FAIL_MESSAGE(("add this game here: " + id).c_str());
  return nullptr;
}

// Client 1 is Ann and 2 is Bob, both looking at one table.
struct Fixture {
  LuckyHost host;
  std::unique_ptr<Hub> hub;
  std::string game;
  Bot bot;

  explicit Fixture(const std::string& game, bool trip = true) : game(game), bot(botFor(game)) {
    restart();
    if (trip) say(1, "{\"t\":\"follow\",\"page\":\"camp\"}");
  }
  void restart() {
    hub = std::make_unique<Hub>(host);
    addAllGames(*hub);
    host.sent.clear();
    for (uint32_t id : {1, 2}) {
      hub->connected(id);
      say(id, "{\"t\":\"hello\",\"token\":\"" + (id == 1 ? ANN : BOB) + "\",\"name\":\"" + (id == 1 ? "Ann" : "Bob") + "\"}");
      say(id, "{\"t\":\"open\",\"game\":\"" + game + "\"}");
    }
  }
  void say(uint32_t client, const std::string& text) { hub->message(client, text); }
  JsonDocument room(uint32_t client = 1) {
    host.sent[client].clear();
    say(client, "{\"t\":\"open\",\"game\":\"" + game + "\"}");
    return host.last(client, "room");
  }
  void table(uint32_t client, const std::string& type, const std::string& more = "") {
    std::string v = room(client)["v"].as<std::string>();
    say(client, "{\"t\":\"" + type + "\",\"v\":" + v + more + "}");
  }
  // Whoever can move does. Returns whether anything changed.
  bool step() {
    for (uint32_t client : {1, 2}) {
      JsonDocument view = room(client);
      JsonArrayConst legal = view["legal"];
      if (view["state"] != "playing" || legal.size() == 0) continue;
      std::string move;
      GameContext ctx{xorshift, &host.state, host.now};
      serializeJson(legal[bot(view["you"], view["view"].as<JsonObjectConst>(), legal, ctx)], move);
      say(client, "{\"t\":\"act\",\"v\":" + view["v"].as<std::string>() + ",\"move\":" + move + "}");
      return true;
    }
    uint32_t before = room()["v"];
    host.now += 10000;  // longer than any bot waits
    hub->tick();
    return room()["v"] != before;
  }
  void sitDown(bool bot) {
    table(1, "sit", ",\"seat\":0");
    bot ? table(1, "bot", ",\"seat\":1") : table(2, "sit", ",\"seat\":1");
    if (room()["state"] == "waiting") table(1, "start");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("playing", room()["state"], game.c_str());
  }
  void finish() {
    for (int i = 0; room()["state"] != "over"; i++) {
      TEST_ASSERT_TRUE_MESSAGE(i < 20000 && step(), (game + " got stuck").c_str());
    }
  }
  JsonDocument saved(const std::string& key) {
    JsonDocument doc;
    deserializeJson(doc, host.files[key]);
    return doc;
  }
  int tokens() { return saved("world")["tokens"] | 0; }
  std::string act(const std::string& what) {
    host.sent[1].clear();
    say(1, "{\"t\":\"follow\",\"page\":\"camp\"}");
    say(1, "{\"t\":\"do\"," + what + "}");
    return host.last(1, "error")["code"] | "";
  }
};

static std::vector<std::string> arcade() {
  FakeHost host;
  Hub hub(host);
  addAllGames(hub);
  hub.connected(1);
  hub.message(1, "{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Ann\"}");
  JsonDocument list = host.last(1, "hub");
  std::vector<std::string> games;
  for (JsonObjectConst game : list["games"].as<JsonArrayConst>()) {
    if (game["id"] != "dungeon") games.push_back(game["id"]);
  }
  return games;
}

void test_every_game_pays_once_when_it_is_finished() {
  std::vector<std::string> games = arcade();
  TEST_ASSERT_TRUE(games.size() >= 7);
  for (const std::string& game : games) {
    for (bool bot : {true, false}) {
      Fixture f(game);
      f.sitDown(bot);
      TEST_ASSERT_EQUAL_MESSAGE(0, f.tokens(), game.c_str());
      f.finish();
      int expected = bot ? 2 : 3;
      TEST_ASSERT_EQUAL_MESSAGE(expected, f.tokens(), game.c_str());
      // Nothing after that pays again.
      f.table(1, "leave");
      f.table(2, "leave");
      f.restart();
      for (int i = 0; i < 20; i++) {
        f.host.now += 11000;
        f.hub->tick();
      }
      TEST_ASSERT_EQUAL_MESSAGE(expected, f.tokens(), game.c_str());
    }
  }
}

void test_the_players_are_told() {
  Fixture f("tictactoe");
  f.sitDown(true);
  while (true) {
    f.host.sent.clear();
    if (f.host.files["room_tictactoe"].find("\"collected\":true") != std::string::npos) break;
    f.step();
    if (!f.host.last(2, "news").isNull()) TEST_FAIL_MESSAGE("someone watching was told");
    if (f.tokens()) return;
  }
  TEST_FAIL_MESSAGE("never paid");
}

void test_a_game_nobody_finished_pays_nothing() {
  Fixture f("tictactoe");
  f.sitDown(true);
  f.table(1, "close");
  TEST_ASSERT_EQUAL(0, f.tokens());
  // Only bots are left, once Ann's seat is given to one.
  f.table(1, "sit", ",\"seat\":0");
  f.table(1, "bot", ",\"seat\":1");
  f.table(2, "free", ",\"seat\":0");
  TEST_ASSERT_EQUAL(0, f.tokens());
}

void test_nothing_is_owed_before_a_trip_begins() {
  Fixture f("tictactoe", false);
  f.sitDown(true);
  f.finish();
  TEST_ASSERT_EQUAL(0, f.host.files.count("world"));
  TEST_ASSERT_EQUAL(0, f.saved("room_tictactoe")["owed"].size());
  f.say(1, "{\"t\":\"follow\",\"page\":\"camp\"}");
  f.table(1, "leave");
  TEST_ASSERT_EQUAL(0, f.tokens());
}

void test_a_day_has_a_limit() {
  Fixture f("tictactoe");
  f.sitDown(true);
  for (int i = 0; i < 6; i++) {
    f.finish();
    f.table(1, "start");
  }
  TEST_ASSERT_EQUAL(Prizes::kDailyTokens, f.tokens());
  f.host.now += 100 * 60000;  // the next Bobtown day
  f.hub->tick();
  f.finish();
  TEST_ASSERT_EQUAL(Prizes::kDailyTokens + 2, f.tokens());
}

// The power goes after none, one, two... of the last step's saves, then the game
// is played on. However it went, it is worth the same.
void test_a_power_cut_at_every_save_pays_exactly_once() {
  Fixture start("tictactoe");
  start.sitDown(false);
  std::map<std::string, std::string> before;
  uint32_t luck = 0, now = 0;
  while (start.room()["state"] != "over") {
    before = start.host.files;
    luck = start.host.state;
    now = start.host.now;
    start.step();
  }
  TEST_ASSERT_EQUAL(3, start.tokens());
  for (int saves = 0; saves <= 4; saves++) {
    Fixture f("tictactoe");
    f.host.files = before;
    f.host.state = luck;
    f.host.now = now;
    f.restart();
    f.host.savesLeft = saves;
    f.step();
    f.host.savesLeft = -1;
    f.restart();
    f.finish();
    TEST_ASSERT_EQUAL_MESSAGE(3, f.tokens(), std::to_string(saves).c_str());
    TEST_ASSERT_EQUAL(0, f.saved("room_tictactoe")["owed"].size());
  }
}

void test_a_failed_save_is_paid_later() {
  Fixture f("tictactoe");
  f.sitDown(true);
  f.host.failKey = "world";
  f.finish();
  TEST_ASSERT_EQUAL(0, f.tokens());
  f.host.failKey.clear();
  f.host.now += 11000;
  f.hub->tick();
  TEST_ASSERT_EQUAL(2, f.tokens());
}

void test_a_table_saved_before_tokens_stays_unpaid() {
  Fixture f("tictactoe");
  f.sitDown(true);
  f.finish();
  JsonDocument room = f.saved("room_tictactoe");
  room.remove("owed");
  room.remove("collected");
  f.host.files["room_tictactoe"].clear();
  serializeJson(room, f.host.files["room_tictactoe"]);
  f.restart();
  TEST_ASSERT_EQUAL_STRING("over", f.room()["state"]);
  f.table(1, "leave");
  TEST_ASSERT_EQUAL(2, f.tokens());
}

void test_prizes() {
  Fixture f("tictactoe");
  TEST_ASSERT_EQUAL_STRING("no_tokens", f.act("\"do\":\"prize\",\"item\":0").c_str());
  JsonDocument world = f.saved("world");
  world["tokens"] = 20;
  f.host.files["world"].clear();
  serializeJson(world, f.host.files["world"]);
  f.restart();
  TEST_ASSERT_EQUAL_STRING("", f.act("\"do\":\"prize\",\"item\":1").c_str());
  TEST_ASSERT_EQUAL_STRING("", f.act("\"do\":\"prize\",\"item\":1").c_str());  // the same tap again
  TEST_ASSERT_EQUAL(16, f.tokens());
  f.restart();
  TEST_ASSERT_EQUAL_STRING("", f.act("\"do\":\"prize\",\"item\":0").c_str());
  JsonDocument camp = f.host.last(1, "camp");
  TEST_ASSERT_EQUAL(13, camp["tokens"].as<int>());
  TEST_ASSERT_EQUAL(Prizes::kCount, camp["prizes"].size());
  TEST_ASSERT_TRUE(camp["prizes"][0]["have"].as<bool>());
  TEST_ASSERT_TRUE(camp["prizes"][1]["have"].as<bool>());
  TEST_ASSERT_FALSE(camp["prizes"][2]["have"].as<bool>());
  for (const char* bad : {"-1", "8", "\"flag\"", "null"}) {
    TEST_ASSERT_EQUAL_STRING("bad_message", f.act(std::string("\"do\":\"prize\",\"item\":") + bad).c_str());
  }
  TEST_ASSERT_EQUAL(13, f.tokens());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_game_pays_once_when_it_is_finished);
  RUN_TEST(test_the_players_are_told);
  RUN_TEST(test_a_game_nobody_finished_pays_nothing);
  RUN_TEST(test_nothing_is_owed_before_a_trip_begins);
  RUN_TEST(test_a_day_has_a_limit);
  RUN_TEST(test_a_power_cut_at_every_save_pays_exactly_once);
  RUN_TEST(test_a_failed_save_is_paid_later);
  RUN_TEST(test_a_table_saved_before_tokens_stays_unpaid);
  RUN_TEST(test_prizes);
  return UNITY_END();
}
