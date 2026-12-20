#pragma once

#include "game.h"

// Seat 0 plays X and seat 1 plays O. A move is a cell number:
//   0 1 2
//   3 4 5
//   6 7 8
class TicTacToe : public Game {
 public:
  const char* id() const override { return "tictactoe"; }
  const char* title() const override { return "Tic-Tac-Toe"; }

  Bot bot() const override;
  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override;
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  static constexpr int kEmpty = -1;

  const int* winningLine() const;
  int moveCount() const;

  int cells_[9] = {kEmpty, kEmpty, kEmpty, kEmpty, kEmpty,
                   kEmpty, kEmpty, kEmpty, kEmpty};
  int starter_ = 0;
  int turn_ = 0;
};
