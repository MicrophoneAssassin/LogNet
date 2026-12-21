#include "games/cribbage.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

using cards::Card;

namespace {

constexpr const char* kPhases[] = {"discard", "play", "scored"};

void addCards(const std::vector<Card>& list, JsonArray out) {
  for (Card card : list) out.add(cards::cardCode(card));
}

bool readCards(JsonVariantConst in, std::vector<Card>& list) {
  if (!in.is<JsonArrayConst>()) return false;
  for (JsonVariantConst item : in.as<JsonArrayConst>()) {
    Card card = cards::parseCard(item | "");
    if (card == cards::kNoCard) return false;
    list.push_back(card);
  }
  return true;
}

bool readPair(JsonVariantConst in, int* out) {
  if (!in.is<JsonArrayConst>() || in.size() != 2 || !in[0].is<int>() || !in[1].is<int>()) return false;
  out[0] = in[0];
  out[1] = in[1];
  return true;
}

void addIntOrNull(JsonObject out, const char* key, int value) {
  if (value < 0) {
    out[key] = nullptr;
  } else {
    out[key] = value;
  }
}

bool byRank(Card a, Card b) {
  return crib::rankOf(a) != crib::rankOf(b) ? crib::rankOf(a) < crib::rankOf(b) : a < b;
}

bool holds(const std::vector<Card>& list, Card card) {
  return std::find(list.begin(), list.end(), card) != list.end();
}

// --- The bot ---

std::vector<Card> cardsOf(JsonVariantConst list) {
  std::vector<Card> found;
  readCards(list, found);
  return found;
}

// Roughly what two cards are worth to whoever has the crib.
double cribWorth(Card a, Card b) {
  int gap = std::abs(crib::rankOf(a) - crib::rankOf(b));
  double worth = 0;
  if (gap == 0) worth += 2;
  if (gap == 1) worth += 0.8;
  if (gap == 2) worth += 0.4;
  if (crib::valueOf(a) + crib::valueOf(b) == 15) worth += 2;
  worth += (crib::rankOf(a) == 5) + (crib::rankOf(b) == 5);  // so many cards count ten
  return worth;
}

// Keeps the four cards that count most, averaged over every starter.
size_t chooseCrib(const std::vector<Card>& hand, bool dealer, JsonArrayConst legal, GameContext& ctx) {
  size_t best = 0, ties = 0;
  double most = -100;
  for (size_t i = 0; i < legal.size(); i++) {
    int mask = legal[i]["crib"];
    std::vector<Card> keep, lose;
    for (size_t c = 0; c < hand.size(); c++) (mask >> c & 1 ? lose : keep).push_back(hand[c]);
    int total = 0;
    for (Card starter = 0; starter < 52; starter++) {
      if (!holds(hand, starter)) total += crib::countHand(keep, starter, false).total();
    }
    double worth = total / 46.0 + (dealer ? 1 : -1) * cribWorth(lose[0], lose[1]);
    if (worth > most + 1e-9) {
      most = worth;
      ties = 0;
    } else if (worth < most - 1e-9) {
      continue;
    }
    if (ctx.next() % ++ties == 0) best = i;
  }
  return best;
}

// Takes what points it can, less what the reply is likely to score. It only
// thinks one card ahead, and never guesses what the other hand holds.
size_t chooseCard(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  int left[14] = {};  // cards not seen yet, by rank
  for (int rank = 1; rank <= 13; rank++) left[rank] = 4;
  auto see = [&left](Card card) { left[crib::rankOf(card)]--; };
  for (Card card : cardsOf(view["hand"])) see(card);
  for (Card card : cardsOf(view["thrown"])) see(card);
  see(cards::parseCard(view["starter"] | "AS"));
  std::vector<Card> pile;
  size_t index = 0, start = view["pile"];
  for (JsonVariantConst item : view["played"].as<JsonArrayConst>()) {
    Card card = cards::parseCard(item["card"] | "AS");
    see(card);
    if (index++ >= start) pile.push_back(card);
  }
  int unseen = 0;
  for (int number : left) unseen += number;
  int count = view["count"], theirs = view["counts"][1 - seat];

  size_t best = 0, ties = 0;
  double most = -100;
  for (size_t i = 0; i < legal.size(); i++) {
    Card card = cards::parseCard(legal[i] | "AS");
    std::vector<Card> after = pile;
    after.push_back(card);
    int now = count + crib::valueOf(card);
    double worth = crib::pegPoints(after).total();
    if (now < Cribbage::kLimit) {
      double danger = 0;
      after.push_back(0);
      for (int rank = 1; rank <= 13; rank++) {
        after.back() = rank - 1;
        if (now + crib::valueOf(after.back()) > Cribbage::kLimit) continue;
        double chance = std::min(1.0, static_cast<double>(left[rank]) * theirs / unseen);
        danger += chance * crib::pegPoints(after).total();
      }
      worth -= 0.7 * danger;
    }
    worth += 0.03 * crib::valueOf(card);  // small cards are useful near 31
    if (worth > most + 1e-9) {
      most = worth;
      ties = 0;
    } else if (worth < most - 1e-9) {
      continue;
    }
    if (ctx.next() % ++ties == 0) best = i;
  }
  return best;
}

size_t chooseMove(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  std::string phase = view["phase"] | "";
  if (phase == "discard") return chooseCrib(cardsOf(view["hand"]), view["dealer"] == seat, legal, ctx);
  if (phase == "play") return chooseCard(seat, view, legal, ctx);
  return 0;  // "deal"
}

}  // namespace

