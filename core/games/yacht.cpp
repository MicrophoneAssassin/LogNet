#include "games/yacht.h"

#include <climits>

namespace {
constexpr int kDice = Yacht::kDice;
constexpr int kBoxes = Yacht::kBoxes;
constexpr int kRolls = Yacht::kRolls;
constexpr int kUnused = Yacht::kUnused;
constexpr int kAllKept = (1 << kDice) - 1;

// What `dice` are worth in `box`, which is 0 if they don't fit it.
int boxScore(int box, const int* dice) {
  int count[7] = {};
  int sum = 0;
  for (int i = 0; i < kDice; i++) {
    count[dice[i]]++;
    sum += dice[i];
  }
  if (box < 6) return count[box + 1] * (box + 1);

  bool three = false, two = false, four = false, five = false;
  for (int face = 1; face <= 6; face++) {
    three |= count[face] == 3;
    two |= count[face] == 2;
    four |= count[face] >= 4;
    five |= count[face] == 5;
  }
  auto run = [&](int low) {
    for (int face = low; face < low + 5; face++) {
      if (count[face] != 1) return false;
    }
    return true;
  };
  switch (box) {
    case Yacht::kChoice: return sum;
    case Yacht::kFourKind: return four ? sum : 0;
    case Yacht::kFullHouse: return three && two ? sum : 0;
    case Yacht::kLittle: return run(1) ? 30 : 0;
    case Yacht::kBig: return run(2) ? 30 : 0;
    case Yacht::kYacht: return five ? 50 : 0;
  }
  return 0;
}

// Whether `value` is something `box` can hold, for checking saves.
bool possibleScore(int box, int value) {
  if (value < 0) return false;
  if (box < 6) return value % (box + 1) == 0 && value <= 5 * (box + 1);
  switch (box) {
    case Yacht::kChoice: return value >= 5 && value <= 30;
    case Yacht::kFourKind: return value == 0 || (value >= 5 && value <= 30);
    case Yacht::kFullHouse: return value == 0 || (value >= 7 && value <= 28);
    case Yacht::kLittle:
    case Yacht::kBig: return value == 0 || value == 30;
    case Yacht::kYacht: return value == 0 || value == 50;
  }
  return false;
}

int upperTotal(const int* sheet) {
  int total = 0;
  for (int box = 0; box < 6; box++) total += sheet[box] == kUnused ? 0 : sheet[box];
  return total;
}

int bonusOf(const int* sheet) { return upperTotal(sheet) >= Yacht::kBonusNeeded ? Yacht::kBonus : 0; }

int totalOf(const int* sheet) {
  int total = bonusOf(sheet);
  for (int box = 0; box < kBoxes; box++) total += sheet[box] == kUnused ? 0 : sheet[box];
  return total;
}

// --- Bot ---------------------------------------------------------------------

// What a box usually earns over a game. Filling a box is worth its score minus
// this, so the bot spends a poor roll on a box it would rarely fill well, and
// keeps the boxes that are worth saving. Three of each face earns the bonus.
//
// The bot works in whole numbers, because the ESP32-S3 has no hardware for
// doubles. Averages are kept as a total over all 6^5 rolls of five dice.
constexpr int kAllRolls = 7776;
constexpr int kPar[kBoxes] = {3, 6, 9, 12, 15, 18, 22, 13, 14, 10, 10, 3};

// The best a roll of `dice` can do in the boxes still open.
int bestValue(const int* dice, const bool* open) {
  int best = -1000;
  for (int box = 0; box < kBoxes; box++) {
    if (!open[box]) continue;
    int value = boxScore(box, dice) - kPar[box];
    if (value > best) best = value;
  }
  return best;
}

constexpr int kChoose[kDice + 1][kDice + 1] = {
    {1, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0},  {1, 2, 1, 0, 0, 0},
    {1, 3, 3, 1, 0, 0}, {1, 4, 6, 4, 1, 0},  {1, 5, 10, 10, 5, 1},
};

// The total of bestValue() over every distinct set of faces the dice in `slots`
// can show, from `face` up, weighted by how many ordered rolls give that set. So
// a reroll of all five is 252 cases rather than 7776.
int sumOutcomes(int* dice, const int* slots, int placed, int total, int face, const bool* open, int ways) {
  int remaining = total - placed;
  if (face == 6) {
    for (int i = placed; i < total; i++) dice[slots[i]] = 6;
    return ways * bestValue(dice, open);
  }
  int sum = 0;
  for (int n = 0; n <= remaining; n++) {
    for (int i = 0; i < n; i++) dice[slots[placed + i]] = face;
    sum += sumOutcomes(dice, slots, placed + n, total, face + 1, open, ways * kChoose[remaining][n]);
  }
  return sum;
}

// The average of bestValue() over every way to reroll the dice not kept, times
// kAllRolls. Each roll still to come after this one is worth a little extra,
// because the bot only looks one roll ahead.
int rerollValue(const int* dice, int keep, const bool* open, int rollsAfter) {
  int slots[kDice], count = 0;
  int rolled[kDice];
  int perRoll = kAllRolls;  // how many of the 6^5 each reroll stands for
  for (int i = 0; i < kDice; i++) {
    rolled[i] = dice[i];
    if (keep >> i & 1) continue;
    slots[count++] = i;
    perRoll /= 6;
  }
  return sumOutcomes(rolled, slots, 0, count, 1, open, 1) * perRoll + 2 * rollsAfter * kAllRolls;
}

// Rolls again or scores, whichever the numbers like better.
size_t chooseMove(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  int dice[kDice];
  bool open[kBoxes];
  int rollsLeft = view["rolls"] | 0;
  for (int i = 0; i < kDice; i++) dice[i] = view["dice"][i] | 1;
  for (int box = 0; box < kBoxes; box++) open[box] = view["sheets"][seat][box].isNull();

  int best = INT_MIN;
  size_t picks[64];
  size_t count = 0;
  for (size_t i = 0; i < legal.size() && count < 64; i++) {
    int value;  // times kAllRolls
    if (legal[i]["score"].is<int>()) {
      int box = legal[i]["score"];
      value = (boxScore(box, dice) - kPar[box]) * kAllRolls;
    } else if (rollsLeft == kRolls) {
      value = 0;  // the first roll of a turn has no choice to make
    } else {
      value = rerollValue(dice, legal[i]["roll"].as<int>(), open, rollsLeft - 1);
    }
    if (value > best) {
      best = value;
      count = 0;
    }
    if (value == best) picks[count++] = i;
  }
  return picks[ctx.next() % count];
}

}  // namespace

