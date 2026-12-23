#include <unity.h>

#include "../support/fake_host.h"
#include "games/catalog.h"
#include "text.h"

static const std::string ANN = "ann-token-0123456789";
static const std::string BOB = "bob-token-0123456789";
static const std::string CAT = "cat-token-0123456789";

constexpr int kTicTacToe = 1;  // its place in the game list

void setUp() {}
void tearDown() {}

// A hub on a fake host, with helpers that act like browsers.
struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;

  Fixture() { restart(); }

  // As if the power was pulled: only saved files survive.
  void restart() {
    hub = std::make_unique<Hub>(host);
    addAllGames(*hub);
    host.sent.clear();
  }
  void say(uint32_t client, const std::string& text) { hub->message(client, text); }
  void join(uint32_t client, const std::string& token, const std::string& name) {
    hub->connected(client);
    say(client, "{\"t\":\"hello\",\"token\":\"" + token + "\",\"name\":\"" + name + "\"}");
    say(client, "{\"t\":\"open\",\"game\":\"tictactoe\"}");
  }
  void sit(uint32_t client, int seat) {
    say(client, "{\"t\":\"sit\",\"seat\":" + std::to_string(seat) + "}");
  }
  void versioned(uint32_t client, const std::string& fields, uint32_t v) {
    say(client, "{" + fields + ",\"v\":" + std::to_string(v) + "}");
  }
  void move(uint32_t client, int cell) {
    versioned(client, "\"t\":\"act\",\"move\":" + std::to_string(cell), version(client));
  }
  JsonDocument room(uint32_t client) { return host.last(client, "room"); }
  uint32_t version(uint32_t client) { return room(client)["v"]; }
  std::string state(uint32_t client) { return room(client)["state"]; }
  std::string error(uint32_t client) {
    JsonDocument doc = host.last(client, "error");
    return doc["code"] | "";
  }
  // Ann (client 1) is X and moves first; Bob (client 2) is O.
  void startGame() {
    join(1, ANN, "Ann");
    join(2, BOB, "Bob");
    sit(1, 0);
    sit(2, 1);
  }
};

void test_game_starts_when_both_sit() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.join(2, BOB, "Bob");
  TEST_ASSERT_EQUAL_STRING("waiting", f.state(1).c_str());
  f.sit(1, 0);
  TEST_ASSERT_EQUAL_STRING("waiting", f.state(2).c_str());
  f.sit(2, 1);
  for (uint32_t client : {1, 2}) {
    JsonDocument room = f.room(client);
    TEST_ASSERT_EQUAL_STRING("playing", room["state"]);
    TEST_ASSERT_EQUAL(client - 1, room["you"].as<int>());
    TEST_ASSERT_EQUAL_STRING("Ann", room["seats"][0]["name"]);
    TEST_ASSERT_TRUE(room["seats"][1]["online"].as<bool>());
  }
  TEST_ASSERT_EQUAL(9, f.room(1)["legal"].size());
  TEST_ASSERT_EQUAL(0, f.room(2)["legal"].size());
}

void test_full_game_then_again_alternates_starter() {
  Fixture f;
  f.startGame();
  f.move(1, 0);
  f.move(2, 3);
  f.move(1, 1);
  f.move(2, 4);
  f.move(1, 2);
  TEST_ASSERT_EQUAL_STRING("over", f.state(2).c_str());
  TEST_ASSERT_EQUAL(0, f.room(2)["view"]["winner"].as<int>());
  f.versioned(2, "\"t\":\"start\"", f.version(2));
  TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());
  TEST_ASSERT_EQUAL(1, f.room(1)["view"]["turn"].as<int>());
}

void test_duplicate_and_stale_taps_rejected() {
  Fixture f;
  f.startGame();
  uint32_t v = f.version(1);
  f.versioned(1, "\"t\":\"act\",\"move\":0", v);
  TEST_ASSERT_EQUAL(v + 1, f.version(1));
  f.versioned(1, "\"t\":\"act\",\"move\":0", v);
  TEST_ASSERT_EQUAL_STRING("stale", f.error(1).c_str());
  f.say(1, "{\"t\":\"act\",\"move\":5}");
  TEST_ASSERT_EQUAL_STRING("stale", f.error(1).c_str());
  f.move(1, 5);  // current version, but not Ann's turn
  TEST_ASSERT_EQUAL_STRING("illegal", f.error(1).c_str());
  TEST_ASSERT_EQUAL(v + 1, f.version(1));
}

