#include <unity.h>

#include <algorithm>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "../support/bots.h"
#include "../support/fake_host.h"
#include "games/cribbage.h"
#include "hub.h"

using Strings = std::vector<std::string>;

static std::mt19937 rng(121);
static GameContext ctx{[](void*) -> uint32_t { return rng(); }, nullptr, 0};

void setUp() { rng.seed(121); }
void tearDown() {}

// --- Helpers ---

static Strings words(const std::string& text) {
  std::istringstream in(text);
  Strings list;
  for (std::string word; in >> word;) list.push_back(word);
  return list;
}

static std::vector<cards::Card> cardList(const std::string& text) {
  std::vector<cards::Card> list;
  for (const auto& code : words(text)) {
    list.push_back(cards::parseCard(code));
    TEST_ASSERT_TRUE_MESSAGE(list.back() != cards::kNoCard, code.c_str());
  }
  return list;
}

static std::string text(JsonVariantConst value) {
  std::string out;
  serializeJson(value, out);
  return out;
}

static bool act(Game& game, int seat, const std::string& json) {
  JsonDocument doc;
  deserializeJson(doc, json);
  return game.apply(seat, doc.as<JsonVariantConst>(), ctx);
}

static bool play(Game& game, int seat, const std::string& move) { return act(game, seat, "\"" + move + "\""); }

static JsonDocument legal(const Game& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  return doc;
}

static JsonDocument view(const Game& game, int viewer = kSpectator) {
  JsonDocument doc;
  game.view(viewer, doc.to<JsonObject>());
  return doc;
}

static JsonDocument saved(const Game& game) {
  JsonDocument doc;
  game.save(doc.to<JsonObject>());
  return doc;
}

static bool restore(Game& game, const JsonDocument& doc) { return game.restore(doc.as<JsonObjectConst>()); }

static void checkScores(int first, int second, const Game& game) {
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(first, seen["scores"][0].as<int>());
  TEST_ASSERT_EQUAL(second, seen["scores"][1].as<int>());
}

// A hand to start a test from. Each player is dealt the four cards given and
// the two they throw. Seat 1 deals unless told otherwise, so seat 0 leads.
struct Setup {
  Strings hands;   // four cards each
  Strings throws;  // two cards each
  std::string starter;
  int first = 0, second = 0;  // scores
  int dealer = 1;

  JsonDocument json(bool thrown = true) const {
    Strings six[2] = {words(hands[0] + " " + throws[0]), words(hands[1] + " " + throws[1])};
    Strings deck;
    for (int i = 0; i < 12; i++) deck.push_back(six[(dealer + 1 + i) % 2][i / 2]);
    deck.push_back(starter);
    for (cards::Card c = 0; c < 52; c++) {
      if (std::find(deck.begin(), deck.end(), cards::cardCode(c)) == deck.end()) deck.push_back(cards::cardCode(c));
    }
    JsonDocument doc;
    doc["dealer"] = dealer;
    doc["scores"].add(first);
    doc["scores"].add(second);
    doc["back"].add(first ? first - 1 : 0);
    doc["back"].add(second ? second - 1 : 0);
    for (const auto& code : deck) doc["deck"].add(code);
    for (const auto& two : throws) {
      JsonArray list = doc["thrown"].add<JsonArray>();
      if (thrown) {
        for (const auto& code : words(two)) list.add(code);
      }
    }
    doc["played"].to<JsonArray>();
    return doc;
  }
  void load(Game& game, bool thrown = true) const { TEST_ASSERT_TRUE(restore(game, json(thrown))); }
};

// Plays cards for whoever's turn it is.
static void playAll(Game& game, const std::string& codes) {
  for (const auto& code : words(codes)) {
    JsonDocument seen = view(game);
    TEST_ASSERT_TRUE_MESSAGE(seen["turn"].is<int>(), code.c_str());
    TEST_ASSERT_TRUE_MESSAGE(play(game, seen["turn"], code), code.c_str());
  }
}

