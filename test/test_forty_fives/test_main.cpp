#include <unity.h>

#include <algorithm>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../support/bots.h"
#include "../support/fake_host.h"
#include "games/forty_fives.h"
#include "hub.h"

using Strings = std::vector<std::string>;

static std::mt19937 rng(45);
static GameContext ctx{[](void*) -> uint32_t { return rng(); }, nullptr, 0};

void setUp() { rng.seed(45); }
void tearDown() {}

// --- Helpers ---

static Strings words(const std::string& text) {
  std::istringstream in(text);
  Strings list;
  for (std::string word; in >> word;) list.push_back(word);
  return list;
}

static std::string sorted(Strings list) {
  std::sort(list.begin(), list.end());
  std::string out;
  for (const auto& item : list) out += item + " ";
  return out;
}

static ff::Card card(const std::string& code) {
  ff::Card found = ff::parseCard(code);
  TEST_ASSERT_TRUE_MESSAGE(found != ff::kNoCard, code.c_str());
  return found;
}

static void checkPlayable(const char* hand, const char* led, ff::Suit trump, const char* expected) {
  std::vector<ff::Card> cards;
  for (const auto& code : words(hand)) cards.push_back(card(code));
  Strings allowed;
  for (ff::Card c : ff::playable(cards, *led ? card(led) : ff::kNoCard, trump)) {
    allowed.push_back(ff::cardCode(c));
  }
  std::string message = std::string(hand) + ", led " + led;
  TEST_ASSERT_EQUAL_STRING_MESSAGE(sorted(words(expected)).c_str(), sorted(allowed).c_str(),
                                   message.c_str());
}

static bool play(Game& game, int seat, const std::string& move) {
  JsonDocument doc;
  doc.set(move);
  return game.apply(seat, doc.as<JsonVariantConst>(), ctx);
}

static Strings strings(JsonVariantConst list) {
  Strings out;
  for (JsonVariantConst item : list.as<JsonArrayConst>()) out.push_back(item.as<std::string>());
  return out;
}

static Strings legal(const Game& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  return strings(doc.as<JsonVariantConst>());
}

static JsonDocument view(const Game& game, int viewer = kSpectator) {
  JsonDocument doc;
  game.view(viewer, doc.to<JsonObject>());
  return doc;
}

static std::string text(const JsonDocument& doc) {
  std::string out;
  serializeJson(doc, out);
  return out;
}

static JsonDocument saved(const Game& game) {
  JsonDocument doc;
  game.save(doc.to<JsonObject>());
  return doc;
}

// A position to start a test from. Seat 1 deals, so seat 0 leads.
struct Setup {
  std::string hand0, hand1, turnUp;
  int dealer = 1;
  int score0 = 0, score1 = 0;
  bool ready = true;

  JsonDocument json() const {
    JsonDocument doc;
    for (int score : {score0, score1}) doc["scores"].add(score);
    for (int i = 0; i < 2; i++) {
      doc["lastPoints"].add(0);
      doc["ready"].add(ready);
    }
    doc["dealer"] = dealer;
    doc["turnUp"] = turnUp;
    doc["robber"] = -1;
    for (const auto& hand : {hand0, hand1}) {
      JsonArray cards = doc["hands"].add<JsonArray>();
      for (const auto& code : words(hand)) cards.add(code);
    }
    doc["played"].to<JsonArray>();
    return doc;
  }
  FortyFives game() const {
    FortyFives result;
    JsonDocument doc = json();
    TEST_ASSERT_TRUE_MESSAGE(result.restore(doc.as<JsonObjectConst>()), text(doc).c_str());
    return result;
  }
};

// Plays cards in order, each by whoever's turn it is.
static void playAll(FortyFives& game, const std::string& cards) {
  for (const auto& code : words(cards)) {
    JsonDocument seen = view(game);
    TEST_ASSERT_TRUE_MESSAGE(seen["turn"].is<int>(), code.c_str());
    TEST_ASSERT_TRUE_MESSAGE(play(game, seen["turn"], code), code.c_str());
  }
}

static void checkPair(JsonVariantConst pair, int first, int second) {
  TEST_ASSERT_EQUAL(first, pair[0].as<int>());
  TEST_ASSERT_EQUAL(second, pair[1].as<int>());
}

// --- Ranking ---