void test_spectator_watches_but_cannot_act() {
  Fixture f;
  f.startGame();
  f.join(3, CAT, "Cat");
  f.move(1, 4);
  JsonDocument room = f.room(3);
  TEST_ASSERT_TRUE(room["you"].isNull());
  TEST_ASSERT_EQUAL(0, room["legal"].size());
  TEST_ASSERT_EQUAL(0, room["view"]["cells"][4].as<int>());
  f.move(3, 0);
  TEST_ASSERT_EQUAL_STRING("not_seated", f.error(3).c_str());
  f.sit(3, 0);
  TEST_ASSERT_EQUAL_STRING("seat_taken", f.error(3).c_str());
}

void test_tokens_are_never_sent() {
  Fixture f;
  f.startGame();
  f.join(3, CAT, "Cat");
  f.move(1, 4);
  f.say(1, "{\"t\":\"add\",\"text\":\"hi\"}");
  f.say(1, "{\"t\":\"pad\",\"v\":0,\"text\":\"hi\"}");
  f.hub->disconnected(2);
  for (const auto& client : f.host.sent) {
    for (const std::string& message : client.second) {
      TEST_ASSERT_TRUE(message.find("-token-") == std::string::npos);
    }
  }
}

void test_reconnect_mid_game() {
  Fixture f;
  f.startGame();
  f.move(1, 4);
  uint32_t v = f.version(1);
  f.hub->disconnected(2);
  TEST_ASSERT_FALSE(f.room(1)["seats"][1]["online"].as<bool>());
  TEST_ASSERT_EQUAL(v, f.version(1));  // presence does not invalidate taps
  f.join(7, BOB, "Bob");
  TEST_ASSERT_TRUE(f.room(1)["seats"][1]["online"].as<bool>());
  TEST_ASSERT_EQUAL(1, f.room(7)["you"].as<int>());
  f.move(7, 0);
  TEST_ASSERT_EQUAL(1, f.room(1)["view"]["cells"][0].as<int>());
}

// A phone often reconnects before the server notices the old socket died.
void test_overlapping_connections_stay_online() {
  Fixture f;
  f.startGame();
  f.join(7, BOB, "Bob");
  f.hub->disconnected(2);
  TEST_ASSERT_TRUE(f.room(1)["seats"][1]["online"].as<bool>());
}

void test_power_loss_before_every_move() {
  Fixture f;
  f.startGame();
  const int moves[] = {0, 3, 1, 4, 2};
  uint32_t v = f.version(1);
  for (int i = 0; i < 5; i++) {
    f.restart();
    f.join(1, ANN, "Ann");
    f.join(2, BOB, "Bob");
    TEST_ASSERT_EQUAL(v, f.version(1));
    TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());
    f.move(1 + i % 2, moves[i]);
    TEST_ASSERT_EQUAL(++v, f.version(1));
  }
  f.restart();
  f.join(1, ANN, "Ann");
  TEST_ASSERT_EQUAL_STRING("over", f.state(1).c_str());
  TEST_ASSERT_EQUAL(0, f.room(1)["view"]["winner"].as<int>());
}

void test_freed_seat_keeps_the_game() {
  Fixture f;
  f.startGame();
  f.move(1, 4);
  f.hub->disconnected(2);
  f.join(3, CAT, "Cat");
  f.versioned(3, "\"t\":\"free\",\"seat\":1", f.version(3) - 1);
  TEST_ASSERT_EQUAL_STRING("stale", f.error(3).c_str());
  f.versioned(3, "\"t\":\"free\",\"seat\":1", f.version(3));
  TEST_ASSERT_EQUAL_STRING("paused", f.state(1).c_str());
  f.sit(3, 1);
  TEST_ASSERT_EQUAL_STRING("playing", f.state(3).c_str());
  TEST_ASSERT_EQUAL(0, f.room(3)["view"]["cells"][4].as<int>());
  TEST_ASSERT_EQUAL(8, f.room(3)["legal"].size());
}

void test_everyone_leaving_clears_the_table() {
  Fixture f;
  f.startGame();
  f.move(1, 4);
  f.say(1, "{\"t\":\"leave\"}");
  TEST_ASSERT_EQUAL_STRING("paused", f.state(2).c_str());
  f.say(2, "{\"t\":\"leave\"}");
  TEST_ASSERT_EQUAL_STRING("waiting", f.state(2).c_str());
  f.sit(1, 1);
  f.sit(1, 0);
  TEST_ASSERT_EQUAL_STRING("already_seated", f.error(1).c_str());
}

