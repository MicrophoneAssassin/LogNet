#include "games/farkle.h"

#include <cstring>

namespace {
constexpr int kDice = Farkle::kDice;
constexpr int kAll = Farkle::kAll;
constexpr int kTarget = Farkle::kTarget;
constexpr int kEntry = Farkle::kEntry;

int bitCount(int mask) {
  int count = 0;
  for (; mask; mask &= mask - 1) count++;
  return count;
}

// Whether any dice among `mask` score, so the roll is not a Farkle.
bool anyScores(const int* dice, int mask) {
  for (int sub = mask; sub; sub = (sub - 1) & mask) {
    if (Farkle::worth(dice, sub) > 0) return true;
  }
  return false;
}

// --- Bot ---------------------------------------------------------------------

// The chance that a roll of n dice scores nothing, and roughly what a roll that
// does score adds to the turn.
constexpr double kFarkle[kDice + 1] = {0, 0.667, 0.444, 0.278, 0.157, 0.077, 0.023};
constexpr double kGain[kDice + 1] = {0, 75, 110, 160, 230, 310, 400};

// What a turn with `points` and `dice` still to roll is worth, looking one roll
// ahead: bank now, or risk it for the average gain. Nothing can be banked below
// the entry minimum for a player not yet on the board.
double turnValue(int points, int dice, int entry) {
  if (dice == 0) dice = kDice;  // hot dice
  double bank = points >= entry ? points : 0;
  double roll = (1 - kFarkle[dice]) * (points + kGain[dice]);
  return bank > roll ? bank : roll;
}

int lookup(JsonArrayConst takes, int mask) {
  for (JsonArrayConst pair : takes) {
    if (pair[0].as<int>() == mask) return pair[1].as<int>();
  }
  return 0;
}

size_t chooseMove(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  int points = view["points"] | 0;
  int held = view["held"] | 0;
  int score = view["scores"][seat] | 0;
  int entry = score > 0 ? 50 : kEntry;

  size_t picks[64];
  size_t count = 0;
  double best = -1e9;
  size_t bank = legal.size(), roll = legal.size();

  for (size_t i = 0; i < legal.size(); i++) {
    JsonVariantConst move = legal[i];
    if (move.is<const char*>()) {
      if (strcmp(move.as<const char*>(), "bank") == 0) bank = i;
      else roll = i;
      continue;
    }
    // Setting dice aside: prefer the choice that leaves the most to gain.
    int mask = move["take"] | 0;
    int left = kDice - bitCount(held | mask);
    double value = turnValue(points + lookup(view["takes"], mask), left, entry);
    if (value > best + 1e-9) {
      best = value;
      count = 0;
    }
    if (value > best - 1e-9 && count < 64) picks[count++] = i;
  }
  if (count) return picks[ctx.next() % count];

  // Roll or bank. Bank when the risk of losing the points outweighs what
  // another roll adds, and use the last round's score to decide too.
  if (bank == legal.size()) return roll;
  int dice = kDice - bitCount(held);
  if (score + points >= kTarget) return bank;
  if (!view["final"].isNull()) {
    int others = 0;
    for (int other = 0; other < static_cast<int>(view["scores"].size()); other++) {
      int value = view["scores"][other] | 0;
      if (other != seat && value > others) others = value;
    }
    return score + points > others ? bank : roll;
  }
  return points * kFarkle[dice] >= (1 - kFarkle[dice]) * kGain[dice] ? bank : roll;
}

}  // namespace

// --- Rules -------------------------------------------------------------------

int Farkle::worth(const int* dice, int mask) {
  int count[7] = {};
  int total = 0, n = 0;
  for (int i = 0; i < kDice; i++) {
    if (mask >> i & 1) {
      count[dice[i]]++;
      n++;
    }
  }
  if (n == 0) return 0;
  if (n == kDice) {
    int pairs = 0;
    bool straight = true;
    for (int face = 1; face <= 6; face++) {
      pairs += count[face] == 2;
      straight &= count[face] == 1;
    }
    if (straight || pairs == 3) return 1500;
  }
  for (int face = 1; face <= 6; face++) {
    int k = count[face];
    if (k == 0) continue;
    if (k >= 3) {
      total += (face == 1 ? 1000 : face * 100) << (k - 3);
    } else if (face == 1) {
      total += 100 * k;
    } else if (face == 5) {
      total += 50 * k;
    } else {
      return 0;
    }
  }
  return total;
}