void test_card_codes() {
  std::set<std::string> codes;
  for (ff::Card c = 0; c < 52; c++) {
    codes.insert(ff::cardCode(c));
    TEST_ASSERT_EQUAL(c, ff::parseCard(ff::cardCode(c)));
  }
  TEST_ASSERT_EQUAL(52, codes.size());
  TEST_ASSERT_TRUE(codes.count("10S") && codes.count("AH") && codes.count("2D"));
  for (const char* bad : {"", "A", "TS", "1S", "11S", "ah", "AHH", " AH"}) {
    TEST_ASSERT_EQUAL_MESSAGE(ff::kNoCard, ff::parseCard(bad), bad);
  }
}

void test_trump_ranking() {
  struct { ff::Suit trump; const char* order; } tables[] = {
      {ff::Spades, "5S JS AH AS KS QS 2S 3S 4S 6S 7S 8S 9S 10S"},
      {ff::Clubs, "5C JC AH AC KC QC 2C 3C 4C 6C 7C 8C 9C 10C"},
      {ff::Diamonds, "5D JD AH AD KD QD 10D 9D 8D 7D 6D 4D 3D 2D"},
      {ff::Hearts, "5H JH AH KH QH 10H 9H 8H 7H 6H 4H 3H 2H"},
  };
  for (const auto& table : tables) {
    Strings order = words(table.order);
    for (size_t i = 0; i < order.size(); i++) {
      for (size_t j = i + 1; j < order.size(); j++) {
        std::string message = order[i] + " over " + order[j];
        TEST_ASSERT_TRUE_MESSAGE(ff::beats(card(order[i]), card(order[j]), table.trump), message.c_str());
        TEST_ASSERT_FALSE_MESSAGE(ff::beats(card(order[j]), card(order[i]), table.trump), message.c_str());
      }
    }
    // Every other card is plain: it loses to the lowest trump, and can't take it.
    int trumps = 0;
    for (ff::Card c = 0; c < 52; c++) {
      if (ff::isTrump(c, table.trump)) {
        trumps++;
        continue;
      }
      TEST_ASSERT_TRUE(ff::beats(card(order.back()), c, table.trump));
      TEST_ASSERT_FALSE(ff::beats(c, card(order.back()), table.trump));
    }
    TEST_ASSERT_EQUAL(order.size(), trumps);
  }
}

void test_plain_ranking() {
  const char* tables[] = {
      "KS QS JS AS 2S 3S 4S 5S 6S 7S 8S 9S 10S",
      "KC QC JC AC 2C 3C 4C 5C 6C 7C 8C 9C 10C",
      "KD QD JD 10D 9D 8D 7D 6D 5D 4D 3D 2D AD",
      "KH QH JH 10H 9H 8H 7H 6H 5H 4H 3H 2H",
  };
  for (const char* table : tables) {
    Strings order = words(table);
    ff::Suit suit = ff::suitOf(card(order[0]));
    for (ff::Suit trump : {ff::Spades, ff::Clubs, ff::Diamonds, ff::Hearts}) {
      if (trump == suit) continue;
      for (size_t i = 0; i < order.size(); i++) {
        for (size_t j = i + 1; j < order.size(); j++) {
          std::string message = order[i] + " over " + order[j];
          TEST_ASSERT_TRUE_MESSAGE(ff::beats(card(order[i]), card(order[j]), trump), message.c_str());
          TEST_ASSERT_FALSE_MESSAGE(ff::beats(card(order[j]), card(order[i]), trump), message.c_str());
        }
      }
    }
  }
  // Another plain suit never wins, however high.
  TEST_ASSERT_FALSE(ff::beats(card("KS"), card("AD"), ff::Clubs));
}

// --- Which cards may be played ---

void test_plain_lead() {
  checkPlayable("KS 2D 7C 5H AH", "", ff::Clubs, "KS 2D 7C 5H AH");
  checkPlayable("KS 2D 7C 5H", "9S", ff::Clubs, "KS 7C");        // follow or trump
  checkPlayable("KS 2D AH 5H", "9S", ff::Clubs, "KS AH");        // A of hearts is a trump
  checkPlayable("2D 7C 5H AH", "9S", ff::Clubs, "2D 7C 5H AH");  // can't follow
  // The ace of hearts doesn't have to follow hearts, because it is a trump.
  checkPlayable("AH 2D 3S", "9H", ff::Clubs, "AH 2D 3S");
  checkPlayable("AH 2D 3H", "9H", ff::Clubs, "AH 3H");
}

