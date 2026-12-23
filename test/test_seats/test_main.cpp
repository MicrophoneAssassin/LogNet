// Seats, bots and tables of 2 to 4, through the hub.

#include <unity.h>

#include <algorithm>

#include "../support/fake_host.h"
#include "games/catalog.h"

void setUp() {}
void tearDown() {}

// Players take turns to count up to ten, by one or two. Whoever gets there wins.
class CountUp : public Game {
 public:
  const char* id() const override { return "count_up"; }
  const char* title() const override { return "Count Up"; }
  int maxPlayers() const override { return 4; }
  Bot bot() const override {
    return [](int, JsonObjectConst, JsonArrayConst, GameContext&) -> size_t { return 0; };
  }
  void start(int players, int starter, GameContext&) override {
    players_ = players;
    turn_ = starter;
    count_ = 0;
  }
  bool over() const override { return count_ >= 10; }
  void legalMoves(int seat, JsonArray out) const override {
    if (over() || seat != turn_) return;
    out.add(1);
    out.add(2);
  }
  bool apply(int seat, JsonVariantConst move, GameContext&) override {
    if (over() || seat != turn_ || (move != 1 && move != 2)) return false;
    count_ += move.as<int>();
    turn_ = (turn_ + 1) % players_;
    return true;
  }
  void view(int, JsonObject out) const override {
    out["turn"] = turn_;
    out["count"] = count_;
  }
  void save(JsonObject out) const override {
    view(0, out);
    out["players"] = players_;
  }
  bool restore(JsonObjectConst in) override {
    turn_ = in["turn"];
    count_ = in["count"];
    players_ = in["players"];
    return players_ >= 2;
  }

 private:
  int players_ = 0, turn_ = 0, count_ = 0;
};

// Like CountUp, but for people only.
class NoBots : public CountUp {
 public:
  const char* id() const override { return "no_bots"; }
  Bot bot() const override { return nullptr; }
};

// Client 1 is Ann, 2 is Bob and so on.
struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;
  std::string game;

  explicit Fixture(const std::string& id) : game(id) { restart(); }

  void restart() {
    hub = std::make_unique<Hub>(host);
    addAllGames(*hub);
    hub->addGame(std::make_unique<CountUp>());
    hub->addGame(std::make_unique<NoBots>());
    host.sent.clear();
    const char* names[] = {"Ann", "Bob", "Cat", "Dan", "Eve"};
    for (uint32_t id = 1; id <= 5; id++) {
      std::string name = names[id - 1];
      hub->connected(id);
      hub->message(id, "{\"t\":\"hello\",\"token\":\"" + name + "-token-0123456789\",\"name\":\"" + name + "\"}");
      hub->message(id, "{\"t\":\"open\",\"game\":\"" + game + "\"}");
    }
  }
  JsonDocument room(uint32_t client = 1) { return host.last(client, "room"); }
  std::string state() { return room()["state"]; }
  // Sends an action and returns the error it got, or "".
  std::string act(uint32_t client, const std::string& type, const std::string& more = "") {
    return actAt(room(client)["v"], client, type, more);
  }
  // The same, from a phone that had only seen this version of the table.
  std::string actAt(uint32_t version, uint32_t client, const std::string& type, const std::string& more = "") {
    std::string v = std::to_string(version);
    host.sent[client].erase(
        std::remove_if(host.sent[client].begin(), host.sent[client].end(),
                       [](const std::string& m) { return m.find("\"t\":\"error\"") != std::string::npos; }),
        host.sent[client].end());
    hub->message(client, "{\"t\":\"" + type + "\",\"v\":" + v + more + "}");
    return host.last(client, "error")["code"] | "";
  }
  std::string seat(uint32_t client, const std::string& type, int number) {
    return act(client, type, ",\"seat\":" + std::to_string(number));
  }
  std::string name(int number) { return room()["seats"][number]["name"] | ""; }
  bool tick(uint32_t ms) {
    uint32_t before = room()["v"];
    host.now += ms;
    hub->tick();
    return room()["v"] != before;
  }
};

static void check(const char* expected, const std::string& actual) {
  TEST_ASSERT_EQUAL_STRING(expected, actual.c_str());
}