// --- Counting ---

static void checkHand(const char* four, const char* starter, bool isCrib, int fifteens, int pairs, int runs, int flush,
                      int nobs) {
  crib::Count count = crib::countHand(cardList(four), cardList(starter)[0], isCrib);
  std::string message = std::string(four) + " + " + starter;
  TEST_ASSERT_EQUAL_MESSAGE(fifteens, count.fifteens, message.c_str());
  TEST_ASSERT_EQUAL_MESSAGE(pairs, count.pairs, message.c_str());
  TEST_ASSERT_EQUAL_MESSAGE(runs, count.runs, message.c_str());
  TEST_ASSERT_EQUAL_MESSAGE(flush, count.flush, message.c_str());
  TEST_ASSERT_EQUAL_MESSAGE(nobs, count.nobs, message.c_str());
  TEST_ASSERT_EQUAL_MESSAGE(fifteens + pairs + runs + flush + nobs, count.total(), message.c_str());
}

void test_hand_counts() {
  checkHand("5S 5C 5D JH", "5H", false, 16, 12, 0, 0, 1);  // 29, the best there is
  checkHand("5S 5C 5D 5H", "JH", false, 16, 12, 0, 0, 0);  // 28: the jack is the starter
  checkHand("4S 5C 5D 6H", "4H", false, 8, 4, 12, 0, 0);   // double double run
  checkHand("7S 8C 8D 9H", "7H", false, 8, 4, 12, 0, 0);
  checkHand("3S 3C 3D 4H", "5H", false, 6, 6, 9, 0, 0);    // triple run, and 3+3+4+5 three ways
  checkHand("AS 2C 3D 4H", "4S", false, 0, 2, 8, 0, 0);    // double run of four
  checkHand("AS 2C 3D 4H", "5S", false, 2, 0, 5, 0, 0);
  checkHand("QS KC AD 2H", "6S", false, 0, 0, 0, 0, 0);    // no runs round the corner
  checkHand("2S 4C 6D 8H", "KS", false, 0, 0, 0, 0, 0);
  checkHand("10S JC QD KH", "5S", false, 8, 0, 4, 0, 0);
}

void test_flush_and_nobs() {
  checkHand("2S 4S 6S 8S", "KH", false, 0, 0, 0, 4, 0);
  checkHand("2S 4S 6S 8S", "KS", false, 0, 0, 0, 5, 0);
  checkHand("2S 4S 6S 8S", "KH", true, 0, 0, 0, 0, 0);  // a crib needs all five
  checkHand("2S 4S 6S 8S", "KS", true, 0, 0, 0, 5, 0);
  checkHand("2S 4S 6S 8H", "KS", false, 0, 0, 0, 0, 0);  // the starter can't stand in
  checkHand("JS 2C 4D 8H", "6S", false, 0, 0, 0, 0, 1);
  checkHand("JS 2C 4D 8H", "6S", true, 0, 0, 0, 0, 1);
  checkHand("JS 2C 4D 8H", "6D", false, 0, 0, 0, 0, 0);
}

static void checkPeg(const char* pile, int fifteen, int thirtyOne, int pairs, int run) {
  crib::Peg peg = crib::pegPoints(cardList(pile));
  TEST_ASSERT_EQUAL_MESSAGE(fifteen, peg.fifteen, pile);
  TEST_ASSERT_EQUAL_MESSAGE(thirtyOne, peg.thirtyOne, pile);
  TEST_ASSERT_EQUAL_MESSAGE(pairs, peg.pairs, pile);
  TEST_ASSERT_EQUAL_MESSAGE(run, peg.run, pile);
}