void test_trump_lead() {
  checkPlayable("KS 7C 2D", "9C", ff::Clubs, "7C");
  checkPlayable("KS 2D", "9C", ff::Clubs, "KS 2D");
  checkPlayable("10C 7C KS", "KC", ff::Clubs, "10C 7C");  // no duty to win
  // Held back from a lower trump.
  for (const char* top : {"5C", "JC", "AH"}) {
    std::string hand = std::string(top) + " KS 2D";
    checkPlayable(hand.c_str(), "AC", ff::Clubs, hand.c_str());
  }
  checkPlayable("5C JC AH KS", "2C", ff::Clubs, "5C JC AH KS");
  // An ordinary trump must be played, but any trump will do.
  checkPlayable("5C 7C KS", "2C", ff::Clubs, "5C 7C");
  checkPlayable("AC KS", "2C", ff::Clubs, "AC");  // the ace of a black suit can't be held
  checkPlayable("AD KS", "2D", ff::Diamonds, "AD");
  // Not from a higher one.
  checkPlayable("JC KS", "5C", ff::Clubs, "JC");
  checkPlayable("AH KS", "5C", ff::Clubs, "AH");
  checkPlayable("AH KS", "JC", ff::Clubs, "AH");
  checkPlayable("5C KS", "JC", ff::Clubs, "5C KS");
  checkPlayable("5C AH KS", "JC", ff::Clubs, "5C AH");  // the ace is forced, so any trump
  // A plain 5 or jack is nothing special.
  checkPlayable("5S JS 3C", "2C", ff::Clubs, "3C");
}

void test_ace_of_hearts_led() {
  checkPlayable("7C KH 2D", "AH", ff::Clubs, "7C");
  checkPlayable("KH 2D", "AH", ff::Clubs, "KH 2D");  // hearts are not asked for
  checkPlayable("5C KH", "AH", ff::Clubs, "5C KH");
  checkPlayable("JC KH", "AH", ff::Clubs, "JC KH");
  checkPlayable("JC AC KH", "AH", ff::Clubs, "JC AC");
  checkPlayable("KH 2D 5S", "AH", ff::Hearts, "KH");
}

// --- Dealing and robbing ---

void test_deal() {
  for (int starter : {0, 1}) {
    FortyFives game;
    game.start(2, starter, ctx);
    JsonDocument state = saved(game);
    std::set<std::string> cards{state["turnUp"].as<std::string>()};
    for (int seat : {0, 1}) {
      TEST_ASSERT_EQUAL(5, state["hands"][seat].size());
      for (const auto& code : strings(state["hands"][seat])) cards.insert(code);
    }
    TEST_ASSERT_EQUAL(11, cards.size());
    JsonDocument seen = view(game);
    TEST_ASSERT_EQUAL(1 - starter, seen["dealer"].as<int>());
    TEST_ASSERT_EQUAL_STRING("ready", seen["phase"]);
    TEST_ASSERT_TRUE(seen["turn"].isNull());
    TEST_ASSERT_TRUE(seen["points"].isNull());
    // The player who didn't deal leads.
    TEST_ASSERT_TRUE(play(game, 0, "ready"));
    TEST_ASSERT_FALSE(play(game, 0, "ready"));
    TEST_ASSERT_EQUAL(0, legal(game, 0).size());
    TEST_ASSERT_TRUE(play(game, 1, "ready"));
    TEST_ASSERT_EQUAL(starter, view(game)["turn"].as<int>());
    TEST_ASSERT_EQUAL(5, legal(game, starter).size());
    TEST_ASSERT_EQUAL(0, legal(game, 1 - starter).size());
  }
}

void test_shuffle_uses_every_card() {
  std::set<std::string> turnedUp;
  for (int i = 0; i < 2000; i++) {
    FortyFives game;
    game.start(2, 0, ctx);
    turnedUp.insert(view(game)["turnUp"].as<std::string>());
  }
  TEST_ASSERT_EQUAL(52, turnedUp.size());
}

