#include "games/forty_fives.h"

#include <algorithm>
#include <utility>

using ff::Card;

namespace {

void addCards(const std::vector<Card>& cards, JsonArray out) {
  for (Card card : cards) out.add(ff::cardCode(card));
}

bool readCards(JsonVariantConst in, std::vector<Card>& cards) {
  if (!in.is<JsonArrayConst>()) return false;
  for (JsonVariantConst item : in.as<JsonArrayConst>()) {
    Card card = ff::parseCard(item | "");
    if (card == ff::kNoCard) return false;
    cards.push_back(card);
  }
  return true;
}

template <typename T>
bool readPair(JsonVariantConst in, T (&pair)[2]) {
  if (in.size() != 2 || !in[0].is<T>() || !in[1].is<T>()) return false;
  pair[0] = in[0];
  pair[1] = in[1];
  return true;
}

void addSeat(JsonObject out, const char* key, int seat) {
  if (seat < 0) {
    out[key] = nullptr;
  } else {
    out[key] = seat;
  }
}

template <typename T>
void addPair(JsonObject out, const char* key, T first, T second) {
  JsonArray pair = out[key].to<JsonArray>();
  pair.add(first);
  pair.add(second);
}

// Takes every trick it can as cheaply as it can, and throws away its weakest
// card when it can't.
size_t chooseMove(int, JsonObjectConst view, JsonArrayConst legal, GameContext&) {
  Card turnUp = ff::parseCard(view["turnUp"] | "");
  Card led = ff::parseCard(view["led"]["card"] | "");
  ff::Suit trump = ff::suitOf(turnUp);

  int ready = -1, weakest = -1, cheapestWinner = -1, bestTrump = -1, bestPlain = -1;
  auto cardAt = [&](int i) {
    std::string move = legal[i] | "";
    return ff::parseCard(move.compare(0, 4, "rob:") == 0 ? move.substr(4) : move);
  };
  auto strengthAt = [&](int i) { return ff::strength(cardAt(i), trump); };
  for (int i = 0; i < static_cast<int>(legal.size()); i++) {
    Card card = cardAt(i);
    if (card == ff::kNoCard) {  // "ready" or "deal"
      ready = i;
      continue;
    }
    int strength = strengthAt(i);
    if (weakest < 0 || strength < strengthAt(weakest)) weakest = i;
    if (led != ff::kNoCard && ff::beats(card, led, trump) &&
        (cheapestWinner < 0 || strength < strengthAt(cheapestWinner))) {
      cheapestWinner = i;
    }
    int& best = ff::isTrump(card, trump) ? bestTrump : bestPlain;
    if (best < 0 || strength > strengthAt(best)) best = i;
  }

  if (ready >= 0) {
    bool rob = weakest >= 0 && strengthAt(weakest) < ff::strength(turnUp, trump);
    return rob ? weakest : ready;
  }
  if (led != ff::kNoCard) return cheapestWinner >= 0 ? cheapestWinner : weakest;
  // Lead one of the top three trumps, or else keep trumps for taking tricks.
  bool strong = bestTrump >= 0 && strengthAt(bestTrump) >= ff::strength(ff::aceOf(ff::Hearts), trump);
  return strong || bestPlain < 0 ? bestTrump : bestPlain;
}

}  // namespace

Bot FortyFives::bot() const { return chooseMove; }

uint32_t FortyFives::botPauseMs() const {
  if (handDone()) return 8000;  // time to read the summary
  return !played_.empty() && played_.size() % 2 == 0 ? 2000 : 1000;  // or to see who won the trick
}

void FortyFives::start(int, int starter, GameContext& ctx) {
  for (int seat : {0, 1}) scores_[seat] = lastPoints_[seat] = 0;
  deal(1 - starter, ctx);  // the player who didn't deal leads
}

void FortyFives::deal(int dealer, GameContext& ctx) {
  std::vector<Card> deck(52);
  for (int i = 0; i < 52; i++) deck[i] = i;
  for (uint32_t i = 51; i > 0; i--) std::swap(deck[i], deck[ctx.next() % (i + 1)]);

  dealer_ = dealer;
  robber_ = -1;
  played_.clear();
  for (int seat : {0, 1}) {
    hands_[seat].clear();
    ready_[seat] = false;
  }
  auto next = deck.begin();
  for (int count : {3, 2}) {
    for (int seat : {1 - dealer, dealer}) {
      hands_[seat].insert(hands_[seat].end(), next, next + count);
      next += count;
    }
  }
  turnUp_ = *next;
}

bool FortyFives::holds(int seat, Card card) const {
  const auto& hand = hands_[seat];
  return std::find(hand.begin(), hand.end(), card) != hand.end();
}

bool FortyFives::mayRob(int seat) const {
  Card ace = ff::aceOf(trump());
  return turnUp_ == ace ? seat == dealer_ : holds(seat, ace);
}