// --- Rules -------------------------------------------------------------------

Yacht::Yacht() {
  for (auto& sheet : sheet_) {
    for (int& box : sheet) box = kUnused;
  }
}

Bot Yacht::bot() const { return chooseMove; }

void Yacht::start(int players, int starter, GameContext&) {
  players_ = players;
  starter_ = starter;
  turn_ = starter;
  for (auto& sheet : sheet_) {
    for (int& box : sheet) box = kUnused;
  }
  for (int& die : dice_) die = 0;
  kept_ = 0;
  rollsLeft_ = kRolls;
}

int Yacht::filled(int seat) const {
  int count = 0;
  for (int box : sheet_[seat]) count += box != kUnused;
  return count;
}

bool Yacht::over() const {
  for (int seat = 0; seat < players_; seat++) {
    if (filled(seat) < kBoxes) return false;
  }
  return true;
}

void Yacht::legalMoves(int seat, JsonArray out) const {
  if (over() || seat != turn_) return;
  if (rollsLeft_ > 0) {
    // After the first roll, any set of dice may be kept except all five.
    int most = rollsLeft_ == kRolls ? 0 : kAllKept - 1;
    for (int keep = 0; keep <= most; keep++) out.add<JsonObject>()["roll"] = keep;
  }
  if (rollsLeft_ < kRolls) {
    for (int box = 0; box < kBoxes; box++) {
      if (sheet_[seat][box] == kUnused) out.add<JsonObject>()["score"] = box;
    }
  }
}

bool Yacht::apply(int seat, JsonVariantConst move, GameContext& ctx) {
  if (over() || seat != turn_ || !move.is<JsonObjectConst>()) return false;
  JsonObjectConst object = move.as<JsonObjectConst>();
  if (object.size() != 1) return false;

  if (object["roll"].is<int>()) {
    int keep = object["roll"];
    if (rollsLeft_ == 0) return false;
    if (keep < 0 || keep >= kAllKept) return false;
    if (rollsLeft_ == kRolls && keep != 0) return false;
    for (int i = 0; i < kDice; i++) {
      if (!(keep >> i & 1)) dice_[i] = static_cast<int>(ctx.next() % 6) + 1;
    }
    kept_ = keep;
    rollsLeft_--;
    return true;
  }

  if (object["score"].is<int>()) {
    int box = object["score"];
    if (rollsLeft_ == kRolls || box < 0 || box >= kBoxes || sheet_[seat][box] != kUnused) return false;
    sheet_[seat][box] = boxScore(box, dice_);
    for (int& die : dice_) die = 0;
    kept_ = 0;
    rollsLeft_ = kRolls;
    turn_ = (turn_ + 1) % players_;
    return true;
  }
  return false;
}