void test_pegging_points() {
  checkPeg("7S", 0, 0, 0, 0);
  checkPeg("7S 8C", 2, 0, 0, 0);
  checkPeg("7S 7C", 0, 0, 2, 0);
  checkPeg("7S 7C 7D", 0, 0, 6, 0);
  checkPeg("7S 7C 7D 7H", 0, 0, 12, 0);
  checkPeg("7S 7C 8D 7H", 0, 0, 0, 0);   // broken up
  checkPeg("JS QC", 0, 0, 0, 0);         // tens, but not a pair
  checkPeg("4S 6C 5D", 2, 0, 0, 3);      // in any order
  checkPeg("4S 6C 5D 3H", 0, 0, 0, 4);
  checkPeg("2S 5C 3D 4H", 0, 0, 0, 4);   // only the last card completes it
  checkPeg("KS 4C 6D 5H", 0, 0, 0, 3);
  checkPeg("4S 5C 6D 6H", 0, 0, 2, 0);   // a pair breaks the run
  checkPeg("4S 5C 6D 6H 5S 4D", 0, 0, 0, 3);
  checkPeg("KS QC JD AH", 0, 2, 0, 0);
}

// --- A hand ---

void test_deal() {
  Cribbage game;
  game.start(2, 0, ctx);
  JsonDocument seen = view(game, 0);
  TEST_ASSERT_EQUAL_STRING("discard", seen["phase"]);
  TEST_ASSERT_EQUAL(1, seen["dealer"].as<int>());  // so seat 0 plays first
  TEST_ASSERT_TRUE(seen["turn"].isNull());
  TEST_ASSERT_TRUE(seen["starter"].isNull());
  TEST_ASSERT_EQUAL(6, seen["hand"].size());
  TEST_ASSERT_EQUAL(6, seen["counts"][1].as<int>());
  for (int seat : {0, 1}) TEST_ASSERT_EQUAL(15, legal(game, seat).size());
  TEST_ASSERT_EQUAL(0, legal(game, kSpectator).size());
  TEST_ASSERT_FALSE(view(game)["hand"].is<JsonArrayConst>());
}

void test_both_throw_in_either_order() {
  Setup setup{{"2S 3C 4D 5H", "7S 8C 9D 10H"}, {"KS KC", "QS QC"}, "AS"};
  for (int first : {0, 1}) {
    Cribbage game;
    setup.load(game, false);
    TEST_ASSERT_TRUE(act(game, first, "{\"crib\":48}"));
    TEST_ASSERT_EQUAL(0, legal(game, first).size());
    TEST_ASSERT_FALSE(act(game, first, "{\"crib\":3}"));  // no second thoughts
    JsonDocument seen = view(game, first), other = view(game, 1 - first);
    TEST_ASSERT_EQUAL_STRING("discard", seen["phase"]);
    TEST_ASSERT_TRUE(seen["starter"].isNull());
    TEST_ASSERT_EQUAL(2, seen["thrown"].size());
    TEST_ASSERT_EQUAL(0, other["thrown"].size());
    TEST_ASSERT_TRUE(other["ready"][first].as<bool>());
    TEST_ASSERT_TRUE(act(game, 1 - first, "{\"crib\":48}"));
    seen = view(game, 0);
    TEST_ASSERT_EQUAL_STRING("play", seen["phase"]);
    TEST_ASSERT_EQUAL_STRING("AS", seen["starter"]);
    TEST_ASSERT_EQUAL_STRING("[\"2S\",\"3C\",\"4D\",\"5H\"]", text(seen["hand"]).c_str());
    TEST_ASSERT_EQUAL(0, seen["turn"].as<int>());
    TEST_ASSERT_EQUAL(4, legal(game, 0).size());
    TEST_ASSERT_EQUAL(0, legal(game, 1).size());
  }
}

