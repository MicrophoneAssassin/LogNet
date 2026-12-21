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

static std::string text(JsonVariantConst value) {
  std::string out;
  serializeJson(value, out);
  return out;
}

// A move written as JSON, such as "\"pass\"" or "{\"discard\":3}".
static bool act(Game& game, int seat, const std::string& json) {
  JsonDocument doc;
  deserializeJson(doc, json);
  return game.apply(seat, doc.as<JsonVariantConst>(), ctx);
}

static bool play(Game& game, int seat, const std::string& move) { return act(game, seat, "\"" + move + "\""); }

static Strings strings(JsonVariantConst list) {
  Strings out;
  for (JsonVariantConst item : list.as<JsonArrayConst>()) out.push_back(item.as<std::string>());
  return out;
}

static JsonDocument legalJson(const Game& game, int seat) {
  JsonDocument doc;
  game.legalMoves(seat, doc.to<JsonArray>());
  return doc;
}

static Strings legal(const Game& game, int seat) {
  Strings out;
  JsonDocument doc = legalJson(game, seat);
  for (JsonVariantConst move : doc.as<JsonArrayConst>()) out.push_back(text(move));
  return out;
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

static int turn(const Game& game) {
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE_MESSAGE(seen["turn"].is<int>(), text(seen).c_str());
  return seen["turn"];
}

// A deal to start a test from. The deck is laid out so that each seat gets the
// hand given, then the kitty, then the stock to draw from.
struct Setup {
  int players = 2;
  int dealer = 1;
  Strings hands;
  std::string kitty = "10S 9S 8S";
  std::string stock = {};
  std::vector<int> scores = {};  // per side; all 0 if empty

  JsonDocument json() const {
    Strings deck;
    for (int count : {3, 2}) {
      for (int i = 1; i <= players; i++) {
        Strings hand = words(hands[(dealer + i) % players]);
        TEST_ASSERT_EQUAL(5, hand.size());
        int from = count == 3 ? 0 : 3;
        deck.insert(deck.end(), hand.begin() + from, hand.begin() + from + count);
      }
    }
    for (const auto& code : words(kitty + " " + stock)) deck.push_back(code);
    for (ff::Card c = 0; c < 52; c++) {
      if (std::find(deck.begin(), deck.end(), ff::cardCode(c)) == deck.end()) deck.push_back(ff::cardCode(c));
    }

    JsonDocument doc;
    doc["players"] = players;
    int sides = players == 4 ? 2 : players;
    bool scored = false;
    for (int side = 0; side < sides; side++) {
      int score = side < static_cast<int>(scores.size()) ? scores[side] : 0;
      doc["scores"].add(score);
      doc["last"].add(0);
      scored |= score != 0;
    }
    doc["hadLast"] = scored;
    doc["redealt"] = false;
    doc["dealer"] = dealer;
    for (const auto& code : deck) doc["deck"].add(code);
    doc["bids"].to<JsonArray>();
    doc["trump"] = nullptr;
    doc["discards"].to<JsonArray>();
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

// Bids in turn: a number, or "pass".
static void bidAll(FortyFives& game, const std::string& bids) {
  for (const auto& bid : words(bids)) {
    TEST_ASSERT_TRUE_MESSAGE(play(game, turn(game), bid == "pass" ? bid : "bid:" + bid), bid.c_str());
  }
}

// Whoever is drawing throws away these cards.
static void discard(FortyFives& game, const std::string& cards) {
  int seat = turn(game);
  Strings hand = strings(view(game, seat)["hand"]);
  int mask = 0;
  for (const auto& code : words(cards)) {
    auto found = std::find(hand.begin(), hand.end(), code);
    TEST_ASSERT_TRUE_MESSAGE(found != hand.end(), code.c_str());
    mask |= 1 << (found - hand.begin());
  }
  TEST_ASSERT_TRUE_MESSAGE(act(game, seat, "{\"discard\":" + std::to_string(mask) + "}"), cards.c_str());
}

// Each drawer in turn, separated by "|": "| | 8S 9S 10S".
static void discardAll(FortyFives& game, const std::string& all) {
  std::string rest = all + "|";
  for (size_t bar; (bar = rest.find('|')) != std::string::npos; rest = rest.substr(bar + 1)) {
    discard(game, rest.substr(0, bar));
  }
}

// Plays cards in order, each by whoever's turn it is.
static void playAll(FortyFives& game, const std::string& cards) {
  for (const auto& code : words(cards)) {
    TEST_ASSERT_TRUE_MESSAGE(play(game, turn(game), code), code.c_str());
  }
}

static void checkInts(JsonVariantConst list, std::vector<int> expected) {
  TEST_ASSERT_EQUAL_MESSAGE(expected.size(), list.size(), text(list).c_str());
  for (size_t i = 0; i < expected.size(); i++) TEST_ASSERT_EQUAL_MESSAGE(expected[i], list[i].as<int>(), text(list).c_str());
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

// --- Dealing and bidding ---

void test_deal() {
  for (int players = 2; players <= 4; players++) {
    for (int starter = 0; starter < players; starter++) {
      FortyFives game;
      game.start(players, starter, ctx);
      JsonDocument seen = view(game);
      TEST_ASSERT_EQUAL(players, seen["players"].as<int>());
      TEST_ASSERT_EQUAL(players == 4 ? 2 : players, seen["sides"].as<int>());
      TEST_ASSERT_EQUAL_STRING("bid", seen["phase"]);
      // The starter sits on the dealer's left, and bids first.
      TEST_ASSERT_EQUAL((starter + players - 1) % players, seen["dealer"].as<int>());
      TEST_ASSERT_EQUAL(starter, seen["turn"].as<int>());
      TEST_ASSERT_TRUE(seen["trump"].isNull() && seen["bid"].isNull() && seen["last"].isNull());
      std::set<std::string> cards;
      for (int seat = 0; seat < players; seat++) {
        Strings hand = strings(view(game, seat)["hand"]);
        TEST_ASSERT_EQUAL(5, hand.size());
        TEST_ASSERT_EQUAL(5, seen["counts"][seat].as<int>());
        cards.insert(hand.begin(), hand.end());
        TEST_ASSERT_EQUAL(seat == starter ? 5 : 0, legal(game, seat).size());
      }
      TEST_ASSERT_EQUAL(5 * players, cards.size());
      TEST_ASSERT_EQUAL_STRING(R"("pass" "bid:15" "bid:20" "bid:25" "bid:30" )",
                               [&] {
                                 std::string all;
                                 for (const auto& move : legal(game, starter)) all += move + " ";
                                 return all;
                               }().c_str());
    }
  }
}

void test_shuffle_uses_every_card() {
  std::set<std::string> first;
  for (int i = 0; i < 2000; i++) {
    FortyFives game;
    game.start(2, 0, ctx);
    first.insert(saved(game)["deck"][0].as<std::string>());
  }
  TEST_ASSERT_EQUAL(52, first.size());
}

// One time round, and each bid must be higher than the last.
void test_bidding_must_outbid() {
  FortyFives game;
  game.start(4, 1, ctx);  // seat 0 deals, seat 1 bids first
  TEST_ASSERT_FALSE(play(game, 0, "bid:15"));
  bidAll(game, "20");
  TEST_ASSERT_FALSE(play(game, 2, "bid:15"));
  TEST_ASSERT_FALSE(play(game, 2, "bid:20"));  // the dealer can't hold either
  TEST_ASSERT_EQUAL_STRING(R"("bid:25" "bid:30" "pass" )", sorted(legal(game, 2)).c_str());
  bidAll(game, "pass 30");
  TEST_ASSERT_EQUAL(1, legal(game, 0).size());  // only a pass is left
  TEST_ASSERT_FALSE(play(game, 0, "bid:30"));
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("[null,20,0,30]", text(seen["bids"]).c_str());
  TEST_ASSERT_EQUAL(30, seen["bid"].as<int>());
  TEST_ASSERT_EQUAL(3, seen["bidder"].as<int>());
  bidAll(game, "pass");
  seen = view(game);
  TEST_ASSERT_EQUAL_STRING("trump", seen["phase"]);
  TEST_ASSERT_EQUAL(3, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL_STRING(R"("trump:C" "trump:D" "trump:H" "trump:S" )", sorted(legal(game, 3)).c_str());
  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
}

// Then the next player deals.
void test_everyone_passes() {
  FortyFives game;
  game.start(3, 0, ctx);  // seat 2 deals
  Strings before = strings(view(game, 0)["hand"]);
  bidAll(game, "pass pass");
  TEST_ASSERT_FALSE(view(game)["redealt"].as<bool>());
  bidAll(game, "pass");
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("bid", seen["phase"]);
  TEST_ASSERT_TRUE(seen["redealt"].as<bool>());
  TEST_ASSERT_EQUAL(0, seen["dealer"].as<int>());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL_STRING("[null,null,null]", text(seen["bids"]).c_str());
  TEST_ASSERT_TRUE(seen["last"].isNull());
  checkInts(seen["scores"], {0, 0, 0});
  TEST_ASSERT_NOT_EQUAL(sorted(before), sorted(strings(view(game, 0)["hand"])));
  // It stays said until a hand is played.
  bidAll(game, "15");
  TEST_ASSERT_TRUE(view(game)["redealt"].as<bool>());
}

// --- The kitty and the draw ---

void test_bidder_takes_the_kitty() {
  Setup setup{3, 2, {"5C JC AH 2D 3D", "KS QS 7C 9D 10D", "2S 3S 4S 6S 7S"}, "4H 5H 6H", "KC QC JD"};
  FortyFives game = setup.game();
  bidAll(game, "pass 15 pass");
  TEST_ASSERT_FALSE(play(game, 0, "trump:C"));
  TEST_ASSERT_TRUE(play(game, 1, "trump:H"));
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("draw", seen["phase"]);
  TEST_ASSERT_EQUAL_STRING("H", seen["trump"]);
  checkInts(seen["counts"], {5, 8, 5});
  // Trumps first, strongest first, then by suit.
  TEST_ASSERT_EQUAL_STRING(R"(["5H","6H","4H","KS","QS","7C","10D","9D"])", text(view(game, 1)["hand"]).c_str());

  // From the dealer's left round, with the bidder last: seat 0, seat 2, seat 1.
  TEST_ASSERT_EQUAL(0, seen["turn"].as<int>());
  TEST_ASSERT_EQUAL(32, legal(game, 0).size());  // any of the 5 cards
  discard(game, "2D 3D");
  TEST_ASSERT_EQUAL_STRING(sorted(words("5C JC AH KC QC")).c_str(), sorted(strings(view(game, 0)["hand"])).c_str());
  discard(game, "");
  // The bidder holds 8, so throws away 3 at least: 219 ways.
  TEST_ASSERT_EQUAL(1, turn(game));
  TEST_ASSERT_EQUAL(219, legal(game, 1).size());
  TEST_ASSERT_FALSE(act(game, 1, "{\"discard\":3}"));  // only 2
  discard(game, "KS QS 7C 10D");
  TEST_ASSERT_EQUAL_STRING(R"(["5H","6H","4H","JD","9D"])", text(view(game, 1)["hand"]).c_str());
  seen = view(game);
  TEST_ASSERT_EQUAL_STRING("[2,1,0]", text(seen["drew"]).c_str());
  checkInts(seen["counts"], {5, 5, 5});
  TEST_ASSERT_EQUAL_STRING("play", seen["phase"]);
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());  // the bidder leads, not the dealer's left
}

void test_draw_order_skips_the_bidder() {
  Setup setup{4, 3, {"5C JC AH 2D 3D", "KS QS 7C 9D 10D", "2S 3S 4S 6S 7S", "2H 3H 4H 6H 7H"}};
  FortyFives game = setup.game();
  bidAll(game, "pass pass 20 pass");
  play(game, 2, "trump:S");
  for (int seat : {0, 1, 3, 2}) {
    TEST_ASSERT_EQUAL(seat, turn(game));
    TEST_ASSERT_TRUE(view(game)["drew"][seat].isNull());
    discard(game, seat == 2 ? "9S 8S 10S" : "");
    TEST_ASSERT_EQUAL(0, view(game)["drew"][seat].as<int>());
  }
  TEST_ASSERT_EQUAL(2, turn(game));  // the bidder leads
}

// --- Playing and scoring ---

// Seat 0 bids 20 with clubs, and wins three tricks and the best trump.
static Setup twoPlayer() { return {2, 1, {"5C JC AH 2D 3D", "KS QS 7C 9D 10D"}, "4H 5H 6H"}; }
static void playTwoPlayer(FortyFives& game, int bid) {
  bidAll(game, std::to_string(bid) + " pass");
  TEST_ASSERT_TRUE(play(game, 0, "trump:C"));
  discardAll(game, "| 4H 5H 6H");
  playAll(game, "5C 7C JC KS AH QS 2D");
  TEST_ASSERT_EQUAL(1, turn(game));
  playAll(game, "9D 10D 3D");  // seat 1 won with the 9, so leads
}

void test_bidder_makes_it() {
  FortyFives game = twoPlayer().game();
  playTwoPlayer(game, 20);
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("scored", seen["phase"]);
  checkInts(seen["tricks"], {3, 2});
  TEST_ASSERT_EQUAL_STRING(R"({"seat":0,"card":"5C"})", text(seen["best"]).c_str());
  checkInts(seen["result"]["taken"], {20, 10});
  checkInts(seen["result"]["change"], {20, 10});
  TEST_ASSERT_TRUE(seen["result"]["made"].as<bool>());
  checkInts(seen["scores"], {20, 10});
  TEST_ASSERT_TRUE(seen["turn"].isNull());

  // The deal passes left, and the summary stays until then.
  TEST_ASSERT_EQUAL(0, legal(game, 1).size());
  TEST_ASSERT_EQUAL_STRING(R"("deal")", legal(game, 0)[0].c_str());
  TEST_ASSERT_TRUE(play(game, 0, "deal"));
  seen = view(game);
  TEST_ASSERT_EQUAL(0, seen["dealer"].as<int>());
  TEST_ASSERT_EQUAL(1, seen["turn"].as<int>());
  checkInts(seen["scores"], {20, 10});
  checkInts(seen["last"], {20, 10});
  TEST_ASSERT_TRUE(seen["result"].isNull());
}

void test_bidder_is_set() {
  FortyFives game = twoPlayer().game();
  playTwoPlayer(game, 25);
  JsonDocument seen = view(game);
  checkInts(seen["result"]["taken"], {20, 10});
  checkInts(seen["result"]["change"], {-25, 10});
  TEST_ASSERT_FALSE(seen["result"]["made"].as<bool>());
  checkInts(seen["scores"], {-25, 10});
  play(game, 0, "deal");
  checkInts(view(game)["scores"], {-25, 10});  // below zero is fine
}

void test_no_trump_played() {
  // Nobody holds a club or the ace of hearts, and the bidder throws none in.
  Setup setup{2, 1, {"2S 3S 4S 6S 7S", "KD QD JD 10D 9D"}, "8S 9S 10S"};
  FortyFives game = setup.game();
  bidAll(game, "15 pass");
  play(game, 0, "trump:C");
  discardAll(game, "| 8S 9S 10S");
  playAll(game, "2S 9D 3S 10D 4S JD 6S QD 7S KD");
  JsonDocument seen = view(game);
  TEST_ASSERT_TRUE(seen["best"].isNull());
  checkInts(seen["result"]["taken"], {25, 0});  // 25 in all, with no bonus
  checkInts(seen["scores"], {25, 0});
}

// Partners score together, and the bidder leads.
void test_partnerships() {
  Setup setup{4, 3, {"5H 2S 3S 4S 6S", "7C 8C 9C 10C QC", "JH KH QH 10H 9H", "2D 3D 4D 5D 6D"}, "7S 8S 9S"};
  FortyFives game = setup.game();
  bidAll(game, "15 pass pass pass");
  play(game, 0, "trump:H");
  discardAll(game, "| | | 7S 8S 9S");
  TEST_ASSERT_EQUAL(0, turn(game));
  playAll(game, "5H 7C");
  // A trump was led, so seat 2 must play one, though not the jack: it can't be
  // held back from the 5.
  TEST_ASSERT_EQUAL_STRING(sorted(words(R"("JH" "KH" "QH" "10H" "9H")")).c_str(), sorted(legal(game, 2)).c_str());
  playAll(game, "9H 2D");
  playAll(game, "2S 8C JH 3D");
  TEST_ASSERT_EQUAL(2, turn(game));  // the partner won, so leads
  playAll(game, "KH 4D 3S 9C  QH 5D 4S 10C  10H 6D 6S QC");
  JsonDocument seen = view(game);
  TEST_ASSERT_EQUAL_STRING("scored", seen["phase"]);
  checkInts(seen["tricks"], {5, 0});
  checkInts(seen["result"]["change"], {30, 0});
  checkInts(seen["scores"], {30, 0});
  TEST_ASSERT_EQUAL(4, view(game)["lastTrick"]["cards"].size());
  TEST_ASSERT_EQUAL(2, view(game)["lastTrick"]["winner"].as<int>());
}

// --- Winning ---

// Seat 0 bids 15 with spades and is set; seat 1 takes 20 and seat 2 takes 10.
static FortyFives threePlayer(std::vector<int> scores) {
  Setup setup{3, 2, {"3D 4D 5D 6D 7D", "5S 2C 3C KH 2D", "JS 2H 3H 4H 6H"}, "8D 9D 10D"};
  setup.scores = scores;
  FortyFives game = setup.game();
  bidAll(game, "15 pass pass");
  play(game, 0, "trump:S");
  discardAll(game, "| | 3D 4D 5D");
  playAll(game, "10D 5S 2H  2C 3H 9D  3C 4H 8D  KH JS 7D  6H 6D 2D");
  checkInts(view(game)["result"]["change"], {-15, 20, 10});
  return game;
}

void test_highest_at_120_wins() {
  FortyFives game = threePlayer({0, 110, 115});
  checkInts(view(game)["scores"], {-15, 130, 125});
  TEST_ASSERT_TRUE(game.over());
  TEST_ASSERT_EQUAL(1, view(game)["winner"].as<int>());
  TEST_ASSERT_EQUAL(0, legal(game, 0).size());  // no more dealing
}

void test_tie_at_120_plays_on() {
  FortyFives game = threePlayer({0, 105, 115});
  checkInts(view(game)["scores"], {-15, 125, 125});
  TEST_ASSERT_FALSE(game.over());
  TEST_ASSERT_TRUE(view(game)["winner"].isNull());
  TEST_ASSERT_TRUE(play(game, 0, "deal"));
}

void test_bidder_goes_out_first() {
  Setup setup = twoPlayer();
  setup.scores = {100, 115};
  FortyFives game = setup.game();
  playTwoPlayer(game, 20);
  checkInts(view(game)["scores"], {120, 125});
  TEST_ASSERT_TRUE(game.over());
  TEST_ASSERT_EQUAL(0, view(game)["winner"].as<int>());

  // Set, the bidder can't go out, so the other player does.
  setup.scores = {115, 115};
  game = setup.game();
  playTwoPlayer(game, 25);
  checkInts(view(game)["scores"], {90, 125});
  TEST_ASSERT_EQUAL(1, view(game)["winner"].as<int>());

  // Only scores at the end of a hand count.
  setup.scores = {110, 115};
  game = setup.game();
  bidAll(game, "20 pass");
  play(game, 0, "trump:C");
  discardAll(game, "| 4H 5H 6H");
  playAll(game, "5C 7C JC KS AH QS");
  checkInts(view(game)["scores"], {110, 115});
  TEST_ASSERT_FALSE(game.over());
}

// --- Bad input ---

void test_rejects_bad_moves() {
  FortyFives game;
  game.start(2, 0, ctx);
  std::string before = text(saved(game));
  for (const char* json : {"null", "1", "\"\"", "{}", "[]", "true", "\"deal\"", "\"bid:10\"", "\"bid:35\"",
                           "\"bid:\"", "\"bid:015\"", "\"trump:S\"", "\"trump:X\"", "{\"discard\":0}",
                           "{\"discard\":0,\"x\":1}", "\"ZZ\"", "\"AH\""}) {
    for (int seat : {-1, 0, 1, 2, 4}) {
      TEST_ASSERT_FALSE_MESSAGE(act(game, seat, json), json);
    }
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), text(saved(game)).c_str());

  // In the draw: masks out of range, or the wrong type.
  game = twoPlayer().game();
  bidAll(game, "20 pass");
  play(game, 0, "trump:C");
  before = text(saved(game));
  for (const char* json : {"{\"discard\":-1}", "{\"discard\":32}", "{\"discard\":\"1\"}", "\"pass\""}) {
    TEST_ASSERT_FALSE_MESSAGE(act(game, 1, json), json);
    TEST_ASSERT_FALSE_MESSAGE(act(game, 0, "{\"discard\":7}"), json);  // not the bidder's turn yet
  }
  TEST_ASSERT_EQUAL_STRING(before.c_str(), text(saved(game)).c_str());
}

void test_restore_rejects_nonsense() {
  Setup setup = twoPlayer();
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
  for (const char* key : {"players", "scores", "last", "hadLast", "redealt", "dealer", "deck", "bids", "discards", "played"}) {
    rejects(key, [key](JsonDocument& d) { d.remove(key); });
    rejects(key, [key](JsonDocument& d) { d[key] = "x"; });
  }
  rejects("five players", [](JsonDocument& d) { d["players"] = 5; });
  rejects("one player", [](JsonDocument& d) { d["players"] = 1; });
  rejects("scores for three", [](JsonDocument& d) { d["players"] = 3; });
  rejects("odd score", [](JsonDocument& d) {
    d["scores"][0] = 7;
    d["hadLast"] = true;
  });
  rejects("score before any hand", [](JsonDocument& d) { d["scores"][0] = 5; });
  rejects("finished match", [](JsonDocument& d) {
    d["scores"][0] = 120;
    d["hadLast"] = true;
  });
  rejects("dealer", [](JsonDocument& d) { d["dealer"] = 2; });
  rejects("card twice", [](JsonDocument& d) { d["deck"][0] = d["deck"][1]; });
  rejects("short deck", [](JsonDocument& d) { d["deck"].remove(51); });
  rejects("unknown card", [](JsonDocument& d) { d["deck"][0] = "1S"; });
  rejects("low bid", [](JsonDocument& d) { d["bids"].add(10); });
  rejects("not outbid", [](JsonDocument& d) {
    d["bids"].add(20);
    d["bids"].add(20);
  });
  rejects("everyone passed", [](JsonDocument& d) {
    d["bids"].add(0);
    d["bids"].add(0);
  });
  rejects("trump before bidding", [](JsonDocument& d) { d["trump"] = "S"; });
  rejects("bad trump", [](JsonDocument& d) {
    d["bids"].add(20);
    d["bids"].add(0);
    d["trump"] = "X";
  });
  rejects("discard before trump", [](JsonDocument& d) { d["discards"].add<JsonArray>(); });
  rejects("discard not held", [](JsonDocument& d) {
    d["bids"].add(20);
    d["bids"].add(0);
    d["trump"] = "C";
    d["discards"].add<JsonArray>().add("5C");  // seat 1 draws first
  });
  rejects("bidder keeps 8", [](JsonDocument& d) {
    d["bids"].add(20);
    d["bids"].add(0);
    d["trump"] = "C";
    d["discards"].add<JsonArray>();
    d["discards"].add<JsonArray>();
  });
  rejects("illegal play", [](JsonDocument& d) {  // KS although 7C must follow the 5C
    d["bids"].add(20);
    d["bids"].add(0);
    d["trump"] = "C";
    d["discards"].add<JsonArray>();
    JsonArray mine = d["discards"].add<JsonArray>();
    for (const char* code : {"4H", "5H", "6H"}) mine.add(code);
    d["played"].add("5C");
    d["played"].add("KS");
  });
  rejects("played before the draw", [](JsonDocument& d) { d["played"].add("5C"); });
}

// --- Whole matches ---

// No view may name a card its viewer can't know: other hands, the kitty, the
// stock and every discard stay hidden. Played cards are open.
static void checkNothingLeaks(const FortyFives& game, int players) {
  JsonDocument state = saved(game);
  Strings played = strings(state["played"]);
  for (int viewer = kSpectator; viewer < players; viewer++) {
    JsonDocument seen = view(game, viewer);
    Strings mine = viewer >= 0 ? strings(seen["hand"]) : Strings{};
    std::string sent = text(seen);
    for (ff::Card c = 0; c < 52; c++) {
      std::string code = ff::cardCode(c);
      if (std::find(mine.begin(), mine.end(), code) != mine.end()) continue;
      if (std::find(played.begin(), played.end(), code) != played.end()) continue;
      TEST_ASSERT_TRUE_MESSAGE(sent.find("\"" + code + "\"") == std::string::npos, sent.c_str());
    }
  }
  TEST_ASSERT_TRUE(view(game, kSpectator)["hand"].isNull());
}

// Random matches, saved and restored before every move.
void test_random_matches() {
  int redeals = 0, sets = 0, noTrump = 0, bidderOut = 0, ties = 0;
  for (int round = 0; round < 300; round++) {
    int players = 2 + round % 3;
    FortyFives game;
    game.start(players, round % players, ctx);
    int steps = 0;
    while (!game.over()) {
      TEST_ASSERT_TRUE_MESSAGE(++steps < 20000, "the match never ends");
      std::string state = text(saved(game));
      JsonDocument doc;
      deserializeJson(doc, state);
      FortyFives copy;
      TEST_ASSERT_TRUE_MESSAGE(copy.restore(doc.as<JsonObjectConst>()), state.c_str());
      TEST_ASSERT_EQUAL_STRING(state.c_str(), text(saved(copy)).c_str());
      for (int viewer = kSpectator; viewer < players; viewer++) {
        TEST_ASSERT_EQUAL_STRING(text(view(game, viewer)).c_str(), text(view(copy, viewer)).c_str());
      }
      game = copy;
      checkNothingLeaks(game, players);

      // Only one player has anything to do at a time.
      JsonDocument before = view(game);
      int mover = -1;
      for (int seat = 0; seat < players; seat++) {
        if (legalJson(game, seat).size() == 0) continue;
        TEST_ASSERT_EQUAL_MESSAGE(-1, mover, state.c_str());
        mover = seat;
      }
      TEST_ASSERT_TRUE_MESSAGE(mover >= 0, state.c_str());
      // Random bids of 25 or 30 are set so often that scores sink for ever, so
      // bids are a pass or the lowest bid allowed.
      JsonDocument options = legalJson(game, mover);
      size_t pick = rng() % options.size();
      if (before["phase"] == "bid") pick = options.size() > 1 ? rng() % 2 : 0;
      JsonVariantConst move = options[pick];
      TEST_ASSERT_TRUE_MESSAGE(game.apply(mover, move, ctx), text(move).c_str());

      JsonDocument seen = view(game);
      redeals += seen["redealt"] && !before["redealt"];
      if (seen["phase"] == "scored") {
        int sides = seen["sides"], sum = 0, bidSide = seen["bidder"].as<int>() % sides;
        for (int side = 0; side < sides; side++) {
          int taken = seen["result"]["taken"][side], change = seen["result"]["change"][side];
          sum += taken;
          int expected = side != bidSide ? taken : taken >= seen["bid"].as<int>() ? taken : -seen["bid"].as<int>();
          TEST_ASSERT_EQUAL(expected, change);
          TEST_ASSERT_EQUAL(before["scores"][side].as<int>() + change, seen["scores"][side].as<int>());
        }
        TEST_ASSERT_EQUAL(seen["best"].isNull() ? 25 : 30, sum);
        noTrump += seen["best"].isNull();
        sets += !seen["result"]["made"];

        int top = -1000, atTop = 0;
        for (int side = 0; side < sides; side++) {
          int score = seen["scores"][side];
          if (score > top) top = score, atTop = 0;
          atTop += score == top;
        }
        bool bidderWins = seen["result"]["made"] && seen["scores"][bidSide].as<int>() >= 120;
        TEST_ASSERT_EQUAL(bidderWins || (top >= 120 && atTop == 1), game.over());
        if (bidderWins) {
          TEST_ASSERT_EQUAL(bidSide, seen["winner"].as<int>());
          bidderOut += seen["scores"][bidSide].as<int>() < top;
        }
        ties += !game.over() && top >= 120;
      }
    }
    JsonDocument doc = saved(game);
    FortyFives finished;
    TEST_ASSERT_TRUE(finished.restore(doc.as<JsonObjectConst>()));
    TEST_ASSERT_TRUE(finished.over());
  }
  std::string message = std::to_string(redeals) + " redeals, " + std::to_string(sets) + " sets, " +
                        std::to_string(noTrump) + " without a trump, " + std::to_string(bidderOut) +
                        " bidders out from behind, " + std::to_string(ties) + " ties";
  TEST_MESSAGE(message.c_str());
  // The rare cases really came up. A bidder going out from behind and a tie
  // at 120 are too rare here, so they have tests of their own.
  TEST_ASSERT_TRUE(redeals > 100);
  TEST_ASSERT_TRUE(sets > 100);
  TEST_ASSERT_TRUE(noTrump > 10);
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
  hub->message(1, "{\"t\":\"start\",\"v\":" + text(host.last(1, "room")["v"]) + "}");
  TEST_ASSERT_EQUAL_STRING("playing", host.last(1, "room")["state"]);

  for (int step = 0; step < 60; step++) {
    if (step == 7 || step == 20) boot();
    JsonDocument rooms[4];
    for (uint32_t id = 1; id <= 3; id++) rooms[id] = host.last(id, "room");
    TEST_ASSERT_TRUE(rooms[3]["you"].isNull());
    TEST_ASSERT_EQUAL(0, rooms[3]["legal"].size());
    for (uint32_t owner : {1, 2}) {
      for (const auto& code : strings(rooms[owner]["view"]["hand"])) {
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
    act["move"] = rooms[id]["legal"][rooms[id]["legal"].size() - 1];  // bid 30, so nobody passes it out
    host.sent.clear();
    hub->message(id, text(act));
    TEST_ASSERT_TRUE(host.last(id, "error").isNull());
  }
}

// --- Bots ---

static std::string botChoice(FortyFives& game) {
  int seat = turn(game);
  JsonDocument options = legalJson(game, seat), seen = view(game, seat);
  size_t choice = game.bot()(seat, seen.as<JsonObjectConst>(), options.as<JsonArrayConst>(), ctx);
  TEST_ASSERT_TRUE(choice < options.size());
  return text(options[choice]);
}

void test_bot_choices() {
  // Bids what its best suit is worth.
  auto bids = [](const char* hand) {
    FortyFives game = Setup{2, 1, {hand, "2H 3H 4H 6H 7H"}}.game();
    return botChoice(game);
  };
  TEST_ASSERT_EQUAL_STRING(R"("pass")", bids("2S 3D 4C 6S 7D").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("bid:15")", bids("5C JC 2D 3S 4S").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("bid:20")", bids("5C JC AH 2D 3S").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("bid:25")", bids("5C JC AH AC KC").c_str());

  // Names that suit, and keeps its trumps and kings.
  FortyFives game = Setup{2, 1, {"5D JD 2S KH 3C", "2H 3H 4H 6H 7H"}, "AD 8S 9S"}.game();
  bidAll(game, "15 pass");
  TEST_ASSERT_EQUAL_STRING(R"("trump:D")", botChoice(game).c_str());
  play(game, 0, "trump:D");
  discard(game, "");
  std::string choice = botChoice(game);
  TEST_ASSERT_TRUE(act(game, 0, choice));
  Strings hand = strings(view(game, 0)["hand"]);
  TEST_ASSERT_EQUAL(5, hand.size());
  for (const char* code : {"5D", "JD", "AD", "KH"}) {
    TEST_ASSERT_TRUE_MESSAGE(std::find(hand.begin(), hand.end(), code) != hand.end(), code);
  }

  // Takes the trick as cheaply as it can, or throws its weakest card away,
  // and leaves a trick its partner is winning.
  auto plays = [](Strings hands, const char* before) {
    FortyFives game = Setup{static_cast<int>(hands.size()), static_cast<int>(hands.size()) - 1, hands}.game();
    std::string bids = "15";
    for (size_t i = 1; i < hands.size(); i++) bids += " pass";
    bidAll(game, bids);
    play(game, 0, "trump:C");
    discardAll(game, std::string(hands.size() - 1, '|') + " 10S 9S 8S");
    playAll(game, before);
    return botChoice(game);
  };
  TEST_ASSERT_EQUAL_STRING(R"("QS")", plays({"JS 2S 3D 4D 6D", "KS QS 5C 9D 10D"}, "JS").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("7C")", plays({"KS 2S 3D 4D 6D", "7C 5C KH 9H 10H"}, "KS").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("AD")", plays({"KS 2S 3D 4D 6D", "AD KH QH JH 10D"}, "KS").c_str());
  // Leads a top trump, or else its best plain card.
  TEST_ASSERT_EQUAL_STRING(R"("JC")", plays({"JC 2C KS 4D 6D", "QS 7C 8D 9D 10D"}, "").c_str());
  TEST_ASSERT_EQUAL_STRING(R"("KS")", plays({"AC 2C KS 4D 6D", "QS 7C 8D 9D 10D"}, "").c_str());
  // Seat 2's partner, seat 0, is winning with the king: it throws its weakest.
  TEST_ASSERT_EQUAL_STRING(R"("2D")",
                           plays({"KS 2H 3H 4H 6H", "QS 7H 8H 9H 10H", "5C 9C 2D QD KD", "2S 3S 4S 6S 7S"}, "KS QS").c_str());
  // But takes it from the other side.
  TEST_ASSERT_EQUAL_STRING(R"("9C")",
                           plays({"QS 2H 3H 4H 6H", "KS 7H 8H 9H 10H", "5C 9C 2D QD KD", "2S 3S 4S 6S 7S"}, "QS KS").c_str());
}

void test_bot_matches() {
  for (int players : {2, 4}) {
    int wins = 0;
    for (int round = 0; round < 500; round++) {
      FortyFives game;
      game.start(players, round % players, ctx);
      int steps = 0;
      while (!game.over()) {
        TEST_ASSERT_TRUE_MESSAGE(++steps < 20000, "the match never ends");
        bool moved = false;
        for (int seat = 0; seat < players && !moved; seat++) {
          moved = seat % 2 == 0 ? botMove(game, seat, ctx) : randomMove(game, seat, ctx);
        }
        TEST_ASSERT_TRUE(moved);
      }
      wins += view(game)["winner"] == 0;
    }
    std::string message = std::to_string(players) + " players: won " + std::to_string(wins) + " of 500 against random play";
    TEST_MESSAGE(message.c_str());
    TEST_ASSERT_TRUE(wins > 450);
  }

  // Bots against bots finish too.
  for (int players = 2; players <= 4; players++) {
    FortyFives game;
    game.start(players, 0, ctx);
    for (int steps = 0; !game.over(); steps++) {
      TEST_ASSERT_TRUE_MESSAGE(steps < 20000, "the match never ends");
      bool moved = false;
      for (int seat = 0; seat < players && !moved; seat++) moved = botMove(game, seat, ctx);
      TEST_ASSERT_TRUE(moved);
    }
  }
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
  RUN_TEST(test_bidding_must_outbid);
  RUN_TEST(test_everyone_passes);
  RUN_TEST(test_bidder_takes_the_kitty);
  RUN_TEST(test_draw_order_skips_the_bidder);
  RUN_TEST(test_bidder_makes_it);
  RUN_TEST(test_bidder_is_set);
  RUN_TEST(test_no_trump_played);
  RUN_TEST(test_partnerships);
  RUN_TEST(test_highest_at_120_wins);
  RUN_TEST(test_tie_at_120_plays_on);
  RUN_TEST(test_bidder_goes_out_first);
  RUN_TEST(test_rejects_bad_moves);
  RUN_TEST(test_restore_rejects_nonsense);
  RUN_TEST(test_random_matches);
  RUN_TEST(test_hub_keeps_hands_apart);
  RUN_TEST(test_bot_choices);
  RUN_TEST(test_bot_matches);
  return UNITY_END();
}