Bot Cribbage::bot() const { return chooseMove; }

uint32_t Cribbage::botPauseMs() const {
  if (phase() == Scored) return 10000;  // time to read the counts
  // Or to see how a pile ended.
  if (phase() == Play && !played_.empty() && pile_ == played_.size()) return 2500;
  return 1200;
}

void Cribbage::start(int, int starter, GameContext& ctx) {
  for (int seat = 0; seat < 2; seat++) base_[seat] = baseBack_[seat] = 0;
  shuffle(ctx);
  deal(1 - starter);
}

void Cribbage::shuffle(GameContext& ctx) {
  for (int i = 0; i < 52; i++) deck_[i] = i;
  for (uint32_t i = 51; i > 0; i--) std::swap(deck_[i], deck_[ctx.next() % (i + 1)]);
}

void Cribbage::deal(int dealer) {
  dealer_ = dealer;
  for (int seat = 0; seat < 2; seat++) {
    score_[seat] = base_[seat];
    back_[seat] = baseBack_[seat];
    thrown_[seat].clear();
    kept_[seat].clear();
    hands_[seat].clear();
  }
  for (int i = 0; i < 2 * kDealt; i++) hands_[(dealer + 1 + i) % 2].push_back(deck_[i]);
  for (auto& hand : hands_) std::sort(hand.begin(), hand.end(), byRank);
  played_.clear();
  counted_.clear();
  pile_ = 0;
  turn_ = -1;
}

Cribbage::Phase Cribbage::phase() const {
  if (thrown_[0].empty() || thrown_[1].empty()) return Discard;
  return played_.size() == 2 * kHand ? Scored : Play;
}

int Cribbage::winner() const {
  for (int seat = 0; seat < 2; seat++) {
    if (score_[seat] >= kTarget) return seat;
  }
  return -1;
}

// Nobody scores after the game is won.
void Cribbage::award(int seat, int points) {
  if (points == 0 || over()) return;
  back_[seat] = score_[seat];
  score_[seat] = std::min(score_[seat] + points, kTarget);
}

bool Cribbage::canPlay(int seat) const {
  return std::any_of(hands_[seat].begin(), hands_[seat].end(),
                     [this](Card card) { return count() + crib::valueOf(card) <= kLimit; });
}

std::vector<Card> Cribbage::cribCards() const {
  std::vector<Card> all = thrown_[0];
  all.insert(all.end(), thrown_[1].begin(), thrown_[1].end());
  std::sort(all.begin(), all.end(), byRank);
  return all;
}