// Whoever holds the ace of trumps can rob, whether or not they dealt.
void test_rob_with_the_ace() {
  for (int robber : {0, 1}) {
    for (int dealer : {0, 1}) {
      Setup setup;
      setup.hand0 = robber == 0 ? "AC 2D 3D 4D 6D" : "2S 3S 4S 6S 7S";
      setup.hand1 = robber == 1 ? "AC 2D 3D 4D 6D" : "2S 3S 4S 6S 7S";
      setup.turnUp = "5C";
      setup.dealer = dealer;
      setup.ready = false;
      FortyFives game = setup.game();
      TEST_ASSERT_EQUAL_STRING("ready ", sorted(legal(game, 1 - robber)).c_str());
      TEST_ASSERT_EQUAL_STRING(sorted(words("ready rob:2D rob:3D rob:4D rob:6D")).c_str(),
                               sorted(legal(game, robber)).c_str());
      TEST_ASSERT_FALSE(play(game, robber, "rob:AC"));
      TEST_ASSERT_FALSE(play(game, robber, "rob:KD"));
      TEST_ASSERT_FALSE(play(game, 1 - robber, "rob:2S"));
      TEST_ASSERT_TRUE(play(game, robber, "rob:3D"));
      TEST_ASSERT_FALSE(play(game, robber, "rob:4D"));  // once only

      JsonDocument mine = view(game, robber);
      TEST_ASSERT_EQUAL_STRING(sorted(words("5C AC 2D 4D 6D")).c_str(), sorted(strings(mine["hand"])).c_str());
      TEST_ASSERT_EQUAL(robber, mine["robber"].as<int>());
      // The other player sees that it happened, but not what was given up.
      std::string theirs = text(view(game, 1 - robber));
      TEST_ASSERT_TRUE(theirs.find("\"3D\"") == std::string::npos);
      TEST_ASSERT_TRUE(theirs.find("\"AC\"") == std::string::npos);

      TEST_ASSERT_TRUE(play(game, 1 - robber, "ready"));
      TEST_ASSERT_EQUAL_STRING("play", view(game)["phase"]);
      TEST_ASSERT_EQUAL_STRING("C", view(game)["trump"]);
    }
  }
}

void test_dealer_robs_a_turned_up_ace() {
  for (const char* ace : {"AS", "AC", "AD", "AH"}) {
    Setup setup;
    setup.hand0 = "2S 3C 4D 6H 7S";
    setup.hand1 = "KS QC JD 10H 9S";
    setup.turnUp = ace;
    setup.ready = false;
    FortyFives game = setup.game();
    TEST_ASSERT_EQUAL_STRING("ready ", sorted(legal(game, 0)).c_str());
    TEST_ASSERT_EQUAL(6, legal(game, 1).size());  // ready, or any of five cards
    TEST_ASSERT_TRUE(play(game, 1, "rob:KS"));
    TEST_ASSERT_TRUE(text(view(game, 1)["hand"]).find(ace) != std::string::npos);
  }
}

void test_rob_when_hearts_are_trump() {
  Setup setup;
  setup.hand0 = "AH 2S 3C 4D 6S";
  setup.hand1 = "AS AC AD 10H 9S";
  setup.turnUp = "7H";
  setup.ready = false;
  FortyFives game = setup.game();
  TEST_ASSERT_EQUAL(5, legal(game, 0).size());  // ready, or any card but the ace
  TEST_ASSERT_EQUAL(1, legal(game, 1).size());
  // When another suit is trump, the ace of hearts doesn't rob.
  setup.turnUp = "7C";
  setup.hand1 = "AS KC AD 10H 9S";
  game = setup.game();
  TEST_ASSERT_EQUAL(1, legal(game, 0).size());
  TEST_ASSERT_EQUAL(1, legal(game, 1).size());
}

// Choosing not to rob must look the same as having nothing to rob with.
void test_keeping_gives_nothing_away() {
  Setup setup;
  setup.hand0 = "AC 2D 3D 4D 6D";
  setup.hand1 = "2S 3S 4S 6S 7S";
  setup.turnUp = "5C";
  setup.ready = false;
  FortyFives with = setup.game();
  setup.hand0 = "KC 2D 3D 4D 6D";
  FortyFives without = setup.game();
  for (int step = 0; step < 2; step++) {
    for (int viewer : {1, kSpectator}) {
      TEST_ASSERT_EQUAL_STRING(text(view(without, viewer)).c_str(), text(view(with, viewer)).c_str());
    }
    play(with, 0, "ready");
    play(without, 0, "ready");
  }
  TEST_ASSERT_TRUE(view(with)["robber"].isNull());
}

// --- Play and scoring ---

void test_trick_winner_leads() {
  Setup setup{"KS 2S 3D 4D 6D", "QS 7C 8D 9D 10D", "9C"};
  FortyFives game = setup.game();
  TEST_ASSERT_FALSE(play(game, 1, "QS"));  // not their turn
  TEST_ASSERT_FALSE(play(game, 0, "QS"));  // not their card
  playAll(game, "KS");
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("KS", seen["led"]["card"]);
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  TEST_ASSERT_FALSE(play(game, 1, "8D"));  // could follow
  playAll(game, "QS");
  seen = view(game);
  TEST_ASSERT_TRUE(seen["led"].isNull());
  TEST_ASSERT_EQUAL(0, seen["lastTrick"]["winner"].as<int>());
  TEST_ASSERT_EQUAL(0, seen["turn"].as<int>());
  playAll(game, "2S 7C");  // trumped
  seen = view(game);
  TEST_ASSERT_EQUAL(1, seen["lastTrick"]["winner"].as<int>());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  checkPair(seen["tricks"], 1, 1);
}