void test_bot_fills_a_seat_and_plays() {
  Fixture f("tictactoe");
  check("not_seated", f.seat(1, "bot", 1));  // only someone at the table can add one
  check("", f.seat(1, "sit", 0));
  check("seat_taken", f.seat(1, "bot", 0));
  check("illegal", f.seat(1, "bot", 2));
  check("illegal", f.seat(1, "bot", -1));
  check("", f.seat(1, "bot", 1));
  check("playing", f.state());
  JsonDocument room = f.room();
  TEST_ASSERT_TRUE(room["seats"][1]["bot"].as<bool>());
  TEST_ASSERT_TRUE(room["seats"][1]["online"].as<bool>());
  TEST_ASSERT_FALSE(room["seats"][0]["bot"].as<bool>());

  TEST_ASSERT_FALSE(f.tick(60000));  // Ann's turn: the bot waits
  check("", f.act(1, "act", ",\"move\":4"));
  TEST_ASSERT_FALSE(f.tick(999));
  TEST_ASSERT_TRUE(f.tick(1));
  TEST_ASSERT_FALSE(f.tick(60000));  // one move only
  TEST_ASSERT_EQUAL(8 - 1, f.room()["legal"].size());
}

// A person against a bot, with the power cut before every step.
// `varied` changes what "random" returns at every step, for dice games where the
// same roll for ever would never end a turn.
static void playThrough(const char* game, int steps, bool varied = false) {
  Fixture f(game);
  f.seat(1, "sit", 1);
  f.seat(1, "bot", 0);
  if (f.state() == "waiting") check("", f.act(1, "start"));  // a table that could take more players waits
  while (f.state() != "over") {
    TEST_ASSERT_TRUE_MESSAGE(--steps > 0, "the game never ends");
    if (varied) f.host.nextRandom = f.host.nextRandom * 1664525u + 1013904223u;
    f.restart();
    JsonDocument room = f.room();
    TEST_ASSERT_TRUE(room["seats"][0]["bot"].as<bool>());
    // The bot goes first if both may, as a person in the dungeon can always
    // change a pick.
    if (f.tick(10000)) continue;
    TEST_ASSERT_TRUE(room["legal"].size() > 0);
    std::string move;
    serializeJson(room["legal"][0], move);
    check("", f.act(1, "act", ",\"move\":" + move));
  }
  TEST_ASSERT_FALSE(f.tick(60000));  // "Play again" is for people
  TEST_ASSERT_EQUAL(0, f.host.logs.size());
  check("", f.act(1, "start"));
  check("playing", f.state());
}
void test_tictactoe_against_a_bot() { playThrough("tictactoe", 20); }
void test_forty_fives_against_a_bot() { playThrough("forty_fives", 2000); }
void test_four_in_a_row_against_a_bot() { playThrough("four_in_a_row", 50); }
void test_yacht_against_a_bot() { playThrough("yacht", 300); }
void test_farkle_against_a_bot() { playThrough("farkle", 3000, true); }
void test_cribbage_against_a_bot() { playThrough("cribbage", 1000); }
void test_mancala_against_a_bot() { playThrough("mancala", 200); }
void test_dungeon_with_a_bot() { playThrough("dungeon", 3000, true); }

void test_summary_stays_before_a_bot_deals() {
  Fixture f("forty_fives");
  f.seat(1, "sit", 0);
  f.seat(1, "bot", 1);
  check("", f.act(1, "start"));  // the table could take more players
  for (int step = 0; step < 500; step++) {
    JsonDocument room = f.room();
    if (room["view"]["phase"] == "scored" && room["legal"].size() == 0 && room["state"] == "playing") {
      TEST_ASSERT_FALSE(f.tick(7999));
      TEST_ASSERT_TRUE(f.tick(1));
      TEST_ASSERT_EQUAL_STRING("bid", f.room()["view"]["phase"]);
      return;
    }
    if (room["state"] == "over") {
      f.act(1, "start");
    } else if (room["legal"].size()) {
      std::string move;
      serializeJson(room["legal"][room["legal"].size() - 1], move);  // bid 30, so nobody passes it out
      f.act(1, "act", ",\"move\":" + move);
    } else {
      f.tick(8000);
    }
  }
  TEST_FAIL_MESSAGE("a bot never dealt");
}