void test_his_heels() {
  Cribbage game;
  Setup{{"2S 3C 4D 5H", "7S 8C 9D 10H"}, {"KS KC", "QS QC"}, "JS"}.load(game);
  checkScores(0, 2, game);
  Cribbage last;  // which can win the match
  Setup{{"2S 3C 4D 5H", "7S 8C 9D 10H"}, {"KS KC", "QS QC"}, "JS", 120, 119}.load(last);
  TEST_ASSERT_TRUE(last.over());
  TEST_ASSERT_EQUAL(1, view(last)["winner"].as<int>());
  TEST_ASSERT_TRUE(view(last)["turn"].isNull());
  TEST_ASSERT_EQUAL(0, legal(last, 0).size());
  TEST_ASSERT_FALSE(play(last, 0, "2S"));
}

void test_go() {
  Cribbage game;
  Setup{{"KS QC 2D 3H", "KH QS JD 9C"}, {"6S 8C", "6D 8S"}, "4H"}.load(game);
  playAll(game, "KS KH QC");  // 30, and nobody holds an ace
  checkScores(1, 2, game);    // a pair for seat 1, then a go for seat 0
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["played"][2]["last"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["count"].as<int>());
  TEST_ASSERT_EQUAL(3, seen["pile"].as<int>());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());  // the other player leads
  playAll(game, "QS 2D JD 3H");  // 25, and seat 1's nine won't fit
  // Seat 0 has no cards left either, so that was a go, and seat 1 leads alone.
  checkScores(2, 2, game);
  TEST_ASSERT_EQUAL(1, view(game)["turn"].as<int>());
  playAll(game, "9C");
  TEST_ASSERT_EQUAL_STRING("scored", view(game)["phase"]);
  TEST_ASSERT_EQUAL(1, view(game)["played"][7]["last"].as<int>());
}

void test_playing_on_after_a_go() {
  Cribbage game;
  Setup{{"KS AC 2D 9H", "KH QS JD 8C"}, {"6S 6C", "6D 7S"}, "4H"}.load(game);
  playAll(game, "9H KH");  // 19
  TEST_ASSERT_FALSE(play(game, 1, "QS"));
  playAll(game, "2D 8C");  // 29: seat 0 has an ace, seat 1 nothing
  TEST_ASSERT_EQUAL(0, view(game)["turn"].as<int>());
  JsonDocument moves = legal(game, 0);
  TEST_ASSERT_EQUAL_STRING("[\"AC\"]", text(moves).c_str());  // the king is too big
  TEST_ASSERT_FALSE(play(game, 0, "KS"));
  playAll(game, "AC");
  checkScores(1, 0, game);

  // The same player goes on while the other can't.
  Cribbage twice;
  Setup{{"KS AC AD 9H", "KH QS JD 10C"}, {"6S 6C", "6D 7S"}, "4H"}.load(twice);
  playAll(twice, "9H KH KS");  // 29, a pair of kings
  checkScores(2, 0, twice);
  TEST_ASSERT_EQUAL(0, view(twice)["turn"].as<int>());
  playAll(twice, "AC AD");  // 31 and a pair, and no extra point for the go
  checkScores(6, 0, twice);
  TEST_ASSERT_EQUAL(1, view(twice)["turn"].as<int>());
}