void Yacht::view(int, JsonObject out) const {
  bool done = over();
  JsonArray dice = out["dice"].to<JsonArray>();
  for (int die : dice_) dice.add(die);
  out["kept"] = kept_;
  out["rolls"] = rollsLeft_;
  out["players"] = players_;
  if (done) {
    out["turn"] = nullptr;
  } else {
    out["turn"] = turn_;
  }

  JsonArray sheets = out["sheets"].to<JsonArray>();
  JsonArray bonus = out["bonus"].to<JsonArray>();
  JsonArray upper = out["upper"].to<JsonArray>();
  JsonArray totals = out["totals"].to<JsonArray>();
  int best = 0;
  for (int seat = 0; seat < players_; seat++) {
    JsonArray sheet = sheets.add<JsonArray>();
    for (int box : sheet_[seat]) {
      if (box == kUnused) {
        sheet.add(nullptr);
      } else {
        sheet.add(box);
      }
    }
    upper.add(upperTotal(sheet_[seat]));
    bonus.add(bonusOf(sheet_[seat]));
    totals.add(totalOf(sheet_[seat]));
    if (totalOf(sheet_[seat]) > best) best = totalOf(sheet_[seat]);
  }

  // What the dice are worth in each box, for the player on turn.
  JsonArray potential = out["potential"].to<JsonArray>();
  for (int box = 0; box < kBoxes; box++) {
    if (done || rollsLeft_ == kRolls || sheet_[turn_][box] != kUnused) {
      potential.add(nullptr);
    } else {
      potential.add(boxScore(box, dice_));
    }
  }

  if (done) {
    JsonArray winners = out["winners"].to<JsonArray>();
    for (int seat = 0; seat < players_; seat++) {
      if (totalOf(sheet_[seat]) == best) winners.add(seat);
    }
  }
}

void Yacht::save(JsonObject out) const {
  out["players"] = players_;
  out["starter"] = starter_;
  out["turn"] = turn_;
  out["kept"] = kept_;
  out["rolls"] = rollsLeft_;
  JsonArray dice = out["dice"].to<JsonArray>();
  for (int die : dice_) dice.add(die);
  JsonArray sheets = out["sheets"].to<JsonArray>();
  for (int seat = 0; seat < players_; seat++) {
    JsonArray sheet = sheets.add<JsonArray>();
    for (int box : sheet_[seat]) sheet.add(box);
  }
}

bool Yacht::restore(JsonObjectConst in) {
  if (!in["players"].is<int>() || !in["starter"].is<int>() || !in["turn"].is<int>() ||
      !in["kept"].is<int>() || !in["rolls"].is<int>()) {
    return false;
  }
  int players = in["players"], starter = in["starter"], turn = in["turn"];
  int kept = in["kept"], rollsLeft = in["rolls"];
  if (players < minPlayers() || players > maxPlayers()) return false;
  if (starter < 0 || starter >= players || turn < 0 || turn >= players) return false;
  if (rollsLeft < 0 || rollsLeft > kRolls) return false;

  // Before the first roll the dice are blank. After it they are all showing.
  JsonArrayConst dice = in["dice"];
  if (dice.size() != kDice) return false;
  int loadedDice[kDice];
  for (int i = 0; i < kDice; i++) {
    if (!dice[i].is<int>()) return false;
    loadedDice[i] = dice[i];
    if (rollsLeft == kRolls ? loadedDice[i] != 0 : loadedDice[i] < 1 || loadedDice[i] > 6) return false;
  }
  if (kept < 0 || kept >= kAllKept || (rollsLeft == kRolls && kept != 0)) return false;

  JsonArrayConst sheets = in["sheets"];
  if (sheets.size() != static_cast<size_t>(players)) return false;
  int loaded[kMaxSeats][kBoxes];
  int count[kMaxSeats] = {};
  for (int seat = 0; seat < players; seat++) {
    JsonArrayConst sheet = sheets[seat];
    if (sheet.size() != kBoxes) return false;
    for (int box = 0; box < kBoxes; box++) {
      if (!sheet[box].is<int>()) return false;
      loaded[seat][box] = sheet[box];
      if (loaded[seat][box] == kUnused) continue;
      if (!possibleScore(box, loaded[seat][box])) return false;
      count[seat]++;
    }
  }

  // Everyone has filled as many boxes as the player on turn, except those who
  // have already gone this round, who have one more.
  int position = (turn - starter + players) % players;
  for (int seat = 0; seat < players; seat++) {
    int behind = (seat - starter + players) % players < position ? 1 : 0;
    if (count[seat] != count[turn] + behind) return false;
  }

  if (count[turn] == kBoxes && rollsLeft != kRolls) return false;  // a finished game has nothing to roll

  players_ = players;
  starter_ = starter;
  turn_ = turn;
  kept_ = kept;
  rollsLeft_ = rollsLeft;
  for (int i = 0; i < kDice; i++) dice_[i] = loadedDice[i];
  for (int seat = 0; seat < kMaxSeats; seat++) {
    for (int box = 0; box < kBoxes; box++) sheet_[seat][box] = seat < players ? loaded[seat][box] : kUnused;
  }
  return true;
}