void test_swapping_people_and_bots() {
  Fixture f("tictactoe");
  f.seat(1, "sit", 0);
  f.seat(1, "bot", 1);
  f.act(1, "act", ",\"move\":4");
  check("seat_taken", f.seat(2, "sit", 1));
  check("", f.seat(1, "free", 1));  // the bot makes way for Bob, mid-game
  check("paused", f.state());
  check("", f.seat(2, "sit", 1));
  TEST_ASSERT_EQUAL(8, f.room(2)["legal"].size());
  TEST_ASSERT_FALSE(f.tick(60000));
  check("", f.act(2, "leave"));
  check("", f.seat(1, "bot", 1));  // and a bot takes over from Bob
  TEST_ASSERT_TRUE(f.tick(1000));

  // A lost phone keeps the game for whoever sits down next...
  check("", f.seat(3, "free", 0));
  check("paused", f.state());
  TEST_ASSERT_FALSE(f.tick(60000));
  check("", f.seat(3, "sit", 0));
  check("playing", f.state());
  TEST_ASSERT_EQUAL(7, f.room(3)["legal"].size());
  // ...but leaving ends it, rather than leave a bot sitting there.
  check("", f.act(3, "leave"));
  check("waiting", f.state());
  check("", f.name(1));
}

void test_table_of_four_fills_up() {
  Fixture f("count_up");
  TEST_ASSERT_EQUAL(4, f.room()["seats"].size());
  f.seat(1, "sit", 0);
  check("not_playing", f.act(1, "start"));  // needs two
  f.seat(1, "bot", 1);
  f.seat(1, "bot", 3);
  check("Chip", f.name(1));
  check("Pixel", f.name(3));
  check("waiting", f.state());
  TEST_ASSERT_TRUE(f.room()["canStart"].as<bool>());
  f.seat(2, "sit", 2);
  check("playing", f.state());  // full, so it starts by itself
  TEST_ASSERT_EQUAL(4, f.room()["players"].as<int>());
  TEST_ASSERT_FALSE(f.room()["canStart"].as<bool>());

  // Ann, Chip, Bob, Pixel, and round again.
  for (int turn = 0; turn < 10; turn++) {
    f.restart();
    TEST_ASSERT_EQUAL(turn % 4, f.room()["view"]["turn"].as<int>());
    if (turn % 2) {
      TEST_ASSERT_TRUE(f.tick(1000));
    } else {
      check("", f.act(turn % 4 ? 2 : 1, "act", ",\"move\":1"));
    }
  }
  check("over", f.state());
  f.act(2, "start");
  TEST_ASSERT_EQUAL(1, f.room()["view"]["turn"].as<int>());  // the next seat goes first
}

void test_starting_with_empty_seats() {
  Fixture f("count_up");
  f.seat(1, "sit", 1);
  f.seat(2, "sit", 3);
  check("not_seated", f.act(3, "start"));
  check("", f.act(1, "start"));
  check("in_progress", f.act(1, "start"));
  JsonDocument room = f.room();
  TEST_ASSERT_EQUAL(2, room["players"].as<int>());
  check("Ann", f.name(0));  // moved up to the first seats
  check("Bob", f.name(1));
  TEST_ASSERT_EQUAL(0, room["you"].as<int>());
  check("in_progress", f.seat(3, "sit", 2));  // closed until the game ends
  check("in_progress", f.seat(1, "bot", 2));

  f.act(2, "leave");
  check("paused", f.state());
  check("not_playing", f.act(1, "act", ",\"move\":1"));
  f.seat(3, "sit", 1);
  check("playing", f.state());

  for (int turn = 0; turn < 5; turn++) check("", f.act(turn % 2 ? 3 : 1, "act", ",\"move\":2"));
  check("over", f.state());
  check("", f.seat(4, "sit", 2));  // now Dan can join the next one
  check("over", f.state());
  check("", f.act(4, "start"));
  TEST_ASSERT_EQUAL(3, f.room()["players"].as<int>());
}

void test_game_without_bots() {
  Fixture f("no_bots");
  f.seat(1, "sit", 0);
  TEST_ASSERT_FALSE(f.room()["bots"].as<bool>());
  check("illegal", f.seat(1, "bot", 1));
}

