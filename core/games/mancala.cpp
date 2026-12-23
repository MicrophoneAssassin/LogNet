#include "games/mancala.h"

#include "games/search.h"

namespace {
constexpr int kPits = Mancala::kPits;
constexpr int kSide = Mancala::kSide;
constexpr int kCells = Mancala::kCells;
constexpr int kSeeds = Mancala::kSeeds;
constexpr int kNone = Mancala::kNone;

int store(int seat) { return seat * kSide + kPits; }

bool sideEmpty(const int* cells, int seat) {
  for (int pit = 0; pit < kPits; pit++) {
    if (cells[seat * kSide + pit]) return false;
  }
  return true;
}

bool finished(const int* cells) { return sideEmpty(cells, 0) || sideEmpty(cells, 1); }

struct Sown {
  int to;     // where the last seed landed
  int took;   // seeds captured
  bool again;  // it landed in the mover's store
};

// Sows the mover's pit, which must hold seeds, then captures and, if that
// emptied a side, sweeps the other side's seeds into its own store.
Sown sow(int* cells, int seat, int pit) {
  int cell = seat * kSide + pit;
  int seeds = cells[cell];
  cells[cell] = 0;
  while (seeds > 0) {
    cell = (cell + 1) % kCells;
    if (cell == store(1 - seat)) continue;
    cells[cell]++;
    seeds--;
  }

  Sown sown{cell, 0, cell == store(seat)};
  bool own = cell >= seat * kSide && cell < store(seat);
  int opposite = 2 * kPits - cell;  // the pit facing this one
  if (own && cells[cell] == 1 && cells[opposite] > 0) {
    sown.took = cells[opposite] + 1;
    cells[store(seat)] += sown.took;
    cells[cell] = cells[opposite] = 0;
  }

  if (finished(cells)) {
    for (int side = 0; side < 2; side++) {
      for (int i = 0; i < kPits; i++) {
        cells[store(side)] += cells[side * kSide + i];
        cells[side * kSide + i] = 0;
      }
    }
    sown.again = false;
  }
  return sown;
}

// --- Bot ---------------------------------------------------------------------

// It looks four sowings ahead, so it takes free turns and captures and dodges
// the plain replies, but a long chain of turns or a trap set further back gets
// past it.
constexpr int kDepth = 4;

struct Position {
  static constexpr int kMaxMoves = kPits;

  int cells[kCells];
  int seat;  // to move

  int turn() const { return seat; }
  // Pits nearest the store first, as they are the likeliest to be good.
  int moves(int* out) const {
    int count = 0;
    for (int pit = kPits - 1; pit >= 0; pit--) {
      if (cells[seat * kSide + pit]) out[count++] = pit;
    }
    return count;
  }
  void play(int pit) {
    if (!sow(cells, seat, pit).again) seat = 1 - seat;
  }
  bool over() const { return finished(cells); }
  int winner() const {
    int lead = cells[store(0)] - cells[store(1)];
    return lead > 0 ? 0 : lead < 0 ? 1 : -1;
  }
  // Seeds in a store are safe, so the difference between the stores is what counts.
  int evaluate(int viewer) const { return cells[store(viewer)] - cells[store(1 - viewer)]; }
};

size_t choosePit(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  Position position;
  position.seat = seat;
  for (int i = 0; i < kCells; i++) position.cells[i] = view["pits"][i] | 0;
  return search::choose(position, legal, kDepth, ctx);
}

}  // namespace

// --- Rules -------------------------------------------------------------------

Mancala::Mancala() {
  GameContext unused{nullptr, nullptr, 0};
  start(2, 0, unused);
}

Bot Mancala::bot() const { return choosePit; }

void Mancala::start(int, int starter, GameContext&) {
  for (int i = 0; i < kCells; i++) cells_[i] = i % kSide == kPits ? 0 : kSeeds / (2 * kPits);
  turn_ = starter;
  from_ = to_ = kNone;
  took_ = 0;
}

bool Mancala::over() const { return finished(cells_); }

void Mancala::legalMoves(int seat, JsonArray out) const {
  if (over() || seat != turn_) return;
  for (int pit = 0; pit < kPits; pit++) {
    if (cells_[seat * kSide + pit]) out.add(pit);
  }
}

bool Mancala::apply(int seat, JsonVariantConst move, GameContext&) {
  if (over() || seat != turn_ || !move.is<int>()) return false;
  int pit = move.as<int>();
  if (pit < 0 || pit >= kPits || !cells_[seat * kSide + pit]) return false;
  Sown sown = sow(cells_, seat, pit);
  from_ = seat * kSide + pit;
  to_ = sown.to;
  took_ = sown.took;
  if (!sown.again) turn_ = 1 - seat;
  return true;
}

void Mancala::view(int, JsonObject out) const {
  JsonArray pits = out["pits"].to<JsonArray>();
  for (int seeds : cells_) pits.add(seeds);
  if (over()) {
    out["turn"] = nullptr;
  } else {
    out["turn"] = turn_;
  }
  int lead = cells_[store(0)] - cells_[store(1)];
  if (over() && lead != 0) {
    out["winner"] = lead > 0 ? 0 : 1;
  } else {
    out["winner"] = nullptr;
  }
  if (from_ == kNone) {
    out["last"] = nullptr;
  } else {
    JsonObject last = out["last"].to<JsonObject>();
    int seat = from_ / kSide;
    last["seat"] = seat;
    last["from"] = from_;
    last["to"] = to_;
    last["took"] = took_;
    last["again"] = !over() && seat == turn_;
  }
}

void Mancala::save(JsonObject out) const {
  JsonArray pits = out["pits"].to<JsonArray>();
  for (int seeds : cells_) pits.add(seeds);
  out["turn"] = turn_;
  out["from"] = from_;
  out["to"] = to_;
  out["took"] = took_;
}

bool Mancala::restore(JsonObjectConst in) {
  JsonArrayConst pits = in["pits"];
  if (pits.size() != kCells || !in["turn"].is<int>() || !in["from"].is<int>() ||
      !in["to"].is<int>() || !in["took"].is<int>()) {
    return false;
  }
  int turn = in["turn"], from = in["from"], to = in["to"], took = in["took"];
  if (turn != 0 && turn != 1) return false;

  int loaded[kCells];
  int total = 0;
  for (int i = 0; i < kCells; i++) {
    if (!pits[i].is<int>()) return false;
    loaded[i] = pits[i];
    if (loaded[i] < 0 || loaded[i] > kSeeds) return false;
    total += loaded[i];
  }
  if (total != kSeeds) return false;
  // A game that has ended has been swept, so one side can't be empty alone.
  if (sideEmpty(loaded, 0) != sideEmpty(loaded, 1)) return false;

  if (from == kNone) {
    if (to != kNone || took != 0) return false;
  } else {
    if (from < 0 || from >= kCells || from % kSide == kPits) return false;
    if (to < 0 || to >= kCells || took < 0 || took > kSeeds) return false;
  }

  for (int i = 0; i < kCells; i++) cells_[i] = loaded[i];
  turn_ = turn;
  from_ = from;
  to_ = to;
  took_ = took;
  return true;
}