bool Cribbage::doCrib(int seat, const std::vector<Card>& two) {
  if (over() || !thrown_[seat].empty() || two.size() != 2 || two[0] == two[1]) return false;
  auto& hand = hands_[seat];
  if (!holds(hand, two[0]) || !holds(hand, two[1])) return false;
  for (Card card : two) hand.erase(std::find(hand.begin(), hand.end(), card));
  thrown_[seat] = two;
  kept_[seat] = hand;
  if (!thrown_[1 - seat].empty()) {
    turn_ = 1 - dealer_;
    if (crib::rankOf(starterCard()) == 11) award(dealer_, 2);  // his heels
  }
  return true;
}

bool Cribbage::doPlay(int seat, Card card) {
  if (over() || phase() != Play || seat != turn_) return false;
  auto& hand = hands_[seat];
  int now = count() + crib::valueOf(card);
  if (!holds(hand, card) || now > kLimit) return false;
  hand.erase(std::find(hand.begin(), hand.end(), card));

  std::vector<Card> pile;
  for (size_t i = pile_; i < played_.size(); i++) pile.push_back(played_[i].card);
  pile.push_back(card);
  played_.push_back({seat, card, now, crib::pegPoints(pile), 0});

  int other = 1 - seat;
  if (now < kLimit && canPlay(other)) {
    turn_ = other;
  } else if (now < kLimit && canPlay(seat)) {
    turn_ = seat;  // the other player says go
  } else {
    if (now < kLimit) played_.back().last = 1;
    pile_ = played_.size();
    turn_ = hands_[other].empty() ? seat : other;
  }
  award(seat, played_.back().peg.total() + played_.back().last);
  if (phase() == Scored) {
    turn_ = -1;
    countHands();
  }
  return true;
}

// The dealer counts second, and the crib last, so the first to 121 is clear.
void Cribbage::countHands() {
  auto add = [this](int seat, const std::vector<Card>& four, bool isCrib) {
    if (over()) return;
    counted_.push_back({seat, isCrib, crib::countHand(four, starterCard(), isCrib)});
    award(seat, counted_.back().count.total());
  };
  add(1 - dealer_, kept_[1 - dealer_], false);
  add(dealer_, kept_[dealer_], false);
  add(dealer_, cribCards(), true);
}

void Cribbage::legalMoves(int seat, JsonArray out) const {
  if (seat < 0 || seat > 1 || over()) return;
  switch (phase()) {
    case Discard:
      if (!thrown_[seat].empty()) return;
      for (int a = 0; a < kDealt; a++) {
        for (int b = a + 1; b < kDealt; b++) out.add<JsonObject>()["crib"] = 1 << a | 1 << b;
      }
      break;
    case Play:
      if (seat != turn_) return;
      for (Card card : hands_[seat]) {
        if (count() + crib::valueOf(card) <= kLimit) out.add(cards::cardCode(card));
      }
      break;
    case Scored:
      if (seat != dealer_) out.add("deal");  // the deal changes hands
  }
}

bool Cribbage::apply(int seat, JsonVariantConst in, GameContext& ctx) {
  if (seat < 0 || seat > 1 || over()) return false;
  if (in.is<JsonObjectConst>()) {
    if (in.size() != 1 || !in["crib"].is<int>() || !thrown_[seat].empty()) return false;
    int mask = in["crib"];
    if (mask < 0 || mask >= 1 << kDealt) return false;
    std::vector<Card> two;
    for (int i = 0; i < kDealt; i++) {
      if (mask >> i & 1) two.push_back(hands_[seat][i]);
    }
    return doCrib(seat, two);
  }
  if (!in.is<const char*>()) return false;
  std::string move = in.as<std::string>();
  if (move == "deal") {
    if (phase() != Scored || seat == dealer_) return false;
    for (int i = 0; i < 2; i++) {
      base_[i] = score_[i];
      baseBack_[i] = back_[i];
    }
    shuffle(ctx);
    deal(seat);
    return true;
  }
  Card card = cards::parseCard(move);
  return card != cards::kNoCard && doPlay(seat, card);
}