// Both throw to the crib before either phone hears about the other's throw.
void test_choosing_at_the_same_moment() {
  Fixture f("cribbage");
  f.seat(1, "sit", 0);
  f.seat(2, "sit", 1);
  uint32_t seen = f.room()["v"];
  const std::string crib = ",\"move\":{\"crib\":3}";
  check("", f.actAt(seen, 1, "act", crib));
  check("stale", f.actAt(seen, 1, "act", crib));  // a double tap still does nothing
  check("", f.actAt(seen, 2, "act", crib));
  TEST_ASSERT_EQUAL_STRING("play", f.room()["view"]["phase"]);
  TEST_ASSERT_EQUAL(seen + 2, f.room()["v"].as<uint32_t>());
  check("stale", f.actAt(seen, 2, "act", crib));
}

// The same against a bot, which throws while a person's tap is on its way.
void test_choosing_while_a_bot_does() {
  Fixture f("cribbage");
  f.seat(1, "sit", 0);
  f.seat(1, "bot", 1);
  uint32_t seen = f.room()["v"];
  TEST_ASSERT_TRUE(f.tick(10000));
  check("stale", f.actAt(seen - 1, 1, "act", ",\"move\":{\"crib\":3}"));  // from before the deal
  check("", f.actAt(seen, 1, "act", ",\"move\":{\"crib\":3}"));
}

// Seeing an old table is only fine while the choice is the same one.
void test_old_choices_are_stale() {
  Fixture f("cribbage");
  f.seat(1, "sit", 0);
  f.seat(2, "sit", 1);
  uint32_t seen = f.room()["v"];
  const std::string crib = ",\"move\":{\"crib\":3}";
  check("", f.actAt(seen, 1, "act", crib));
  check("", f.seat(3, "free", 1));  // someone else takes over Bob's hand
  check("", f.seat(3, "sit", 1));
  check("stale", f.actAt(seen, 3, "act", crib));
  check("", f.act(3, "act", crib));

  // On to the next hand, where the same two cards of a new six could be thrown.
  for (int step = 0; f.room()["view"]["phase"] != "discard"; step++) {
    TEST_ASSERT_TRUE_MESSAGE(step < 100, "the hand never ends");
    uint32_t client = f.room(1)["legal"].size() ? 1 : 3;
    std::string move;
    serializeJson(f.room(client)["legal"][0], move);
    check("", f.act(client, "act", ",\"move\":" + move));
  }
  check("stale", f.actAt(seen, 1, "act", crib));
  check("stale", f.actAt(seen, 3, "act", crib));
}

// A table saved before bots existed still loads.
void test_old_save() {
  Fixture f("tictactoe");
  f.host.files["room_tictactoe"] =
      "{\"format\":1,\"version\":3,\"started\":true,\"lastStarter\":0,\"seats\":["
      "{\"token\":\"Ann-token-0123456789\",\"name\":\"Ann\"},"
      "{\"token\":\"Bob-token-0123456789\",\"name\":\"Bob\"}],"
      "\"state\":{\"cells\":[0,-1,-1,-1,-1,-1,-1,-1,-1],\"starter\":0}}";
  f.restart();
  check("playing", f.state());
  TEST_ASSERT_EQUAL(8, f.room(2)["legal"].size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_bot_fills_a_seat_and_plays);
  RUN_TEST(test_tictactoe_against_a_bot);
  RUN_TEST(test_forty_fives_against_a_bot);
  RUN_TEST(test_four_in_a_row_against_a_bot);
  RUN_TEST(test_mancala_against_a_bot);
  RUN_TEST(test_dungeon_with_a_bot);
  RUN_TEST(test_yacht_against_a_bot);
  RUN_TEST(test_farkle_against_a_bot);
  RUN_TEST(test_cribbage_against_a_bot);
  RUN_TEST(test_summary_stays_before_a_bot_deals);
  RUN_TEST(test_swapping_people_and_bots);
  RUN_TEST(test_table_of_four_fills_up);
  RUN_TEST(test_starting_with_empty_seats);
  RUN_TEST(test_game_without_bots);
  RUN_TEST(test_choosing_at_the_same_moment);
  RUN_TEST(test_choosing_while_a_bot_does);
  RUN_TEST(test_old_choices_are_stale);
  RUN_TEST(test_old_save);
  return UNITY_END();
}
