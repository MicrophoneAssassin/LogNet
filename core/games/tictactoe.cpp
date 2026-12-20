#include "games/tictactoe.h"

namespace {
constexpr int kLines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6},
                              {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};

// Wins if it can, blocks if it must, and otherwise plays anywhere. It misses
// forks on purpose, so it can be beaten.
size_t chooseCell(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  for (int player : {seat, 1 - seat}) {
    for (size_t i = 0; i < legal.size(); i++) {
      int cell = legal[i];
      for (const auto& line : kLines) {
        bool through = false;
        int owned = 0;
        for (int other : line) {
          through |= other == cell;
          owned += view["cells"][other].as<int>() == player;
        }
        if (through && owned == 2) return i;
      }
    }
  }
  return ctx.next() % legal.size();
}

}  // namespace

Bot TicTacToe::bot() const { return chooseCell; }

void TicTacToe::start(int, int starter, GameContext&) {
  for (int& cell : cells_) cell = kEmpty;
  starter_ = starter;
  turn_ = starter;
}

const int* TicTacToe::winningLine() const {
  for (const auto& line : kLines) {
    int first = cells_[line[0]];
    if (first != kEmpty && first == cells_[line[1]] && first == cells_[line[2]]) {
      return line;
    }
  }
  return nullptr;
}

int TicTacToe::moveCount() const {
  int count = 0;
  for (int cell : cells_) count += cell != kEmpty;
  return count;
}

bool TicTacToe::over() const { return winningLine() || moveCount() == 9; }

void TicTacToe::legalMoves(int seat, JsonArray out) const {
  if (over() || seat != turn_) return;
  for (int i = 0; i < 9; i++) {
    if (cells_[i] == kEmpty) out.add(i);
  }
}

bool TicTacToe::apply(int seat, JsonVariantConst move, GameContext&) {
  if (over() || seat != turn_ || !move.is<int>()) return false;
  int cell = move.as<int>();
  if (cell < 0 || cell > 8 || cells_[cell] != kEmpty) return false;
  cells_[cell] = seat;
  turn_ = 1 - seat;
  return true;
}

void TicTacToe::view(int, JsonObject out) const {
  JsonArray cells = out["cells"].to<JsonArray>();
  for (int cell : cells_) cells.add(cell);

  const int* line = winningLine();
  if (over()) {
    out["turn"] = nullptr;
  } else {
    out["turn"] = turn_;
  }
  if (line) {
    out["winner"] = cells_[line[0]];
    JsonArray won = out["line"].to<JsonArray>();
    for (int i = 0; i < 3; i++) won.add(line[i]);
  } else {
    out["winner"] = nullptr;
  }
}

void TicTacToe::save(JsonObject out) const {
  JsonArray cells = out["cells"].to<JsonArray>();
  for (int cell : cells_) cells.add(cell);
  out["starter"] = starter_;
}

bool TicTacToe::restore(JsonObjectConst in) {
  JsonArrayConst cells = in["cells"];
  if (cells.size() != 9 || !in["starter"].is<int>()) return false;
  int starter = in["starter"];
  if (starter != 0 && starter != 1) return false;

  int loaded[9];
  int count[2] = {0, 0};
  for (int i = 0; i < 9; i++) {
    if (!cells[i].is<int>()) return false;
    loaded[i] = cells[i];
    if (loaded[i] < kEmpty || loaded[i] > 1) return false;
    if (loaded[i] != kEmpty) count[loaded[i]]++;
  }
  // The starter is level with the other player or exactly one move ahead.
  int lead = count[starter] - count[1 - starter];
  if (lead != 0 && lead != 1) return false;

  for (int i = 0; i < 9; i++) cells_[i] = loaded[i];
  starter_ = starter;
  turn_ = lead == 0 ? starter : 1 - starter;
  return true;
}