void test_hands_are_counted_in_order() {
  Setup setup{{"4S 5C 6D KH", "7S 8C 9D 2H"}, {"5S 5D", "10S JC"}, "5H"};
  Cribbage game;
  setup.load(game);
  while (view(game)["phase"] == "play") TEST_ASSERT_TRUE(randomMove(game, 0, ctx) || randomMove(game, 1, ctx));
  JsonDocument seen = view(game);
  JsonArrayConst counted = seen["counted"];
  TEST_ASSERT_EQUAL(3, counted.size());
  // 4 5 5 6 K: two fifteens of 4-5-6 and two of K-5, a pair, a double run.
  TEST_ASSERT_EQUAL(0, counted[0]["seat"].as<int>());
  TEST_ASSERT_EQUAL(8 + 2 + 6, counted[0]["total"].as<int>());
  // 2 5 7 8 9: 7+8, 2+5+8, and a run.
  TEST_ASSERT_EQUAL(1, counted[1]["seat"].as<int>());
  TEST_ASSERT_FALSE(counted[1]["crib"].as<bool>());
  TEST_ASSERT_EQUAL(4 + 3, counted[1]["total"].as<int>());
  // The dealer's crib. 5 5 5 10 J: six of ten and five, one of three fives.
  TEST_ASSERT_TRUE(counted[2]["crib"].as<bool>());
  TEST_ASSERT_EQUAL(1, counted[2]["seat"].as<int>());
  TEST_ASSERT_EQUAL_STRING("[\"5S\",\"5D\",\"10S\",\"JC\"]", text(counted[2]["cards"]).c_str());
  TEST_ASSERT_EQUAL(14 + 6, counted[2]["total"].as<int>());

  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
  TEST_ASSERT_FALSE(play(game, 1, "deal"));
  int first = seen["scores"][0], second = seen["scores"][1];
  TEST_ASSERT_TRUE(play(game, 0, "deal"));
  checkScores(first, second, game);
  seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["dealer"].as<int>());
  TEST_ASSERT_EQUAL_STRING("discard", seen["phase"]);
  TEST_ASSERT_EQUAL(0, seen["counted"].size());
}

void test_first_to_121_wins() {
  // Both hands would do it, but the dealer counts second.
  Setup both{{"4S 5C 6D KH", "7S 8C 9D 2H"}, {"5S 5D", "10S JC"}, "5H", 107, 100};
  Cribbage game;
  both.load(game);
  while (!game.over() && view(game)["phase"] == "play") {
    TEST_ASSERT_TRUE(randomMove(game, 0, ctx) || randomMove(game, 1, ctx));
  }
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["winner"].as<int>());
  TEST_ASSERT_EQUAL(121, seen["scores"][0].as<int>());  // and not one hole more
  TEST_ASSERT_EQUAL(1, seen["counted"].size());
  TEST_ASSERT_EQUAL(0, legal(game, 0).size());
  TEST_ASSERT_FALSE(play(game, 0, "deal"));

  // Points in the play come first of all.
  Cribbage early;
  Setup{{"4S 5C 6D KH", "7S 8C 9D 2H"}, {"5S 5D", "10S JC"}, "3H", 120, 119}.load(early);
  playAll(early, "4S 7S");
  TEST_ASSERT_FALSE(early.over());
  playAll(early, "KH");
  TEST_ASSERT_FALSE(early.over());
  playAll(early, "8C");  // 29, and seat 0 can't play; nor can seat 1 but for the 2
  TEST_ASSERT_FALSE(early.over());
  playAll(early, "2H");  // 31
  TEST_ASSERT_TRUE(early.over());
  TEST_ASSERT_EQUAL(1, view(early)["winner"].as<int>());
  TEST_ASSERT_EQUAL(0, view(early)["counted"].size());
  TEST_ASSERT_EQUAL(119, view(early)["back"][1].as<int>());
}

// --- Bad data ---

void test_rejects_bad_moves() {
  Setup setup{{"2S 3C 4D 5H", "7S 8C 9D 10H"}, {"KS KC", "QS QC"}, "AS"};
  Cribbage game;
  auto refuse = [&](int seat, const char* move) {
    std::string before = text(saved(game));
    TEST_ASSERT_FALSE_MESSAGE(act(game, seat, move), move);
    TEST_ASSERT_EQUAL_STRING(before.c_str(), text(saved(game)).c_str());
  };
  setup.load(game, false);
  for (const char* move : {"null", "3", "\"deal\"", "\"2S\"", "\"\"", "[]", "{}", "{\"crib\":0}", "{\"crib\":1}",
                           "{\"crib\":7}", "{\"crib\":65}", "{\"crib\":-1}", "{\"crib\":\"3\"}", "{\"crib\":3,\"x\":1}"}) {
    for (int seat : {0, 1, 2, kSpectator}) refuse(seat, move);
  }
  refuse(2, "{\"crib\":3}");
  setup.load(game);
  for (const char* move : {"null", "2", "\"deal\"", "\"7S\"", "\"KS\"", "\"1S\"", "\"2s\"", "{\"crib\":3}"}) refuse(0, move);
  refuse(1, "\"7S\"");  // not their turn
  playAll(game, "2S");
  refuse(1, "\"2S\"");
  refuse(0, "\"3C\"");
}