void test_damaged_save_is_set_aside() {
  for (const char* data : {"", "{", "[]", "{\"format\":1}", "{\"format\":99}"}) {
    Fixture f;
    f.host.files["room_tictactoe"] = data;
    f.restart();
    f.startGame();
    TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());
    TEST_ASSERT_EQUAL(1, f.host.logs.size());
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["room_tictactoe_bad"].c_str());
  }
}

void test_failed_save_does_not_stop_play() {
  Fixture f;
  f.startGame();
  f.host.failSaves = true;
  f.move(1, 4);
  TEST_ASSERT_EQUAL(0, f.room(2)["view"]["cells"][4].as<int>());
  TEST_ASSERT_EQUAL(1, f.host.logs.size());
}

void test_welcome_says_which_web_files_there_are() {
  Fixture f;
  f.join(1, ANN, "Ann");
  TEST_ASSERT_TRUE(f.host.last(1, "welcome")["web"].isNull());
  f.host.web = "a1";
  f.join(2, BOB, "Bob");
  TEST_ASSERT_EQUAL_STRING("a1", f.host.last(2, "welcome")["web"]);
}

void test_bad_messages() {
  Fixture f;
  f.hub->connected(1);
  for (const std::string& text :
       {std::string(""), std::string("{"), std::string("[]"), std::string("7"),
        std::string("{\"t\":5}"), std::string(20000, ' ') + "{\"t\":\"ping\"}"}) {
    f.host.sent.clear();
    f.say(1, text);
    TEST_ASSERT_EQUAL_STRING("bad_message", f.error(1).c_str());
  }
  f.sit(1, 0);
  TEST_ASSERT_EQUAL_STRING("need_hello", f.error(1).c_str());
  f.say(1, "{\"t\":\"hello\",\"token\":\"short\",\"name\":\"Ann\"}");
  TEST_ASSERT_EQUAL_STRING("bad_hello", f.error(1).c_str());
  f.host.sent.clear();
  f.say(1, "{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"  \"}");
  TEST_ASSERT_EQUAL_STRING("bad_hello", f.error(1).c_str());
  f.say(1, "{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Ann\"}");
  f.sit(1, 0);
  TEST_ASSERT_EQUAL_STRING("no_room", f.error(1).c_str());
  f.say(1, "{\"t\":\"open\",\"game\":\"chess\"}");
  TEST_ASSERT_EQUAL_STRING("no_such_game", f.error(1).c_str());
  f.say(1, "{\"t\":\"ping\"}");
  TEST_ASSERT_FALSE(f.host.last(1, "pong").isNull());
  f.say(99, "{\"t\":\"ping\"}");  // unknown client: ignored
  TEST_ASSERT_EQUAL(0, f.host.sent[99].size());
}

void test_names() {
  TEST_ASSERT_EQUAL_STRING("Ann B", cleanName("  Ann\n B  ").c_str());
  TEST_ASSERT_EQUAL_STRING("1234567890123456", cleanName("12345678901234567").c_str());
  std::string accents;
  for (int i = 0; i < 20; i++) accents += "\xc3\xa9";
  TEST_ASSERT_EQUAL(32, cleanName(accents).size());  // 16 whole characters

  Fixture f;
  f.startGame();
  f.join(7, BOB, "Robert");
  TEST_ASSERT_EQUAL_STRING("Robert", f.room(1)["seats"][1]["name"]);
}

void test_names_are_valid_utf8() {
  // A phone can cut an emoji in half. Passing that on would break the socket.
  TEST_ASSERT_EQUAL_STRING("AB", cleanName("A\xed\xa0\xbd" "B").c_str());
  TEST_ASSERT_EQUAL_STRING("AB", cleanName("A\xff\xc0\x80" "B\xf0\x9f").c_str());
  TEST_ASSERT_EQUAL_STRING("\xf0\x9f\x8f\x95", cleanName("\xf0\x9f\x8f\x95").c_str());
}