void test_hand_scores() {
  // Seat 0 takes every trick and has the best trump.
  Setup setup{"5C JC AH AC KC", "QD 2S 3S 4S 6S", "9C"};
  FortyFives game = setup.game();
  playAll(game, "5C QD JC 2S AH 3S AC 4S KC 6S");
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("scored", seen["phase"]);
  checkPair(seen["points"], 30, 0);
  checkPair(seen["scores"], 30, 0);
  TEST_ASSERT_EQUAL_STRING("5C", seen["best"]["card"]);
  TEST_ASSERT_FALSE(game.over());

  // The dealer changes, and the new dealer deals.
  TEST_ASSERT_FALSE(play(game, 1, "deal"));
  TEST_ASSERT_TRUE(play(game, 0, "deal"));
  seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["dealer"].as<int>());
  TEST_ASSERT_EQUAL_STRING("ready", seen["phase"]);
  checkPair(seen["scores"], 30, 0);
  checkPair(seen["points"], 30, 0);  // still shown, as the hand before
  TEST_ASSERT_TRUE(seen["lastTrick"].isNull());
}

void test_fifteen_fifteen_split() {
  // Seat 0 wins three tricks; seat 1 wins two and has the best trump.
  Setup setup{"KS KD KH 10S 10D", "2S 2D 2H 5C 7C", "9C"};
  FortyFives game = setup.game();
  playAll(game, "KS 2S KD 2D KH 2H 10S 5C 7C 10D");
  JsonDocument seen = view(game);
  checkPair(seen["tricks"], 3, 2);
  TEST_ASSERT_EQUAL(1, seen["best"]["seat"].as<int>());
  checkPair(seen["points"], 15, 15);
}

void test_no_trump_played() {
  Setup setup{"KS KD QS QD JS", "2S 2D 3S 3D 4S", "9C"};
  FortyFives game = setup.game();
  playAll(game, "KS 2S KD 2D QS 3S QD 3D JS 4S");
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["best"].isNull());
  checkPair(seen["points"], 25, 0);
}

void test_match_ends_only_after_the_hand() {
  Setup setup{"5C JC AH AC KC", "QD 2S 3S 4S 6S", "9C"};
  setup.score0 = 40;
  setup.score1 = 40;
  FortyFives game = setup.game();
  playAll(game, "5C QD JC 2S AH 3S AC 4S KC");
  TEST_ASSERT_FALSE(game.over());  // far past 45, but a card is left
  playAll(game, "6S");
  TEST_ASSERT_TRUE(game.over());
  TEST_ASSERT_EQUAL(0, view(game)["winner"].as<int>());
  checkPair(view(game)["scores"], 70, 40);
  TEST_ASSERT_EQUAL(0, legal(game, 0).size());
  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
}

void test_higher_score_wins_when_both_pass_45() {
  Setup setup{"KS KD KH 10S 10D", "2S 2D 2H 5C 7C", "9C"};  // 15 each
  setup.score0 = 35;
  setup.score1 = 40;
  FortyFives game = setup.game();
  playAll(game, "KS 2S KD 2D KH 2H 10S 5C 7C 10D");
  checkPair(view(game)["scores"], 50, 55);
  TEST_ASSERT_EQUAL(1, view(game)["winner"].as<int>());
}

void test_exactly_45_wins() {
  Setup setup{"KS KD KH 10S 10D", "2S 2D 2H 5C 7C", "9C"};
  setup.score0 = 30;
  setup.score1 = 25;
  FortyFives game = setup.game();
  playAll(game, "KS 2S KD 2D KH 2H 10S 5C 7C 10D");
  checkPair(view(game)["scores"], 45, 40);
  TEST_ASSERT_EQUAL(0, view(game)["winner"].as<int>());
}

void test_tie_plays_on() {
  Setup setup{"KS KD KH 10S 10D", "2S 2D 2H 5C 7C", "9C"};
  setup.score0 = setup.score1 = 30;
  FortyFives game = setup.game();
  for (int tie : {45, 60}) {
    playAll(game, "KS 2S KD 2D KH 2H 10S 5C 7C 10D");
    checkPair(view(game)["scores"], tie, tie);
    TEST_ASSERT_FALSE(game.over());
    TEST_ASSERT_TRUE(play(game, 0, "deal"));
    TEST_ASSERT_FALSE(game.over());
    setup.score0 = setup.score1 = tie;  // the same cards again
    game = setup.game();
  }
  setup = {"5C JC AH AC KC", "QD 2S 3S 4S 6S", "9C"};
  setup.score0 = setup.score1 = 60;
  game = setup.game();
  playAll(game, "5C QD JC 2S AH 3S AC 4S KC 6S");
  TEST_ASSERT_EQUAL(0, view(game)["winner"].as<int>());
}