void test_restore_rejects_nonsense() {
  Setup setup{{"2S 3C 4D 5H", "7S 8C 9D 10H"}, {"KS KC", "QS QC"}, "AS", 10, 20};
  auto refused = [&](auto change) {
    JsonDocument doc = setup.json();
    change(doc);
    Cribbage game;
    game.start(2, 0, ctx);
    std::string before = text(saved(game));
    TEST_ASSERT_FALSE_MESSAGE(restore(game, doc), text(doc).c_str());
    TEST_ASSERT_EQUAL_STRING(before.c_str(), text(saved(game)).c_str());
  };
  Cribbage fine;
  setup.load(fine);
  refused([](JsonDocument& doc) { doc.clear(); });
  for (const char* key : {"dealer", "scores", "back", "deck", "thrown", "played"}) {
    refused([key](JsonDocument& doc) { doc.remove(key); });
    refused([key](JsonDocument& doc) { doc[key] = "x"; });
  }
  refused([](JsonDocument& doc) { doc["dealer"] = 2; });
  refused([](JsonDocument& doc) { doc["scores"][0] = 121; });
  refused([](JsonDocument& doc) { doc["scores"][0] = -1; });
  refused([](JsonDocument& doc) { doc["back"][0] = 10; });
  refused([](JsonDocument& doc) { doc["scores"].add(0); });
  refused([](JsonDocument& doc) { doc["deck"][51] = "2S"; });
  refused([](JsonDocument& doc) { doc["deck"].remove(51); });
  refused([](JsonDocument& doc) { doc["deck"][0] = "1S"; });
  refused([](JsonDocument& doc) { doc["thrown"][0][0] = "7S"; });  // the other player's
  refused([](JsonDocument& doc) { doc["thrown"][0][1] = "KS"; });
  refused([](JsonDocument& doc) { doc["thrown"][0].remove(1); });
  refused([](JsonDocument& doc) { doc["played"].add("7S"); });  // seat 0 leads
  refused([](JsonDocument& doc) {
    doc["thrown"][1].to<JsonArray>();
    doc["played"].add("2S");
  });
}

// --- Whole matches ---

