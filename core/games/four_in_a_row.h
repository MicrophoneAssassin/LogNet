#pragma once

#include "game.h"

// Seat 0 plays the solid disc and seat 1 the ring. A move is a column number, 0 to 6,
// and the disc falls to the lowest empty cell in it. Cells are numbered from
// the top left, row by row:
//    0  1  2  3  4  5  6
//    7  8  9 10 11 12 13
//   ...
//   35 36 37 38 39 40 41
class FourInARow : public Game {
 public:
  static constexpr int kColumns = 7;
  static constexpr int kRows = 6;
  static constexpr int kCells = kColumns * kRows;
  static constexpr int kEmpty = -1;

  FourInARow();

  const char* id() const override { return "four_in_a_row"; }
  const char* title() const override { return "Four in a Row"; }

  Bot bot() const override;
  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override;
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  int moveCount() const;

  int cells_[kCells];
  int starter_ = 0;
  int turn_ = 0;
  int last_ = kEmpty;  // the cell of the latest disc, for the page to mark
};