// --- Bad input ---

void test_rejects_bad_moves() {
  FortyFives game;
  game.start(2, 0, ctx);
  play(game, 0, "ready");
  play(game, 1, "ready");
  std::string before = text(saved(game));
  for (const char* json : {"null", "1", "\"\"", "{}", "[]", "true", "\"deal\"", "\"ready\"",
                           "\"rob:\"", "\"rob:zz\"", "\"ZZ\""}) {
    JsonDocument move;
    deserializeJson(move, json);
    for (int seat : {-1, 0, 1, 2}) {
      TEST_ASSERT_FALSE_MESSAGE(game.apply(seat, move.as<JsonVariantConst>(), ctx), json);
    }
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), text(saved(game)).c_str());
}

void test_restore_rejects_nonsense() {
  Setup setup{"KS 2S 3D 4D 6D", "QS 7C 8D 9D 10D", "9C"};
  auto rejects = [&](const char* name, auto change) {
    JsonDocument doc = setup.json();
    change(doc);
    FortyFives game;
    game.start(2, 0, ctx);
    std::string before = text(saved(game));
    TEST_ASSERT_FALSE_MESSAGE(game.restore(doc.as<JsonObjectConst>()), name);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(before.c_str(), text(saved(game)).c_str(), name);
  };
  rejects("empty", [](JsonDocument& d) { d.clear(); });
  for (const char* key : {"scores", "lastPoints", "dealer", "turnUp", "robber", "ready", "hands", "played"}) {
    rejects(key, [key](JsonDocument& d) { d.remove(key); });
    rejects(key, [key](JsonDocument& d) { d[key] = "x"; });
  }
  rejects("odd score", [](JsonDocument& d) { d["scores"][0] = 7; });
  rejects("negative score", [](JsonDocument& d) { d["scores"][0] = -5; });
  rejects("finished match", [](JsonDocument& d) { d["scores"][0] = 45; });
  rejects("dealer", [](JsonDocument& d) { d["dealer"] = 2; });
  rejects("card twice", [](JsonDocument& d) { d["hands"][0][0] = "QS"; });
  rejects("turned-up card in a hand", [](JsonDocument& d) { d["turnUp"] = "KS"; });
  rejects("unknown card", [](JsonDocument& d) { d["hands"][0][0] = "1S"; });
  rejects("short hand", [](JsonDocument& d) { d["hands"][0].remove(0); });
  rejects("robbed without the ace", [](JsonDocument& d) {
    d["robber"] = 0;
    d["hands"][0][0] = "9C";
  });
  rejects("robbed but not in hand", [](JsonDocument& d) { d["robber"] = 0; });
  rejects("illegal play", [](JsonDocument& d) {  // 8D although QS could follow
    d["hands"][0].remove(0);
    d["hands"][1].remove(2);
    d["played"].add("KS");
    d["played"].add("8D");
  });
  rejects("played before ready", [](JsonDocument& d) {
    d["hands"][0].remove(0);
    d["played"].add("KS");
    d["ready"][0] = false;
  });
}

// --- Whole matches ---

// No view may contain a card its viewer can't know about.
static void checkNothingLeaks(const FortyFives& game, const std::set<std::string>& givenUp) {
  JsonDocument state = saved(game);
  for (int viewer : {kSpectator, 0, 1}) {
    std::string seen = text(view(game, viewer));
    auto hidden = [&](const std::string& code) {
      TEST_ASSERT_TRUE_MESSAGE(seen.find("\"" + code + "\"") == std::string::npos, seen.c_str());
    };
    for (int seat : {0, 1}) {
      if (seat == viewer) continue;
      for (const auto& code : strings(state["hands"][seat])) {
        if (state["turnUp"] != code) hidden(code);  // everyone saw a robbed card being taken
      }
    }
    for (const auto& code : givenUp) hidden(code);
  }
  TEST_ASSERT_TRUE(view(game, kSpectator)["hand"].isNull());
}