Bot Farkle::bot() const { return chooseMove; }

void Farkle::start(int players, int starter, GameContext&) {
  players_ = players;
  starter_ = starter;
  turn_ = starter;
  for (int& die : dice_) die = 0;
  held_ = 0;
  rolled_ = false;
  points_ = 0;
  for (int& score : scores_) score = 0;
  farkled_ = -1;
  final_ = -1;
}

bool Farkle::over() const { return final_ >= 0 && turn_ == final_; }

void Farkle::endTurn() {
  held_ = 0;
  rolled_ = false;
  points_ = 0;
  turn_ = (turn_ + 1) % players_;
}

void Farkle::legalMoves(int seat, JsonArray out) const {
  if (over() || seat != turn_) return;
  if (rolled_) {
    int open = kAll & ~held_;
    for (int mask = 1; mask <= kAll; mask++) {
      if ((mask & ~open) == 0 && worth(dice_, mask) > 0) out.add<JsonObject>()["take"] = mask;
    }
    return;
  }
  out.add("roll");
  if (points_ >= (scores_[seat] > 0 ? 1 : kEntry)) out.add("bank");
}

bool Farkle::apply(int seat, JsonVariantConst move, GameContext& ctx) {
  if (over() || seat != turn_) return false;

  if (move.is<const char*>()) {
    const char* text = move.as<const char*>();
    if (rolled_) return false;
    if (strcmp(text, "roll") == 0) {
      farkled_ = -1;
      int open = kAll & ~held_;
      for (int i = 0; i < kDice; i++) {
        if (open >> i & 1) dice_[i] = static_cast<int>(ctx.next() % 6) + 1;
      }
      if (anyScores(dice_, open)) {
        rolled_ = true;
        return true;
      }
      // Farkle: the points are lost, and the dice set aside go back in the cup.
      for (int i = 0; i < kDice; i++) {
        if (held_ >> i & 1) dice_[i] = 0;
      }
      farkled_ = seat;
      endTurn();
      return true;
    }
    if (strcmp(text, "bank") == 0) {
      if (points_ < (scores_[seat] > 0 ? 1 : kEntry)) return false;
      farkled_ = -1;
      scores_[seat] += points_;
      for (int& die : dice_) die = 0;
      if (scores_[seat] >= kTarget && final_ < 0) final_ = seat;
      endTurn();
      return true;
    }
    return false;
  }

  if (!move.is<JsonObjectConst>()) return false;
  JsonObjectConst object = move.as<JsonObjectConst>();
  if (object.size() != 1 || !object["take"].is<int>() || !rolled_) return false;
  int mask = object["take"];
  if (mask < 1 || mask > kAll || (mask & held_)) return false;
  int value = worth(dice_, mask);
  if (value == 0) return false;
  points_ += value;
  held_ |= mask;
  if (held_ == kAll) held_ = 0;  // hot dice: all six roll again
  rolled_ = false;
  return true;
}

void Farkle::view(int, JsonObject out) const {
  bool done = over();
  JsonArray dice = out["dice"].to<JsonArray>();
  for (int die : dice_) dice.add(die);
  out["held"] = held_;
  out["rolled"] = rolled_;
  out["points"] = points_;
  out["players"] = players_;
  out["target"] = kTarget;
  out["entry"] = kEntry;
  if (done) {
    out["turn"] = nullptr;
  } else {
    out["turn"] = turn_;
  }
  if (farkled_ >= 0) {
    out["farkled"] = farkled_;
  } else {
    out["farkled"] = nullptr;
  }
  if (final_ >= 0) {
    out["final"] = final_;
  } else {
    out["final"] = nullptr;
  }
  JsonArray scores = out["scores"].to<JsonArray>();
  int best = 0;
  for (int seat = 0; seat < players_; seat++) {
    scores.add(scores_[seat]);
    if (scores_[seat] > best) best = scores_[seat];
  }

  // What each way of setting dice aside is worth, as [mask, points] pairs.
  JsonArray takes = out["takes"].to<JsonArray>();
  if (rolled_ && !done) {
    int open = kAll & ~held_;
    for (int mask = 1; mask <= kAll; mask++) {
      int value = (mask & ~open) == 0 ? worth(dice_, mask) : 0;
      if (value > 0) {
        JsonArray pair = takes.add<JsonArray>();
        pair.add(mask);
        pair.add(value);
      }
    }
  }

  if (done) {
    JsonArray winners = out["winners"].to<JsonArray>();
    for (int seat = 0; seat < players_; seat++) {
      if (scores_[seat] == best) winners.add(seat);
    }
  }
}

