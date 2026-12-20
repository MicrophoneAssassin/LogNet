#include "games/forty_fives.h"

#include <algorithm>
#include <utility>

using ff::Card;

namespace {

constexpr int kBids[] = {15, 20, 25, 30};
constexpr const char* kPhases[] = {"bid", "trump", "draw", "play", "scored"};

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

bool readInts(JsonVariantConst in, int* out, int count) {
  if (!in.is<JsonArrayConst>() || static_cast<int>(in.size()) != count) return false;
  for (int i = 0; i < count; i++) {
    if (!in[i].is<int>()) return false;
    out[i] = in[i];
  }
  return true;
}

int suitFromLetter(const std::string& letter) {
  for (int suit = 0; suit < 4; suit++) {
    if (letter == std::string(1, ff::suitLetter(static_cast<ff::Suit>(suit)))) return suit;
  }
  return -1;
}

void addSeatOrNull(JsonObject out, const char* key, int seat) {
  if (seat < 0) {
    out[key] = nullptr;
  } else {
    out[key] = seat;
  }
}

// --- The bot ---

// Roughly how many tricks a card is worth once its suit is trump.
double trumpWorth(Card card, ff::Suit trump) {
  int rank = 100 - ff::strength(card, trump);  // 0 for the 5, 1 for the jack, and so on
  constexpr double kTop[] = {1.0, 0.9, 0.8, 0.7, 0.5, 0.4};
  return rank < 6 ? kTop[rank] : 0.25;
}

double suitWorth(const std::vector<Card>& hand, ff::Suit trump) {
  double worth = 0;
  for (Card card : hand) {
    if (ff::isTrump(card, trump)) worth += trumpWorth(card, trump);
  }
  return worth;
}

std::vector<Card> cardsOf(JsonVariantConst list) {
  std::vector<Card> cards;
  for (JsonVariantConst item : list.as<JsonArrayConst>()) cards.push_back(ff::parseCard(item | ""));
  return cards;
}

int indexOf(JsonArrayConst legal, const std::string& move) {
  for (size_t i = 0; i < legal.size(); i++) {
    if (legal[i] == move) return static_cast<int>(i);
  }
  return -1;
}

// Bids what its best suit's trumps are worth, counting on the kitty and the
// draw for about one trick more. Keeps trumps and kings. Takes tricks as cheaply as it can,
// leaves a trick its partner is winning, and throws away its weakest card when
// it can't win.
size_t chooseMove(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext&) {
  std::string phase = view["phase"] | "";
  std::vector<Card> hand = cardsOf(view["hand"]);

  if (phase == "bid" || phase == "trump") {
    ff::Suit best = ff::Spades;
    for (int suit = 1; suit < 4; suit++) {
      if (suitWorth(hand, static_cast<ff::Suit>(suit)) > suitWorth(hand, best)) best = static_cast<ff::Suit>(suit);
    }
    if (phase == "trump") return indexOf(legal, std::string("trump:") + ff::suitLetter(best));
    // The 5 is sure of the best-trump bonus too.
    bool five = std::find(hand.begin(), hand.end(), ff::aceOf(best) + 4) != hand.end();
    int most = static_cast<int>(5 * (suitWorth(hand, best) + 1 + five));
    for (int i = 3; i >= 0; i--) {  // as much as it dares: there's no second round
      int index = indexOf(legal, "bid:" + std::to_string(kBids[i]));
      if (index >= 0 && kBids[i] <= most) return index;
    }
    return indexOf(legal, "pass");
  }

  ff::Suit trump = static_cast<ff::Suit>(suitFromLetter(view["trump"] | "S"));
  auto weaker = [trump](Card a, Card b) { return ff::strength(a, trump) < ff::strength(b, trump); };

  if (phase == "draw") {
    std::vector<int> keep;
    for (int i = 0; i < static_cast<int>(hand.size()); i++) {
      if (ff::isTrump(hand[i], trump) || ff::cardCode(hand[i])[0] == 'K') keep.push_back(i);
    }
    std::sort(keep.begin(), keep.end(), [&](int a, int b) { return weaker(hand[b], hand[a]); });
    if (keep.size() > FortyFives::kHand) keep.resize(FortyFives::kHand);
    int mask = (1 << hand.size()) - 1;
    for (int i : keep) mask &= ~(1 << i);
    for (size_t i = 0; i < legal.size(); i++) {
      if (legal[i]["discard"] == mask) return i;
    }
    return 0;
  }

  if (phase == "play") {
    std::vector<Card> cards;
    for (JsonVariantConst move : legal) cards.push_back(ff::parseCard(move | ""));
    auto pick = [&](Card card) { return static_cast<size_t>(std::find(cards.begin(), cards.end(), card) - cards.begin()); };
    Card weakest = *std::min_element(cards.begin(), cards.end(), weaker);

    JsonArrayConst trick = view["trick"];
    if (trick.size() == 0) {
      // Lead one of the top three trumps, or else keep trumps for taking tricks.
      Card bestTrump = ff::kNoCard, bestPlain = ff::kNoCard;
      for (Card card : cards) {
        Card& best = ff::isTrump(card, trump) ? bestTrump : bestPlain;
        if (best == ff::kNoCard || weaker(best, card)) best = card;
      }
      bool strong = bestTrump != ff::kNoCard &&
                    ff::strength(bestTrump, trump) >= ff::strength(ff::aceOf(ff::Hearts), trump);
      return pick(strong || bestPlain == ff::kNoCard ? bestTrump : bestPlain);
    }

    Card winning = ff::parseCard(trick[0]["card"] | "");
    int winningSeat = trick[0]["seat"];
    for (JsonVariantConst played : trick) {
      Card card = ff::parseCard(played["card"] | "");
      if (ff::beats(card, winning, trump)) {
        winning = card;
        winningSeat = played["seat"];
      }
    }
    int players = view["players"];
    if (players == 4 && winningSeat % 2 == seat % 2) return pick(weakest);
    Card cheapest = ff::kNoCard;
    for (Card card : cards) {
      if (ff::beats(card, winning, trump) && (cheapest == ff::kNoCard || weaker(card, cheapest))) cheapest = card;
    }
    return pick(cheapest != ff::kNoCard ? cheapest : weakest);
  }
  return 0;  // "deal"
}

}  // namespace