void test_hub_lists_games_and_people() {
  Fixture f;
  f.hub->connected(1, "192.168.4.2");
  f.say(1, "{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Ann\"}");
  f.hub->connected(5);  // has not said hello: not listed and told nothing
  f.join(2, BOB, "Bob");
  f.join(3, BOB, "Bob");
  JsonDocument hub = f.host.last(1, "hub");
  TEST_ASSERT_EQUAL(2, hub["people"].size());
  TEST_ASSERT_EQUAL_STRING("192.168.4.2", hub["people"][0]["address"]);
  TEST_ASSERT_TRUE(hub["people"][0]["you"].as<bool>());
  TEST_ASSERT_FALSE(hub["people"][1]["you"].as<bool>());
  TEST_ASSERT_EQUAL(0, f.host.sent[5].size());

  f.sit(2, 0);
  f.say(1, "{\"t\":\"sit\",\"seat\":1,\"game\":\"tictactoe\"}");  // without opening it
  hub = f.host.last(2, "hub");
  TEST_ASSERT_TRUE(hub["games"][kTicTacToe]["yourTurn"].as<bool>());
  hub = f.host.last(1, "hub");
  TEST_ASSERT_EQUAL_STRING("playing", hub["games"][kTicTacToe]["state"]);
  TEST_ASSERT_FALSE(hub["games"][kTicTacToe]["yourTurn"].as<bool>());

  f.hub->disconnected(2);
  f.hub->disconnected(3);
  hub = f.host.last(1, "hub");
  TEST_ASSERT_EQUAL(1, hub["people"].size());
  TEST_ASSERT_FALSE(hub["games"][kTicTacToe]["seats"][0]["online"].as<bool>());

  f.say(1, "{\"t\":\"leave\",\"game\":\"chess\"}");
  TEST_ASSERT_EQUAL_STRING("no_such_game", f.error(1).c_str());
}

void test_rename_while_connected() {
  Fixture f;
  f.startGame();
  f.say(1, "{\"t\":\"hello\",\"token\":\"" + ANN + "\",\"name\":\"Annie\"}");
  TEST_ASSERT_EQUAL_STRING("Annie", f.room(2)["seats"][0]["name"]);
  JsonDocument hub = f.host.last(2, "hub");
  TEST_ASSERT_EQUAL_STRING("Annie", hub["people"][0]["name"]);
}

void test_settings() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.join(2, BOB, "Bob");
  TEST_ASSERT_FALSE(f.host.led);
  TEST_ASSERT_TRUE(f.host.tx == TxPower::High);
  f.say(1, "{\"t\":\"set\",\"led\":true,\"tx\":\"low\"}");
  TEST_ASSERT_TRUE(f.host.led);
  TEST_ASSERT_TRUE(f.host.tx == TxPower::Low);
  JsonDocument hub = f.host.last(2, "hub");
  TEST_ASSERT_EQUAL_STRING("low", hub["settings"]["tx"]);

  f.say(1, "{\"t\":\"set\",\"led\":false,\"tx\":\"max\"}");
  TEST_ASSERT_EQUAL_STRING("bad_message", f.error(1).c_str());
  TEST_ASSERT_TRUE(f.host.led);

  f.restart();
  TEST_ASSERT_FALSE(f.host.led);  // always off after a restart
  TEST_ASSERT_TRUE(f.host.tx == TxPower::Low);
}

void test_save_status() {
  Fixture f;
  f.join(1, ANN, "Ann");
  auto saved = [&] { return f.host.last(1, "hub")["saved"].as<bool>(); };
  TEST_ASSERT_TRUE(saved());
  f.host.failSaves = true;
  f.say(1, "{\"t\":\"add\",\"text\":\"hi\"}");
  TEST_ASSERT_FALSE(saved());
  f.host.failSaves = false;
  f.say(1, "{\"t\":\"add\",\"text\":\"hi\"}");
  TEST_ASSERT_TRUE(saved());
}