void test_random_matches() {
  int gos = 0, thirtyOnes = 0, heels = 0, inPlay = 0;
  for (int round = 0; round < 2000; round++) {
    Cribbage game;
    game.start(2, round & 1, ctx);
    int last[2] = {}, steps = 0;
    while (!game.over()) {
      TEST_ASSERT_TRUE(++steps < 1000);
      JsonDocument state = saved(game);
      Cribbage copy;
      TEST_ASSERT_TRUE(restore(copy, state));
      int viewer = steps % 3 - 1;  // each of the three in turn
      JsonDocument seen = view(game, viewer);
      TEST_ASSERT_TRUE(text(seen) == text(view(copy, viewer)));
      game = copy;
      bool can[2] = {legal(game, 0).size() > 0, legal(game, 1).size() > 0};
      TEST_ASSERT_TRUE(can[0] || can[1]);
      if (seen["phase"] != "discard") TEST_ASSERT_TRUE(can[0] != can[1]);
      TEST_ASSERT_TRUE(seen["count"].as<int>() < 31);
      int seat = can[0] && (!can[1] || ctx.next() % 2) ? 0 : 1;
      TEST_ASSERT_TRUE(randomMove(game, seat, ctx));
      JsonDocument after = view(game);
      for (int i : {0, 1}) {
        TEST_ASSERT_TRUE(after["scores"][i].as<int>() >= last[i]);
        last[i] = after["scores"][i];
      }
      JsonArrayConst played = after["played"];
      if (seen["phase"] == "discard" && after["phase"] == "play") heels += after["starter"].as<std::string>()[0] == 'J';
      if (seen["phase"] == "play") {
        JsonObjectConst card = played[played.size() - 1];
        TEST_ASSERT_TRUE(card["last"] == 0 || card["thirtyOne"] == 0);
        gos += card["last"].as<int>();
        thirtyOnes += card["thirtyOne"].as<int>() > 0;
      }
    }
    JsonDocument seen = view(game);
    inPlay += seen["phase"] == "play";
    TEST_ASSERT_EQUAL(121, seen["scores"][seen["winner"].as<int>()].as<int>());
    TEST_ASSERT_TRUE(seen["scores"][1 - seen["winner"].as<int>()].as<int>() < 121);
    Cribbage copy;
    TEST_ASSERT_TRUE(restore(copy, saved(game)));
    TEST_ASSERT_TRUE(copy.over());
  }
  TEST_ASSERT_TRUE(gos > 1000);
  TEST_ASSERT_TRUE(thirtyOnes > 1000);
  TEST_ASSERT_TRUE(heels > 500);
  TEST_ASSERT_TRUE(inPlay > 50);
}

// Until the hands are counted, nobody is sent a card that is only in the other
// hand, the crib or the deck.
void test_secrets_stay_secret() {
  FakeHost host;
  Hub hub(host);
  hub.addGame(std::make_unique<Cribbage>());
  const char* names[] = {"ann", "bob", "cat"};
  for (uint32_t id = 1; id <= 3; id++) {
    std::string name = names[id - 1];
    hub.connected(id);
    hub.message(id, "{\"t\":\"hello\",\"token\":\"" + name + "-token-0123456789\",\"name\":\"" + name + "\"}");
    hub.message(id, "{\"t\":\"open\",\"game\":\"cribbage\"}");
  }
  hub.message(1, "{\"t\":\"sit\",\"seat\":0}");
  hub.message(2, "{\"t\":\"sit\",\"seat\":1}");
  int checked = 0;
  for (int step = 0; step < 150; step++) {
    JsonDocument rooms[4];
    for (uint32_t id = 1; id <= 3; id++) rooms[id] = host.last(id, "room");
    if (rooms[1]["state"] == "over") break;
    if (rooms[1]["view"]["phase"] != "scored") {
      JsonDocument file;
      deserializeJson(file, host.files["room_cribbage"]);
      for (uint32_t id = 1; id <= 3; id++) {
        JsonVariantConst seen = rooms[id]["view"];
        std::string known = text(seen["hand"]) + text(seen["thrown"]) + text(seen["played"]) + text(seen["starter"]);
        std::string sent = text(rooms[id]);
        JsonArrayConst deck = file["state"]["deck"], theirs = file["state"]["thrown"][id == 1 ? 1 : 0];
        for (JsonVariantConst code : deck) {
          if (known.find(text(code)) == std::string::npos) TEST_ASSERT_TRUE(sent.find(text(code)) == std::string::npos);
        }
        // What it does know is its own six cards, those played and the starter.
        int own = seen["hand"].size() + seen["thrown"].size();
        TEST_ASSERT_TRUE(own <= 6);
        if (id == 3) TEST_ASSERT_EQUAL(0, own);
        for (JsonVariantConst code : theirs) {
          TEST_ASSERT_TRUE(sent.find(text(code)) == std::string::npos);
        }
        checked++;
      }
    }
    uint32_t id = rooms[1]["legal"].size() ? 1 : 2;
    JsonDocument move;
    move["t"] = "act";
    move["v"] = rooms[id]["v"];
    move["move"] = rooms[id]["legal"][0];
    host.nextRandom = rng();
    host.sent.clear();
    hub.message(id, text(move));
    TEST_ASSERT_TRUE(host.last(id, "error").isNull());
  }
  TEST_ASSERT_TRUE(checked > 100);
}