Bot FortyFives::bot() const { return chooseMove; }

uint32_t FortyFives::botPauseMs() const {
  Phase now = phase();
  if (now == Scored) return 8000;  // time to read the summary
  // Or to see who won the trick.
  if (now == Play && !played_.empty() && played_.size() % players_ == 0) return 2000;
  return 1000;
}

void FortyFives::start(int players, int starter, GameContext& ctx) {
  players_ = players;
  for (int side = 0; side < kMaxSeats; side++) scores_[side] = last_[side] = 0;
  hadLast_ = redealt_ = false;
  // The starter sits on the dealer's left, so bids first.
  deal((starter + players - 1) % players, &ctx);
}

void FortyFives::deal(int dealer, GameContext* ctx) {
  if (ctx) {
    for (int i = 0; i < 52; i++) deck_[i] = i;
    for (uint32_t i = 51; i > 0; i--) std::swap(deck_[i], deck_[ctx->next() % (i + 1)]);
  }
  dealer_ = dealer;
  bids_.clear();
  trump_ = -1;
  discards_.clear();
  played_.clear();
  dealt_ = 0;
  for (int seat = 0; seat < kMaxSeats; seat++) {
    hands_[seat].clear();
    drew_[seat] = 0;
  }
  for (int count : {3, 2}) {
    for (int i = 1; i <= players_; i++) {
      auto& hand = hands_[(dealer + i) % players_];
      hand.insert(hand.end(), deck_ + dealt_, deck_ + dealt_ + count);
      dealt_ += count;
    }
  }
  dealt_ += kKitty;  // the kitty is the next three, for the bidder
}

FortyFives::Phase FortyFives::phase() const {
  if (static_cast<int>(bids_.size()) < players_) return Bid;
  if (!trumpKnown()) return Trump;
  if (static_cast<int>(discards_.size()) < players_) return Draw;
  return handDone() ? Scored : Play;
}