// Random matches, saved and restored before every move.
void test_random_matches() {
  int robs = 0, noTrump = 0, ties = 0;
  for (int round = 0; round < 2000; round++) {
    FortyFives game;
    game.start(2, round & 1, ctx);
    std::set<std::string> givenUp;
    int total = 0, steps = 0;
    while (!game.over()) {
      TEST_ASSERT_TRUE_MESSAGE(++steps < 5000, "the match never ends");
      std::string state = text(saved(game));
      JsonDocument doc;
      deserializeJson(doc, state);
      FortyFives copy;
      TEST_ASSERT_TRUE_MESSAGE(copy.restore(doc.as<JsonObjectConst>()), state.c_str());
      TEST_ASSERT_EQUAL_STRING(state.c_str(), text(saved(copy)).c_str());
      for (int viewer : {kSpectator, 0, 1}) {
        TEST_ASSERT_EQUAL_STRING(text(view(game, viewer)).c_str(), text(view(copy, viewer)).c_str());
      }
      game = copy;
      checkNothingLeaks(game, givenUp);

      Strings options[2] = {legal(game, 0), legal(game, 1)};
      TEST_ASSERT_TRUE_MESSAGE(options[0].size() + options[1].size() > 0, state.c_str());
      int seat = options[0].empty() ? 1 : options[1].empty() ? 0 : static_cast<int>(rng() % 2);
      if (view(game)["phase"] != "ready") TEST_ASSERT_TRUE(options[1 - seat].empty());
      std::string move = options[seat][rng() % options[seat].size()];
      TEST_ASSERT_TRUE_MESSAGE(play(game, seat, move), move.c_str());

      if (move == "deal") givenUp.clear();
      if (move.compare(0, 4, "rob:") == 0) {
        givenUp.insert(move.substr(4));
        robs++;
      }
      JsonDocument seen = view(game);
      if (seen["phase"] == "scored") {
        int sum = seen["points"][0].as<int>() + seen["points"][1].as<int>();
        TEST_ASSERT_EQUAL(seen["best"].isNull() ? 25 : 30, sum);
        noTrump += seen["best"].isNull();
        total += sum;
        int a = seen["scores"][0], b = seen["scores"][1];
        TEST_ASSERT_EQUAL(total, a + b);
        TEST_ASSERT_EQUAL(a != b && std::max(a, b) >= 45, game.over());
        ties += a == b && a >= 45;
      }
    }
    JsonDocument doc = saved(game);
    FortyFives finished;
    TEST_ASSERT_TRUE(finished.restore(doc.as<JsonObjectConst>()));
    TEST_ASSERT_TRUE(finished.over());
  }
  // The rare cases really came up.
  TEST_ASSERT_TRUE(robs > 100);
  TEST_ASSERT_TRUE(noTrump > 10);
  TEST_ASSERT_TRUE(ties > 10);
}

// Through the hub, as browsers see it: what is sent to a client never names a
// card in someone else's hand, and a match survives losing power.
void test_hub_keeps_hands_apart() {
  FakeHost host;
  std::unique_ptr<Hub> hub;
  auto boot = [&] {
    hub = std::make_unique<Hub>(host);
    hub->addGame(std::make_unique<FortyFives>());
    const char* names[] = {"ann", "bob", "cat"};
    for (uint32_t id = 1; id <= 3; id++) {
      std::string name = names[id - 1];
      hub->connected(id);
      hub->message(id, "{\"t\":\"hello\",\"token\":\"" + name + "-token-0123456789\",\"name\":\"" + name + "\"}");
      hub->message(id, "{\"t\":\"open\",\"game\":\"forty_fives\"}");
    }
  };
  boot();
  hub->message(1, "{\"t\":\"sit\",\"seat\":0}");
  hub->message(2, "{\"t\":\"sit\",\"seat\":1}");

  for (int step = 0; step < 40; step++) {
    if (step == 7 || step == 20) boot();
    JsonDocument rooms[4];
    for (uint32_t id = 1; id <= 3; id++) rooms[id] = host.last(id, "room");
    TEST_ASSERT_TRUE(rooms[3]["you"].isNull());
    TEST_ASSERT_EQUAL(0, rooms[3]["legal"].size());
    for (uint32_t owner : {1, 2}) {
      for (const auto& code : strings(rooms[owner]["view"]["hand"])) {
        if (rooms[owner]["view"]["turnUp"] == code) continue;
        for (uint32_t other = 1; other <= 3; other++) {
          if (other == owner) continue;
          std::string sent = text(rooms[other]);
          TEST_ASSERT_TRUE_MESSAGE(sent.find("\"" + code + "\"") == std::string::npos, sent.c_str());
        }
      }
    }
    if (rooms[1]["state"] == "over") break;
    uint32_t id = rooms[1]["legal"].size() ? 1 : 2;
    JsonDocument act;
    act["t"] = "act";
    act["v"] = rooms[id]["v"];
    act["move"] = rooms[id]["legal"][0];
    host.sent.clear();
    hub->message(id, text(act));
    TEST_ASSERT_TRUE(host.last(id, "error").isNull());
  }
}

