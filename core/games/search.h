#pragma once

#include "game.h"

// Alpha-beta search for bots of two-player board games with nothing hidden.
//
// A Position is a small value that can be copied, with:
//   static constexpr int kMaxMoves;
//   int turn() const;               the seat to move, 0 or 1
//   int moves(int* out) const;      fills in the moves, best guesses first; returns how many
//   void play(int move);            makes one, and may leave the same seat to move
//   bool over() const;
//   int winner() const;             once over: the seat that won, or -1 for a draw
//   int evaluate(int seat) const;   how good an unfinished position looks for `seat`
namespace search {

constexpr int kWin = 1000000;  // more than any evaluate(), and than any depth on top

template <typename Position>
int value(const Position& position, int depth, int alpha, int beta);

// What `move` is worth to the seat making it, looking `depth` moves ahead,
// this one included. Quicker wins score higher, so a bot doesn't dawdle.
template <typename Position>
int moveValue(const Position& position, int move, int depth, int alpha, int beta) {
  int seat = position.turn();
  Position next = position;
  next.play(move);
  if (next.over()) {
    int winner = next.winner();
    if (winner < 0) return 0;
    return winner == seat ? kWin + depth : -(kWin + depth);
  }
  // An extra turn: still the same side's choice.
  if (next.turn() == seat) {
    return depth <= 1 ? next.evaluate(seat) : value(next, depth - 1, alpha, beta);
  }
  return depth <= 1 ? -next.evaluate(1 - seat) : -value(next, depth - 1, -beta, -alpha);
}

// The value of an unfinished position for the seat to move, kept within alpha
// and beta.
template <typename Position>
int value(const Position& position, int depth, int alpha, int beta) {
  int moves[Position::kMaxMoves];
  int count = position.moves(moves);
  for (int i = 0; i < count; i++) {
    int result = moveValue(position, moves[i], depth, alpha, beta);
    if (result > alpha) alpha = result;
    if (alpha >= beta) break;
  }
  return alpha;
}

// The index of the best of `legal`, whose entries are move numbers. Chooses at
// random between equally good ones.
template <typename Position>
size_t choose(const Position& position, JsonArrayConst legal, int depth, GameContext& ctx) {
  int best = -2 * kWin;
  size_t picks[Position::kMaxMoves];
  size_t count = 0;
  for (size_t i = 0; i < legal.size(); i++) {
    int result = moveValue(position, legal[i].as<int>(), depth, -2 * kWin, 2 * kWin);
    if (result > best) {
      best = result;
      count = 0;
    }
    if (result == best) picks[count++] = i;
  }
  return picks[ctx.next() % count];
}

}  // namespace search