int FortyFives::turn() const {
  switch (phase()) {
    case Bid: return (dealer_ + 1 + static_cast<int>(bids_.size())) % players_;
    case Trump: return bidder();
    case Draw: return drawer(static_cast<int>(discards_.size()));
    case Play: return playerOf(static_cast<int>(played_.size()));
    default: return -1;
  }
}

int FortyFives::highBid() const {
  int high = 0;
  for (int bid : bids_) high = std::max(high, bid);
  return high;
}

int FortyFives::bidder() const {
  int high = highBid();
  if (high == 0) return -1;
  int index = static_cast<int>(std::find(bids_.begin(), bids_.end(), high) - bids_.begin());
  return (dealer_ + 1 + index) % players_;
}

int FortyFives::drawer(int index) const {
  for (int i = 1; i < players_ + 1; i++) {
    int seat = (dealer_ + i) % players_;
    if (seat == bidder()) continue;
    if (index-- == 0) return seat;
  }
  return bidder();
}

std::vector<Card> FortyFives::shown(int seat) const {
  std::vector<Card> hand = hands_[seat];
  std::sort(hand.begin(), hand.end(), [this](Card a, Card b) {
    if (trumpKnown()) {
      bool trumpA = ff::isTrump(a, trump()), trumpB = ff::isTrump(b, trump());
      if (trumpA != trumpB) return trumpA;
      if (trumpA) return ff::strength(a, trump()) > ff::strength(b, trump());
    }
    // By suit, each in the order it would have as trump, so bidding is easy.
    if (ff::suitOf(a) != ff::suitOf(b)) return ff::suitOf(a) < ff::suitOf(b);
    return ff::strength(a, ff::suitOf(a)) > ff::strength(b, ff::suitOf(b));
  });
  return hand;
}

bool FortyFives::doBid(int seat, int amount, GameContext* ctx) {
  if (phase() != Bid || seat != turn()) return false;
  if (amount != 0 && (std::find(std::begin(kBids), std::end(kBids), amount) == std::end(kBids) ||
                      amount <= highBid())) {
    return false;
  }
  if (static_cast<int>(bids_.size()) == players_ - 1 && amount == 0 && highBid() == 0) {
    // Everyone passed: the next player deals a new hand.
    if (!ctx) return false;
    redealt_ = true;
    deal(next(dealer_), ctx);
    return true;
  }
  bids_.push_back(amount);
  return true;
}

bool FortyFives::doTrump(int seat, ff::Suit suit) {
  if (phase() != Trump || seat != bidder()) return false;
  trump_ = suit;
  Card* kitty = deck_ + kHand * players_;
  hands_[seat].insert(hands_[seat].end(), kitty, kitty + kKitty);
  return true;
}

bool FortyFives::doDiscard(int seat, const std::vector<Card>& cards) {
  if (phase() != Draw || seat != turn()) return false;
  auto& hand = hands_[seat];
  if (cards.size() > hand.size() || hand.size() - cards.size() > static_cast<size_t>(kHand)) return false;
  std::vector<Card> kept = hand;
  for (Card card : cards) {
    auto found = std::find(kept.begin(), kept.end(), card);
    if (found == kept.end()) return false;  // not held, or given twice
    kept.erase(found);
  }
  drew_[seat] = kHand - static_cast<int>(kept.size());
  kept.insert(kept.end(), deck_ + dealt_, deck_ + dealt_ + drew_[seat]);
  dealt_ += drew_[seat];
  hand = kept;
  discards_.push_back(cards);
  return true;
}

std::vector<Card> FortyFives::playableNow(int seat) const {
  size_t start = played_.size() - played_.size() % players_;
  Card led = start < played_.size() ? played_[start] : ff::kNoCard;
  return ff::playable(hands_[seat], led, trump());
}