// --- Bots ---

static std::string botChoice(const Cribbage& game, int seat) {
  JsonDocument options = legal(game, seat), seen = view(game, seat);
  size_t choice = game.bot()(seat, seen.as<JsonObjectConst>(), options.as<JsonArrayConst>(), ctx);
  TEST_ASSERT_TRUE(choice < options.size());
  return text(options[choice]);
}

void test_bot_throws() {
  Cribbage game;
  // Keeps the double run, and throws the king and nine.
  Setup{{"4S 5C 5D 6H", "2S 7C 9D QH"}, {"KS 9C", "8S JC"}, "AS"}.load(game, false);
  TEST_ASSERT_EQUAL_STRING("{\"crib\":48}", botChoice(game, 0).c_str());
  // With nothing better to do, a pair goes into its own crib and not the other.
  Setup own{{"2S 4C 6D QH", "3S 7C 9D KH"}, {"8S 8C", "AS JC"}, "5S"};
  own.dealer = 0;
  own.load(game, false);
  std::string mine = botChoice(game, 0);
  own.dealer = 1;
  own.load(game, false);
  TEST_ASSERT_TRUE(botChoice(game, 0) != "{\"crib\":24}");
  TEST_ASSERT_TRUE(mine != "{\"crib\":3}");
}

void test_bot_pegs() {
  Cribbage game;
  Setup{{"8S KC 2D 3H", "7S 8C 9D QH"}, {"6S 6C", "AS JC"}, "AD"}.load(game);
  playAll(game, "8S");
  TEST_ASSERT_TRUE(botChoice(game, 1) == "\"7S\"" || botChoice(game, 1) == "\"8C\"");  // fifteen or a pair
  // Never leads a five, with so many tens about.
  Setup{{"5S 3C 4D 9H", "7S 8C 9D QH"}, {"6S 6C", "AS JC"}, "AD"}.load(game);
  for (int i = 0; i < 20; i++) TEST_ASSERT_TRUE(botChoice(game, 0) != "\"5S\"");
  // Makes 31.
  Setup{{"KS QC 2D 3H", "JH 10S AD 9C"}, {"6S 8C", "6D 8S"}, "4H"}.load(game);
  playAll(game, "KS JH QC");
  TEST_ASSERT_EQUAL_STRING("\"AD\"", botChoice(game, 1).c_str());
}

void test_bot_matches() {
  int wins = 0, rounds = 200;
  for (int round = 0; round < rounds; round++) {
    Cribbage game;
    game.start(2, round & 1, ctx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, ctx) || botMove(game, 1, ctx));

    game.start(2, round & 1, ctx);
    while (!game.over()) TEST_ASSERT_TRUE(botMove(game, 0, ctx) || randomMove(game, 1, ctx));
    wins += view(game)["winner"] == 0;
  }
  char message[40];
  snprintf(message, sizeof message, "won %d of %d", wins, rounds);
  TEST_ASSERT_TRUE_MESSAGE(wins >= 190, message);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hand_counts);
  RUN_TEST(test_flush_and_nobs);
  RUN_TEST(test_pegging_points);
  RUN_TEST(test_deal);
  RUN_TEST(test_both_throw_in_either_order);
  RUN_TEST(test_his_heels);
  RUN_TEST(test_go);
  RUN_TEST(test_playing_on_after_a_go);
  RUN_TEST(test_hands_are_counted_in_order);
  RUN_TEST(test_first_to_121_wins);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_matches);
  RUN_TEST(test_secrets_stay_secret);
  RUN_TEST(test_bot_throws);
  RUN_TEST(test_bot_pegs);
  RUN_TEST(test_bot_matches);
  return UNITY_END();
}
