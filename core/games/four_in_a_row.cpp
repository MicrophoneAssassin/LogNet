#include "games/four_in_a_row.h"

namespace {
constexpr int kColumns = FourInARow::kColumns;
constexpr int kRows = FourInARow::kRows;
constexpr int kCells = FourInARow::kCells;
constexpr int kEmpty = FourInARow::kEmpty;

// The four directions a line can run: right, down, down-right, down-left.
constexpr int kSteps[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};

bool inside(int row, int column) {
  return row >= 0 && row < kRows && column >= 0 && column < kColumns;
}

// Calls visit(cells) with the four cell numbers of every possible line of four.
template <typename Visit>
void eachWindow(Visit visit) {
  for (int row = 0; row < kRows; row++) {
    for (int column = 0; column < kColumns; column++) {
      for (const auto& step : kSteps) {
        if (!inside(row + 3 * step[0], column + 3 * step[1])) continue;
        int cells[4];
        for (int i = 0; i < 4; i++) cells[i] = (row + i * step[0]) * kColumns + column + i * step[1];
        visit(cells);
      }
    }
  }
}

// The seat with four in a row, or kEmpty. If `line` is given, it is set true
// for every cell in one of that seat's lines.
int findWinner(const int* board, bool* line = nullptr) {
  int winner = kEmpty;
  eachWindow([&](const int* cells) {
    int first = board[cells[0]];
    if (first == kEmpty || (winner != kEmpty && first != winner)) return;
    for (int i = 1; i < 4; i++) {
      if (board[cells[i]] != first) return;
    }
    winner = first;
    if (line) {
      for (int i = 0; i < 4; i++) line[cells[i]] = true;
    }
  });
  return winner;
}

bool hasLine(const int* board, int seat) {
  bool found = false;
  eachWindow([&](const int* cells) {
    bool all = true;
    for (int i = 0; i < 4; i++) all &= board[cells[i]] == seat;
    found |= all;
  });
  return found;
}

// The cell a disc dropped in `column` lands in, or kEmpty if it is full.
int landing(const int* board, int column) {
  for (int row = kRows - 1; row >= 0; row--) {
    if (board[row * kColumns + column] == kEmpty) return row * kColumns + column;
  }
  return kEmpty;
}

// Whether the disc in `cell` is part of four in a row.
bool winsThrough(const int* board, int cell) {
  int row = cell / kColumns, column = cell % kColumns, seat = board[cell];
  for (const auto& step : kSteps) {
    int run = 1;
    for (int sign : {1, -1}) {
      int r = row + sign * step[0], c = column + sign * step[1];
      while (inside(r, c) && board[r * kColumns + c] == seat) {
        run++;
        r += sign * step[0];
        c += sign * step[1];
      }
    }
    if (run >= 4) return true;
  }
  return false;
}

// --- Bot ---------------------------------------------------------------------

// It looks four discs ahead: its own, the reply, its next and the next reply.
// That sees every immediate win and threat, but not traps set further back, so
// it can be beaten.
constexpr int kDepth = 4;
constexpr int kWin = 1000000;
constexpr int kOrder[kColumns] = {3, 2, 4, 1, 5, 0, 6};  // centre first prunes more

// How good the board looks for `seat`, from open lines and the centre column.
int evaluate(const int* board, int seat) {
  int score = 0;
  for (int row = 0; row < kRows; row++) {
    int disc = board[row * kColumns + kColumns / 2];
    if (disc == seat) score += 3;
    if (disc == 1 - seat) score -= 3;
  }
  eachWindow([&](const int* cells) {
    int mine = 0, theirs = 0;
    for (int i = 0; i < 4; i++) {
      mine += board[cells[i]] == seat;
      theirs += board[cells[i]] == 1 - seat;
    }
    if (mine && theirs) return;
    if (mine == 3) score += 5;
    if (mine == 2) score += 2;
    if (theirs == 3) score -= 5;
    if (theirs == 2) score -= 2;
  });
  return score;
}

// The value of the board for `seat`, who moves next: negamax with alpha-beta.
// Quicker wins score higher, so the bot doesn't dawdle.
int search(int* board, int seat, int depth, int alpha, int beta) {
  if (depth == 0) return evaluate(board, seat);
  bool moved = false;
  for (int column : kOrder) {
    int cell = landing(board, column);
    if (cell == kEmpty) continue;
    moved = true;
    board[cell] = seat;
    int value = winsThrough(board, cell) ? kWin + depth : -search(board, 1 - seat, depth - 1, -beta, -alpha);
    board[cell] = kEmpty;
    if (value > alpha) alpha = value;
    if (alpha >= beta) break;
  }
  return moved ? alpha : 0;  // a full board is a draw
}

// Picks the best column, choosing at random between equally good ones.
size_t chooseColumn(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  int board[kCells];
  for (int i = 0; i < kCells; i++) board[i] = view["cells"][i] | kEmpty;

  int best = -2 * kWin;
  size_t picks[kColumns];
  size_t count = 0;
  for (size_t i = 0; i < legal.size(); i++) {
    int cell = landing(board, legal[i].as<int>());
    board[cell] = seat;
    int value = winsThrough(board, cell) ? kWin + kDepth : -search(board, 1 - seat, kDepth - 1, -2 * kWin, 2 * kWin);
    board[cell] = kEmpty;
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

FourInARow::FourInARow() {
  for (int& cell : cells_) cell = kEmpty;
}

Bot FourInARow::bot() const { return chooseColumn; }

void FourInARow::start(int, int starter, GameContext&) {
  for (int& cell : cells_) cell = kEmpty;
  starter_ = starter;
  turn_ = starter;
  last_ = kEmpty;
}

int FourInARow::moveCount() const {
  int count = 0;
  for (int cell : cells_) count += cell != kEmpty;
  return count;
}

bool FourInARow::over() const { return findWinner(cells_) != kEmpty || moveCount() == kCells; }

void FourInARow::legalMoves(int seat, JsonArray out) const {
  if (over() || seat != turn_) return;
  for (int column = 0; column < kColumns; column++) {
    if (cells_[column] == kEmpty) out.add(column);
  }
}

bool FourInARow::apply(int seat, JsonVariantConst move, GameContext&) {
  if (over() || seat != turn_ || !move.is<int>()) return false;
  int column = move.as<int>();
  if (column < 0 || column >= kColumns) return false;
  int cell = landing(cells_, column);
  if (cell == kEmpty) return false;
  cells_[cell] = seat;
  last_ = cell;
  turn_ = 1 - seat;
  return true;
}

void FourInARow::view(int, JsonObject out) const {
  JsonArray cells = out["cells"].to<JsonArray>();
  for (int cell : cells_) cells.add(cell);
  if (last_ == kEmpty) {
    out["last"] = nullptr;
  } else {
    out["last"] = last_;
  }

  bool line[kCells] = {};
  int winner = findWinner(cells_, line);
  if (over()) {
    out["turn"] = nullptr;
  } else {
    out["turn"] = turn_;
  }
  if (winner == kEmpty) {
    out["winner"] = nullptr;
  } else {
    out["winner"] = winner;
    JsonArray won = out["line"].to<JsonArray>();
    for (int i = 0; i < kCells; i++) {
      if (line[i]) won.add(i);
    }
  }
}

void FourInARow::save(JsonObject out) const {
  JsonArray cells = out["cells"].to<JsonArray>();
  for (int cell : cells_) cells.add(cell);
  out["starter"] = starter_;
  out["last"] = last_;
}

bool FourInARow::restore(JsonObjectConst in) {
  JsonArrayConst cells = in["cells"];
  if (cells.size() != kCells || !in["starter"].is<int>()) return false;
  int starter = in["starter"];
  if (starter != 0 && starter != 1) return false;

  int loaded[kCells];
  int count[2] = {0, 0};
  for (int i = 0; i < kCells; i++) {
    if (!cells[i].is<int>()) return false;
    loaded[i] = cells[i];
    if (loaded[i] < kEmpty || loaded[i] > 1) return false;
    if (loaded[i] != kEmpty) count[loaded[i]]++;
  }
  // Discs rest on the bottom or on another disc.
  for (int i = 0; i < kCells - kColumns; i++) {
    if (loaded[i] != kEmpty && loaded[i + kColumns] == kEmpty) return false;
  }
  // The starter is level with the other player or exactly one move ahead.
  int lead = count[starter] - count[1 - starter];
  if (lead != 0 && lead != 1) return false;
  int turn = lead == 0 ? starter : 1 - starter;

  // Only one player can have won, since play stops at the first line.
  if (hasLine(loaded, 0) && hasLine(loaded, 1)) return false;

  // The latest disc, if given, is on top of its column and belongs to the
  // player who moved last. Saves without it just lose the marker.
  int last = in["last"] | kEmpty;
  if (last != kEmpty) {
    if (last < 0 || last >= kCells || loaded[last] != 1 - turn) return false;
    if (last >= kColumns && loaded[last - kColumns] != kEmpty) return false;
  }

  for (int i = 0; i < kCells; i++) cells_[i] = loaded[i];
  starter_ = starter;
  turn_ = turn;
  last_ = last;
  return true;
}