void Cribbage::view(int viewer, JsonObject out) const {
  Phase now = phase();
  out["phase"] = kPhases[now];
  out["dealer"] = dealer_;
  addIntOrNull(out, "turn", over() ? -1 : turn_);  // null while both throw to the crib
  addIntOrNull(out, "winner", winner());
  JsonArray scores = out["scores"].to<JsonArray>();
  JsonArray back = out["back"].to<JsonArray>();
  JsonArray counts = out["counts"].to<JsonArray>();
  JsonArray ready = out["ready"].to<JsonArray>();
  for (int seat = 0; seat < 2; seat++) {
    scores.add(score_[seat]);
    back.add(back_[seat]);
    counts.add(hands_[seat].size());
    ready.add(!thrown_[seat].empty());
  }
  if (now == Discard) {
    out["starter"] = nullptr;
  } else {
    out["starter"] = cards::cardCode(starterCard());
  }

  // Only this player's own cards.
  if (viewer == 0 || viewer == 1) {
    addCards(hands_[viewer], out["hand"].to<JsonArray>());
    addCards(thrown_[viewer], out["thrown"].to<JsonArray>());
  }

  out["count"] = count();
  out["pile"] = pile_;
  JsonArray played = out["played"].to<JsonArray>();
  for (const Played& item : played_) {
    JsonObject one = played.add<JsonObject>();
    one["seat"] = item.seat;
    one["card"] = cards::cardCode(item.card);
    one["count"] = item.count;
    one["fifteen"] = item.peg.fifteen;
    one["thirtyOne"] = item.peg.thirtyOne;
    one["pairs"] = item.peg.pairs;
    one["run"] = item.peg.run;
    one["last"] = item.last;
  }

  JsonArray counted = out["counted"].to<JsonArray>();
  for (const Counted& item : counted_) {
    JsonObject one = counted.add<JsonObject>();
    one["seat"] = item.seat;
    one["crib"] = item.isCrib;
    addCards(item.isCrib ? cribCards() : kept_[item.seat], one["cards"].to<JsonArray>());
    one["fifteens"] = item.count.fifteens;
    one["pairs"] = item.count.pairs;
    one["runs"] = item.count.runs;
    one["flush"] = item.count.flush;
    one["nobs"] = item.count.nobs;
    one["total"] = item.count.total();
  }
}

void Cribbage::save(JsonObject out) const {
  out["dealer"] = dealer_;
  JsonArray scores = out["scores"].to<JsonArray>();
  JsonArray back = out["back"].to<JsonArray>();
  JsonArray thrown = out["thrown"].to<JsonArray>();
  for (int seat = 0; seat < 2; seat++) {
    scores.add(base_[seat]);
    back.add(baseBack_[seat]);
    addCards(thrown_[seat], thrown.add<JsonArray>());
  }
  addCards(std::vector<Card>(deck_, deck_ + 52), out["deck"].to<JsonArray>());
  JsonArray played = out["played"].to<JsonArray>();
  for (const Played& item : played_) played.add(cards::cardCode(item.card));
}

// Deals the saved deck again and replays every choice, which shows that each
// one was legal.
bool Cribbage::restore(JsonObjectConst in) {
  Cribbage game;
  if (!in["dealer"].is<int>() || !readPair(in["scores"], game.base_) || !readPair(in["back"], game.baseBack_)) return false;
  int dealer = in["dealer"];
  if (dealer < 0 || dealer > 1) return false;
  for (int seat = 0; seat < 2; seat++) {
    int score = game.base_[seat], back = game.baseBack_[seat];
    if (score < 0 || score >= kTarget || back < 0 || (score ? back >= score : back != 0)) return false;
  }

  std::vector<Card> deck;
  if (!readCards(in["deck"], deck) || deck.size() != 52) return false;
  bool seen[52] = {};
  for (int i = 0; i < 52; i++) {
    if (seen[deck[i]]) return false;
    seen[deck[i]] = true;
    game.deck_[i] = deck[i];
  }
  game.deal(dealer);

  if (!in["thrown"].is<JsonArrayConst>() || in["thrown"].size() != 2) return false;
  for (int seat = 0; seat < 2; seat++) {
    std::vector<Card> two;
    if (!readCards(in["thrown"][seat], two)) return false;
    if (!two.empty() && !game.doCrib(seat, two)) return false;
  }
  std::vector<Card> played;
  if (!readCards(in["played"], played)) return false;
  for (Card card : played) {
    if (!game.doPlay(game.turn_, card)) return false;
  }
  *this = std::move(game);
  return true;
}