int FortyFives::trickLeader(int trick) const {
  return trick == 0 ? 1 - dealer_ : trickWinner(trick - 1);
}

int FortyFives::trickWinner(int trick) const {
  int leader = trickLeader(trick);
  return ff::beats(played_[trick * 2 + 1], played_[trick * 2], trump()) ? 1 - leader : leader;
}

int FortyFives::playerOf(int index) const {
  int leader = trickLeader(index / 2);
  return index % 2 ? 1 - leader : leader;
}

int FortyFives::tricksWon(int seat) const {
  int won = 0;
  for (size_t trick = 0; trick < played_.size() / 2; trick++) won += trickWinner(trick) == seat;
  return won;
}

int FortyFives::bestTrump() const {
  int best = -1;
  for (size_t i = 0; i < played_.size(); i++) {
    if (!ff::isTrump(played_[i], trump())) continue;
    if (best < 0 || ff::strength(played_[i], trump()) > ff::strength(played_[best], trump())) {
      best = i;
    }
  }
  return best;
}

// The best trump always wins its trick, so whoever played it gets the bonus.
int FortyFives::points(int seat) const {
  int best = bestTrump();
  bool bonus = best >= 0 && playerOf(best) == seat;
  return (tricksWon(seat) + bonus) * kTrick;
}

int FortyFives::winner() const {
  if (!handDone()) return -1;
  int a = score(0), b = score(1);
  if (a == b || std::max(a, b) < kTarget) return -1;
  return a > b ? 0 : 1;
}

std::vector<std::string> FortyFives::moves(int seat) const {
  std::vector<std::string> list;
  if ((seat != 0 && seat != 1) || over()) return list;
  if (handDone()) {
    if (seat != dealer_) list.push_back("deal");  // the deal alternates
  } else if (!bothReady()) {
    if (ready_[seat]) return list;
    list.push_back("ready");
    if (!mayRob(seat)) return list;
    for (Card card : hands_[seat]) {
      if (card != ff::aceOf(trump())) list.push_back("rob:" + ff::cardCode(card));
    }
  } else if (seat == turn()) {
    Card led = played_.size() % 2 ? played_.back() : ff::kNoCard;
    for (Card card : ff::playable(hands_[seat], led, trump())) list.push_back(ff::cardCode(card));
  }
  return list;
}

void FortyFives::legalMoves(int seat, JsonArray out) const {
  for (const std::string& move : moves(seat)) out.add(move);
}

bool FortyFives::apply(int seat, JsonVariantConst in, GameContext& ctx) {
  std::string move = in | "";
  std::vector<std::string> legal = moves(seat);
  if (std::find(legal.begin(), legal.end(), move) == legal.end()) return false;

  auto& hand = hands_[seat];
  if (move == "ready") {
    ready_[seat] = true;
  } else if (move == "deal") {
    for (int i : {0, 1}) {
      lastPoints_[i] = points(i);
      scores_[i] += lastPoints_[i];
    }
    deal(1 - dealer_, ctx);
  } else if (move.compare(0, 4, "rob:") == 0) {
    *std::find(hand.begin(), hand.end(), ff::parseCard(move.substr(4))) = turnUp_;
    robber_ = seat;
    ready_[seat] = true;
  } else {
    Card card = ff::parseCard(move);
    hand.erase(std::find(hand.begin(), hand.end(), card));
    played_.push_back(card);
  }
  return true;
}

void FortyFives::view(int viewer, JsonObject out) const {
  out["phase"] = handDone() ? "scored" : bothReady() ? "play" : "ready";
  out["dealer"] = dealer_;
  out["trump"] = std::string(1, ff::suitLetter(trump()));
  out["turnUp"] = ff::cardCode(turnUp_);
  addSeat(out, "robber", robber_);  // taking the turned-up card is done in the open
  addPair(out, "ready", ready_[0], ready_[1]);
  addPair(out, "scores", score(0), score(1));
  addPair(out, "tricks", tricksWon(0), tricksWon(1));
  addSeat(out, "turn", bothReady() && !handDone() ? turn() : -1);
  addSeat(out, "winner", winner());

  // Only this player's own cards: trumps first, then by suit, strongest first.
  if (viewer == 0 || viewer == 1) {
    std::vector<Card> hand = hands_[viewer];
    std::sort(hand.begin(), hand.end(), [this](Card a, Card b) {
      bool trumpA = ff::isTrump(a, trump()), trumpB = ff::isTrump(b, trump());
      if (trumpA != trumpB) return trumpA;
      if (!trumpA && ff::suitOf(a) != ff::suitOf(b)) return ff::suitOf(a) < ff::suitOf(b);
      return ff::strength(a, trump()) > ff::strength(b, trump());
    });
    addCards(hand, out["hand"].to<JsonArray>());
  }

  auto addPlayed = [this](JsonObject to, int index) {
    to["seat"] = playerOf(index);
    to["card"] = ff::cardCode(played_[index]);
  };
  int finished = static_cast<int>(played_.size()) / 2;
  if (played_.size() % 2) {
    addPlayed(out["led"].to<JsonObject>(), finished * 2);
  } else {
    out["led"] = nullptr;
  }
  if (finished) {
    JsonObject last = out["lastTrick"].to<JsonObject>();
    JsonArray cards = last["cards"].to<JsonArray>();
    addPlayed(cards.add<JsonObject>(), finished * 2 - 2);
    addPlayed(cards.add<JsonObject>(), finished * 2 - 1);
    last["winner"] = trickWinner(finished - 1);
  } else {
    out["lastTrick"] = nullptr;
  }
  if (bestTrump() >= 0) {
    addPlayed(out["best"].to<JsonObject>(), bestTrump());
  } else {
    out["best"] = nullptr;
  }

  if (handDone()) {
    addPair(out, "points", points(0), points(1));
  } else if (lastPoints_[0] + lastPoints_[1] > 0) {
    addPair(out, "points", lastPoints_[0], lastPoints_[1]);
  } else {
    out["points"] = nullptr;  // no hand has been scored yet
  }
}