void test_closing_a_game_empties_the_table() {
  Fixture f;
  f.startGame();
  f.move(1, 4);
  f.join(3, CAT, "Cat");  // not seated, but may close it
  uint32_t v = f.version(3);
  f.versioned(3, "\"t\":\"close\"", v - 1);
  TEST_ASSERT_EQUAL_STRING("stale", f.error(3).c_str());
  TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());

  f.versioned(3, "\"t\":\"close\",\"game\":\"tictactoe\"", v);
  for (uint32_t client : {1, 2, 3}) {
    JsonDocument room = f.room(client);
    TEST_ASSERT_EQUAL_STRING("waiting", room["state"]);
    TEST_ASSERT_TRUE(room["you"].isNull());
    TEST_ASSERT_TRUE(room["view"].isNull());
    TEST_ASSERT_TRUE(room["seats"][0].isNull());
    TEST_ASSERT_TRUE(room["seats"][1].isNull());
  }
  JsonDocument hub = f.host.last(1, "hub");
  TEST_ASSERT_TRUE(hub["games"][kTicTacToe]["you"].isNull());

  f.versioned(3, "\"t\":\"close\"", f.version(3));  // nothing left to close
  TEST_ASSERT_EQUAL_STRING("not_seated", f.error(3).c_str());

  f.restart();
  f.startGame();  // still closed after a restart, so this is a new game
  TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());
  TEST_ASSERT_EQUAL(-1, f.room(1)["view"]["cells"][4].as<int>());
}

// Freeing the last person's seat leaves the bots playing on by themselves.
void test_closing_a_game_removes_bots() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.sit(1, 0);
  f.say(1, "{\"t\":\"bot\",\"seat\":1}");
  TEST_ASSERT_EQUAL_STRING("playing", f.state(1).c_str());
  f.versioned(1, "\"t\":\"free\",\"seat\":0", f.version(1));
  TEST_ASSERT_TRUE(f.room(1)["seats"][1]["bot"].as<bool>());
  f.versioned(1, "\"t\":\"close\"", f.version(1));
  TEST_ASSERT_EQUAL_STRING("waiting", f.state(1).c_str());
  TEST_ASSERT_TRUE(f.room(1)["seats"][1].isNull());
}

void test_board_status() {
  Fixture f;
  f.hub->connected(1);
  f.say(1, "{\"t\":\"status\"}");
  TEST_ASSERT_EQUAL_STRING("need_hello", f.error(1).c_str());
  f.join(1, ANN, "Ann");
  f.join(2, BOB, "Bob");
  f.host.now = 61500;
  f.host.board.name = "Test board";
  f.say(1, "{\"t\":\"status\"}");
  JsonDocument status = f.host.last(1, "status");
  TEST_ASSERT_EQUAL_STRING("Test board", status["board"]);
  TEST_ASSERT_EQUAL(61, status["uptime"].as<int>());
  for (const char* key : {"lastRestart", "ram", "psram", "storage", "chipCelsius"}) {
    TEST_ASSERT_TRUE(status[key].isNull());  // unknown, so not claimed to be 0
  }
  TEST_ASSERT_TRUE(f.host.last(2, "status").isNull());  // only who asked

  f.host.board.ram = {100, 400};
  f.host.board.chipCelsius = 0;
  f.host.board.lastRestart = "Power on";
  f.say(1, "{\"t\":\"status\"}");
  status = f.host.last(1, "status");
  TEST_ASSERT_EQUAL(100, status["ram"]["used"].as<int>());
  TEST_ASSERT_EQUAL(400, status["ram"]["total"].as<int>());
  TEST_ASSERT_TRUE(status["chipCelsius"].is<int>());
  TEST_ASSERT_EQUAL_STRING("Power on", status["lastRestart"]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_game_starts_when_both_sit);
  RUN_TEST(test_full_game_then_again_alternates_starter);
  RUN_TEST(test_duplicate_and_stale_taps_rejected);
  RUN_TEST(test_spectator_watches_but_cannot_act);
  RUN_TEST(test_tokens_are_never_sent);
  RUN_TEST(test_reconnect_mid_game);
  RUN_TEST(test_overlapping_connections_stay_online);
  RUN_TEST(test_power_loss_before_every_move);
  RUN_TEST(test_freed_seat_keeps_the_game);
  RUN_TEST(test_everyone_leaving_clears_the_table);
  RUN_TEST(test_damaged_save_is_set_aside);
  RUN_TEST(test_failed_save_does_not_stop_play);
  RUN_TEST(test_welcome_says_which_web_files_there_are);
  RUN_TEST(test_bad_messages);
  RUN_TEST(test_names);
  RUN_TEST(test_names_are_valid_utf8);
  RUN_TEST(test_hub_lists_games_and_people);
  RUN_TEST(test_rename_while_connected);
  RUN_TEST(test_settings);
  RUN_TEST(test_save_status);
  RUN_TEST(test_closing_a_game_empties_the_table);
  RUN_TEST(test_closing_a_game_removes_bots);
  RUN_TEST(test_board_status);
  return UNITY_END();
}
