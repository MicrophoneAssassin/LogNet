#pragma once

#include "game.h"

// Kalah, the usual two-player Mancala, with 4 seeds in each of 12 pits. The
// cells run the way the seeds are sown: seat 0's pits and store, then seat 1's.
//
//        12 11 10  9  8  7        seat 1's pits
//     13                    6     the stores: seat 1's and seat 0's
//         0  1  2  3  4  5        seat 0's pits
//
// A move is one of the mover's own pits, 0 to 5, counted the same way, so pit
// 5 is always the one next to the mover's store.
class Mancala : public Game {
 public:
  static constexpr int kPits = 6;    // on each side
  static constexpr int kSide = 7;    // cells on each side, the store last
  static constexpr int kCells = 14;
  static constexpr int kSeeds = 48;
  static constexpr int kNone = -1;

  Mancala();

  const char* id() const override { return "mancala"; }
  const char* title() const override { return "Mancala"; }

  Bot bot() const override;
  uint32_t botPauseMs() const override { return 1400; }  // time to see where the seeds went
  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override;
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  int cells_[kCells];
  int turn_ = 0;
  // The latest move, for the page to mark: the pit it was taken from, the cell
  // the last seed landed in, and how many seeds it captured.
  int from_ = kNone;
  int to_ = kNone;
  int took_ = 0;
};