void FortyFives::save(JsonObject out) const {
  addPair(out, "scores", scores_[0], scores_[1]);
  addPair(out, "lastPoints", lastPoints_[0], lastPoints_[1]);
  out["dealer"] = dealer_;
  out["turnUp"] = ff::cardCode(turnUp_);
  out["robber"] = robber_;
  addPair(out, "ready", ready_[0], ready_[1]);
  JsonArray hands = out["hands"].to<JsonArray>();
  for (const auto& hand : hands_) addCards(hand, hands.add<JsonArray>());
  addCards(played_, out["played"].to<JsonArray>());
}

bool FortyFives::restore(JsonObjectConst in) {
  FortyFives game;
  if (!readPair(in["scores"], game.scores_) || !readPair(in["lastPoints"], game.lastPoints_) ||
      !readPair(in["ready"], game.ready_) || !in["dealer"].is<int>() ||
      !in["robber"].is<int>() || in["hands"].size() != 2 ||
      !readCards(in["hands"][0], game.hands_[0]) || !readCards(in["hands"][1], game.hands_[1])) {
    return false;
  }
  std::vector<Card> played;
  if (!readCards(in["played"], played) || played.size() > 10) return false;

  game.dealer_ = in["dealer"];
  game.robber_ = in["robber"];
  game.turnUp_ = ff::parseCard(in["turnUp"] | "");
  if (game.dealer_ < 0 || game.dealer_ > 1 || game.robber_ < -1 || game.robber_ > 1 ||
      game.turnUp_ == ff::kNoCard) {
    return false;
  }
  for (int seat : {0, 1}) {
    int score = game.scores_[seat], last = game.lastPoints_[seat];
    if (score < 0 || score % kTrick || last < 0 || last > 30 || last % kTrick) return false;
  }
  // The match would have ended before this hand.
  if (game.scores_[0] != game.scores_[1] &&
      std::max(game.scores_[0], game.scores_[1]) >= kTarget) {
    return false;
  }
  if (!played.empty() && !game.bothReady()) return false;

  // Put the played cards back in the hands they came from...
  game.played_ = played;
  for (size_t i = 0; i < played.size(); i++) {
    game.hands_[game.playerOf(i)].push_back(played[i]);
  }
  game.played_.clear();

  // ...check the deal...
  bool seen[52] = {};
  for (const auto& hand : game.hands_) {
    if (hand.size() != 5) return false;
    for (Card card : hand) {
      if (seen[card]) return false;
      seen[card] = true;
    }
  }
  if (game.robber_ < 0) {
    if (seen[game.turnUp_]) return false;
  } else if (!game.ready_[game.robber_] || !game.holds(game.robber_, game.turnUp_) ||
             !game.mayRob(game.robber_)) {
    return false;
  }

  // ...and play them again, which shows that every one was legal.
  for (Card card : played) {
    int seat = game.turn();
    Card led = game.played_.size() % 2 ? game.played_.back() : ff::kNoCard;
    std::vector<Card> allowed = ff::playable(game.hands_[seat], led, game.trump());
    if (std::find(allowed.begin(), allowed.end(), card) == allowed.end()) return false;
    auto& hand = game.hands_[seat];
    hand.erase(std::find(hand.begin(), hand.end(), card));
    game.played_.push_back(card);
  }
  // Hands keep the order they were saved in.
  game.hands_[0].clear();
  game.hands_[1].clear();
  readCards(in["hands"][0], game.hands_[0]);
  readCards(in["hands"][1], game.hands_[1]);

  *this = std::move(game);
  return true;
}