bool FortyFives::doPlay(int seat, Card card) {
  if (phase() != Play || seat != turn()) return false;
  std::vector<Card> allowed = playableNow(seat);
  if (std::find(allowed.begin(), allowed.end(), card) == allowed.end()) return false;
  auto& hand = hands_[seat];
  hand.erase(std::find(hand.begin(), hand.end(), card));
  played_.push_back(card);
  return true;
}

int FortyFives::trickLeader(int trick) const {
  return trick == 0 ? bidder() : trickWinner(trick - 1);  // the bidder leads first
}

int FortyFives::trickWinner(int trick) const {
  int first = trick * players_, best = first;
  for (int i = first + 1; i < first + players_; i++) {
    if (ff::beats(played_[i], played_[best], trump())) best = i;
  }
  return (trickLeader(trick) + best - first) % players_;
}

int FortyFives::playerOf(int index) const {
  return (trickLeader(index / players_) + index % players_) % players_;
}

int FortyFives::sideTricks(int side) const {
  int won = 0;
  for (int trick = 0; trick < static_cast<int>(played_.size()) / players_; trick++) {
    won += sideOf(trickWinner(trick)) == side;
  }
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
int FortyFives::taken(int side) const {
  int best = bestTrump();
  bool bonus = best >= 0 && sideOf(playerOf(best)) == side;
  return (sideTricks(side) + bonus) * kTrick;
}

bool FortyFives::made() const { return taken(sideOf(bidder())) >= highBid(); }

int FortyFives::change(int side) const {
  if (side != sideOf(bidder())) return taken(side);
  return made() ? taken(side) : -highBid();
}

int FortyFives::winner() const {
  if (!handDone()) return -1;
  int bidSide = sideOf(bidder());
  if (made() && score(bidSide) >= kTarget) return bidSide;  // the bidder goes out first
  int best = -1;
  bool tied = false;
  for (int side = 0; side < sides(); side++) {
    if (score(side) < kTarget) continue;
    if (best >= 0 && score(side) == score(best)) tied = true;
    if (best < 0 || score(side) > score(best)) {
      best = side;
      tied = false;
    }
  }
  return tied ? -1 : best;
}

void FortyFives::legalMoves(int seat, JsonArray out) const {
  if (!seated(seat) || over()) return;
  Phase now = phase();
  if (now == Scored) {
    if (seat == next(dealer_)) out.add("deal");  // the deal passes to the left
    return;
  }
  if (seat != turn()) return;
  switch (now) {
    case Bid:
      out.add("pass");
      for (int bid : kBids) {
        if (bid > highBid()) out.add("bid:" + std::to_string(bid));
      }
      break;
    case Trump:
      for (int suit = 0; suit < 4; suit++) out.add(std::string("trump:") + ff::suitLetter(static_cast<ff::Suit>(suit)));
      break;
    case Draw: {
      int size = static_cast<int>(hands_[seat].size());
      for (int mask = 0; mask < 1 << size; mask++) {
        if (size - __builtin_popcount(mask) <= kHand) out.add<JsonObject>()["discard"] = mask;
      }
      break;
    }
    default: {
      std::vector<Card> allowed = playableNow(seat);
      for (Card card : shown(seat)) {
        if (std::find(allowed.begin(), allowed.end(), card) != allowed.end()) out.add(ff::cardCode(card));
      }
    }
  }
}

bool FortyFives::apply(int seat, JsonVariantConst in, GameContext& ctx) {
  if (!seated(seat) || over()) return false;
  if (in.is<JsonObjectConst>()) {
    JsonObjectConst object = in.as<JsonObjectConst>();
    if (object.size() != 1 || !object["discard"].is<int>() || phase() != Draw) return false;
    int mask = object["discard"];
    std::vector<Card> hand = shown(seat), cards;
    if (mask < 0 || mask >= 1 << hand.size()) return false;
    for (size_t i = 0; i < hand.size(); i++) {
      if (mask >> i & 1) cards.push_back(hand[i]);
    }
    return doDiscard(seat, cards);
  }
  if (!in.is<const char*>()) return false;
  std::string move = in.as<std::string>();

  if (move == "pass") return doBid(seat, 0, &ctx);
  for (int bid : kBids) {
    if (move == "bid:" + std::to_string(bid)) return doBid(seat, bid, &ctx);
  }
  if (move.compare(0, 6, "trump:") == 0) {
    int suit = suitFromLetter(move.substr(6));
    return suit >= 0 && doTrump(seat, static_cast<ff::Suit>(suit));
  }
  if (move == "deal") {
    if (phase() != Scored || seat != next(dealer_)) return false;
    for (int side = 0; side < sides(); side++) {
      last_[side] = change(side);
      scores_[side] += last_[side];
    }
    hadLast_ = true;
    redealt_ = false;
    deal(next(dealer_), &ctx);
    return true;
  }
  Card card = ff::parseCard(move);
  return card != ff::kNoCard && doPlay(seat, card);
}

void FortyFives::view(int viewer, JsonObject out) const {
  Phase now = phase();
  out["players"] = players_;
  out["sides"] = sides();
  out["phase"] = kPhases[now];
  out["dealer"] = dealer_;
  addSeatOrNull(out, "turn", turn());
  out["redealt"] = redealt_;

  JsonArray bids = out["bids"].to<JsonArray>();
  for (int seat = 0; seat < players_; seat++) {
    int index = (seat - dealer_ - 1 + 2 * players_) % players_;
    if (index < static_cast<int>(bids_.size())) {
      bids.add(bids_[index]);
    } else {
      bids.add(nullptr);
    }
  }
  if (highBid() > 0) {
    out["bid"] = highBid();
  } else {
    out["bid"] = nullptr;
  }
  addSeatOrNull(out, "bidder", bidder());
  if (trumpKnown()) {
    out["trump"] = std::string(1, ff::suitLetter(trump()));
  } else {
    out["trump"] = nullptr;
  }

  JsonArray counts = out["counts"].to<JsonArray>();
  JsonArray drew = out["drew"].to<JsonArray>();
  for (int seat = 0; seat < players_; seat++) {
    counts.add(hands_[seat].size());
    bool done = false;
    for (size_t i = 0; i < discards_.size(); i++) done |= drawer(i) == seat;
    if (done) {
      drew.add(drew_[seat]);
    } else {
      drew.add(nullptr);
    }
  }

  JsonArray scores = out["scores"].to<JsonArray>();
  JsonArray tricks = out["tricks"].to<JsonArray>();
  for (int side = 0; side < sides(); side++) {
    scores.add(score(side));
    tricks.add(trumpKnown() ? sideTricks(side) : 0);
  }
  addSeatOrNull(out, "winner", winner());

  // Only this player's own cards.
  if (seated(viewer)) addCards(shown(viewer), out["hand"].to<JsonArray>());

  auto addPlayed = [this](JsonArray to, int index) {
    JsonObject item = to.add<JsonObject>();
    item["seat"] = playerOf(index);
    item["card"] = ff::cardCode(played_[index]);
  };
  int finished = static_cast<int>(played_.size()) / players_;
  JsonArray trick = out["trick"].to<JsonArray>();
  for (int i = finished * players_; i < static_cast<int>(played_.size()); i++) addPlayed(trick, i);
  if (finished) {
    JsonObject last = out["lastTrick"].to<JsonObject>();
    JsonArray cards = last["cards"].to<JsonArray>();
    for (int i = (finished - 1) * players_; i < finished * players_; i++) addPlayed(cards, i);
    last["winner"] = trickWinner(finished - 1);
  } else {
    out["lastTrick"] = nullptr;
  }
  int best = trumpKnown() ? bestTrump() : -1;
  if (best >= 0) {
    JsonObject item = out["best"].to<JsonObject>();
    item["seat"] = playerOf(best);
    item["card"] = ff::cardCode(played_[best]);
  } else {
    out["best"] = nullptr;
  }

  if (now == Scored) {
    JsonObject result = out["result"].to<JsonObject>();
    JsonArray takenBy = result["taken"].to<JsonArray>();
    JsonArray changes = result["change"].to<JsonArray>();
    for (int side = 0; side < sides(); side++) {
      takenBy.add(taken(side));
      changes.add(change(side));
    }
    result["made"] = made();
  } else {
    out["result"] = nullptr;
  }
  if (hadLast_) {
    JsonArray last = out["last"].to<JsonArray>();
    for (int side = 0; side < sides(); side++) last.add(last_[side]);
  } else {
    out["last"] = nullptr;  // no hand has been scored yet
  }
}

void FortyFives::save(JsonObject out) const {
  out["players"] = players_;
  JsonArray scores = out["scores"].to<JsonArray>();
  JsonArray last = out["last"].to<JsonArray>();
  for (int side = 0; side < sides(); side++) {
    scores.add(scores_[side]);
    last.add(last_[side]);
  }
  out["hadLast"] = hadLast_;
  out["redealt"] = redealt_;
  out["dealer"] = dealer_;
  addCards(std::vector<Card>(deck_, deck_ + 52), out["deck"].to<JsonArray>());
  JsonArray bids = out["bids"].to<JsonArray>();
  for (int bid : bids_) bids.add(bid);
  if (trumpKnown()) {
    out["trump"] = std::string(1, ff::suitLetter(trump()));
  } else {
    out["trump"] = nullptr;
  }
  JsonArray discards = out["discards"].to<JsonArray>();
  for (const auto& cards : discards_) addCards(cards, discards.add<JsonArray>());
  addCards(played_, out["played"].to<JsonArray>());
}

// The deck and every choice since the deal are saved, so restoring deals again
// and replays them, which shows that each one was legal.
bool FortyFives::restore(JsonObjectConst in) {
  FortyFives game;
  if (!in["players"].is<int>()) return false;
  game.players_ = in["players"];
  if (game.players_ < minPlayers() || game.players_ > maxPlayers()) return false;
  int sides = game.sides();
  if (!readInts(in["scores"], game.scores_, sides) || !readInts(in["last"], game.last_, sides) ||
      !in["hadLast"].is<bool>() || !in["redealt"].is<bool>() || !in["dealer"].is<int>() ||
      !in["bids"].is<JsonArrayConst>() || !in["discards"].is<JsonArrayConst>()) {
    return false;
  }
  game.hadLast_ = in["hadLast"];
  game.redealt_ = in["redealt"];
  int dealer = in["dealer"];
  if (dealer < 0 || dealer >= game.players_) return false;
  int best = 0, atBest = 0;
  for (int side = 0; side < sides; side++) {
    int score = game.scores_[side], last = game.last_[side];
    if (score % kTrick || last % kTrick || last < -30 || last > 30) return false;
    if (!game.hadLast_ && (score || last)) return false;
    if (side == 0 || score > best) {
      best = score;
      atBest = 0;
    }
    atBest += score == best;
  }
  if (best >= kTarget && atBest == 1) return false;  // the match would have ended before this hand

  std::vector<Card> deck;
  if (!readCards(in["deck"], deck) || deck.size() != 52) return false;
  bool seen[52] = {};
  for (int i = 0; i < 52; i++) {
    if (seen[deck[i]]) return false;
    seen[deck[i]] = true;
    game.deck_[i] = deck[i];
  }
  game.deal(dealer, nullptr);

  for (JsonVariantConst bid : in["bids"].as<JsonArrayConst>()) {
    if (!bid.is<int>() || !game.doBid(game.turn(), bid, nullptr)) return false;
  }
  if (!in["trump"].isNull()) {
    int suit = suitFromLetter(in["trump"] | "");
    if (suit < 0 || !game.doTrump(game.bidder(), static_cast<ff::Suit>(suit))) return false;
  }
  for (JsonVariantConst item : in["discards"].as<JsonArrayConst>()) {
    std::vector<Card> cards;
    if (!readCards(item, cards) || game.phase() != Draw || !game.doDiscard(game.turn(), cards)) return false;
  }
  std::vector<Card> played;
  if (!readCards(in["played"], played)) return false;
  for (Card card : played) {
    if (game.phase() != Play || !game.doPlay(game.turn(), card)) return false;
  }

  *this = std::move(game);
  return true;
}