// --- Bots ---

void test_bot_choices() {
  auto botPlays = [](Setup setup, const char* before) {
    FortyFives game = setup.game();
    playAll(game, before);
    int seat = view(game)["turn"];
    TEST_ASSERT_TRUE(botMove(game, seat, ctx));
    JsonDocument seen = view(game);
    if (!seen["led"].isNull()) return seen["led"]["card"].as<std::string>();
    return seen["lastTrick"]["cards"][1]["card"].as<std::string>();
  };
  // Takes the trick as cheaply as it can, or throws its weakest card away.
  TEST_ASSERT_EQUAL_STRING("QS", botPlays({"JS 2S 3D 4D 6D", "KS QS 5C 9D 10D", "9C"}, "JS").c_str());
  TEST_ASSERT_EQUAL_STRING("7C", botPlays({"KS 2S 3D 4D 6D", "7C 5C KH 9H 10H", "9C"}, "KS").c_str());
  TEST_ASSERT_EQUAL_STRING("AD", botPlays({"KS 2S 3D 4D 6D", "AD KH QH JH 10D", "9C"}, "KS").c_str());
  // Leads a top trump, or else its best plain card.
  TEST_ASSERT_EQUAL_STRING("JC", botPlays({"JC 2C KS 4D 6D", "QS 7C 8D 9D 10D", "9C"}, "").c_str());
  TEST_ASSERT_EQUAL_STRING("KS", botPlays({"AC 2C KS 4D 6D", "QS 7C 8D 9D 10D", "9C"}, "").c_str());

  // Robs with its weakest card, unless the turned-up card is weaker still.
  Setup setup{"AC 2D 3D 4S 6D", "2S 3S QS 6S 7S", "5C"};
  setup.ready = false;
  FortyFives game = setup.game();
  TEST_ASSERT_TRUE(botMove(game, 0, ctx));
  TEST_ASSERT_EQUAL(0, view(game)["robber"].as<int>());
  TEST_ASSERT_EQUAL_STRING(sorted(words("AC 5C 3D 4S 6D")).c_str(),
                           sorted(strings(view(game, 0)["hand"])).c_str());
  setup.hand0 = "AC KC QC 2C 3C";
  setup.turnUp = "10C";
  game = setup.game();
  TEST_ASSERT_TRUE(botMove(game, 0, ctx));
  TEST_ASSERT_TRUE(view(game)["robber"].isNull());
}

void test_bot_matches() {
  int wins = 0;
  for (int round = 0; round < 1000; round++) {
    for (bool random : {false, true}) {
      FortyFives game;
      game.start(2, round & 1, ctx);
      int steps = 0;
      while (!game.over()) {
        TEST_ASSERT_TRUE_MESSAGE(++steps < 5000, "the match never ends");
        TEST_ASSERT_TRUE(botMove(game, 0, ctx) ||
                         (random ? randomMove(game, 1, ctx) : botMove(game, 1, ctx)));
      }
      if (random) wins += view(game)["winner"] == 0;
    }
  }
  std::string message = "won " + std::to_string(wins) + " of 1000 against random play";
  TEST_MESSAGE(message.c_str());
  // Luck decides most matches: the best of eight strategies tried won 69%.
  TEST_ASSERT_TRUE(wins > 650);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_card_codes);
  RUN_TEST(test_trump_ranking);
  RUN_TEST(test_plain_ranking);
  RUN_TEST(test_plain_lead);
  RUN_TEST(test_trump_lead);
  RUN_TEST(test_ace_of_hearts_led);
  RUN_TEST(test_deal);
  RUN_TEST(test_shuffle_uses_every_card);
  RUN_TEST(test_rob_with_the_ace);
  RUN_TEST(test_dealer_robs_a_turned_up_ace);
  RUN_TEST(test_rob_when_hearts_are_trump);
  RUN_TEST(test_keeping_gives_nothing_away);
  RUN_TEST(test_trick_winner_leads);
  RUN_TEST(test_hand_scores);
  RUN_TEST(test_fifteen_fifteen_split);
  RUN_TEST(test_no_trump_played);
  RUN_TEST(test_match_ends_only_after_the_hand);
  RUN_TEST(test_higher_score_wins_when_both_pass_45);
  RUN_TEST(test_exactly_45_wins);
  RUN_TEST(test_tie_plays_on);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_matches);
  RUN_TEST(test_hub_keeps_hands_apart);
  RUN_TEST(test_bot_choices);
  RUN_TEST(test_bot_matches);
  return UNITY_END();
}