void Farkle::save(JsonObject out) const {
  out["players"] = players_;
  out["starter"] = starter_;
  out["turn"] = turn_;
  out["held"] = held_;
  out["rolled"] = rolled_;
  out["points"] = points_;
  out["farkled"] = farkled_;
  out["final"] = final_;
  JsonArray dice = out["dice"].to<JsonArray>();
  for (int die : dice_) dice.add(die);
  JsonArray scores = out["scores"].to<JsonArray>();
  for (int seat = 0; seat < players_; seat++) scores.add(scores_[seat]);
}

bool Farkle::restore(JsonObjectConst in) {
  if (!in["players"].is<int>() || !in["starter"].is<int>() || !in["turn"].is<int>() || !in["held"].is<int>() ||
      !in["rolled"].is<bool>() || !in["points"].is<int>() || !in["farkled"].is<int>() || !in["final"].is<int>()) {
    return false;
  }
  int players = in["players"], starter = in["starter"], turn = in["turn"];
  int held = in["held"], points = in["points"], farkled = in["farkled"], last = in["final"];
  bool rolled = in["rolled"];
  if (players < minPlayers() || players > maxPlayers()) return false;
  if (starter < 0 || starter >= players || turn < 0 || turn >= players) return false;
  if (held < 0 || held >= kAll) return false;  // all six set aside would have rolled again
  if (points < 0 || points > 100000 || points % 50 != 0) return false;
  if (last < -1 || last >= players || farkled < -1 || farkled >= players) return false;

  JsonArrayConst dice = in["dice"];
  if (dice.size() != kDice) return false;
  int loadedDice[kDice];
  for (int i = 0; i < kDice; i++) {
    if (!dice[i].is<int>()) return false;
    loadedDice[i] = dice[i];
    if (loadedDice[i] < 0 || loadedDice[i] > 6) return false;
    // Rolled dice and dice set aside must be showing.
    if ((rolled || (held >> i & 1)) && loadedDice[i] == 0) return false;
  }

  JsonArrayConst scores = in["scores"];
  if (scores.size() != static_cast<size_t>(players)) return false;
  int loaded[kMaxSeats] = {};
  for (int seat = 0; seat < players; seat++) {
    if (!scores[seat].is<int>()) return false;
    loaded[seat] = scores[seat];
    if (loaded[seat] < 0 || loaded[seat] > 200000 || loaded[seat] % 50 != 0) return false;
    if (loaded[seat] > 0 && loaded[seat] < kEntry) return false;  // never got on the board
    if (last < 0 ? loaded[seat] >= kTarget : (seat == last && loaded[seat] < kTarget)) return false;
  }

  if (held != 0 && points == 0) return false;
  bool done = last >= 0 && turn == last;
  if (done && (rolled || points != 0 || held != 0)) return false;
  if (rolled && !anyScores(loadedDice, kAll & ~held)) return false;  // that would have been a Farkle
  if (farkled >= 0) {
    // Only the next player sees it, before they have done anything.
    if (turn != (farkled + 1) % players || rolled || points != 0 || held != 0) return false;
  }

  players_ = players;
  starter_ = starter;
  turn_ = turn;
  held_ = held;
  rolled_ = rolled;
  points_ = points;
  farkled_ = farkled;
  final_ = last;
  for (int i = 0; i < kDice; i++) dice_[i] = loadedDice[i];
  for (int seat = 0; seat < kMaxSeats; seat++) scores_[seat] = seat < players ? loaded[seat] : 0;
  return true;
}
