#pragma once

#include <string>
#include <vector>

#include "game.h"
#include "games/forty_fives_rules.h"

// Two-player 45s. Moves are strings:
//   "ready"    start the hand with the cards as dealt
//   "rob:7C"   give up the 7 of clubs for the turned-up card, and be ready
//   "KD"       play a card
//   "deal"     deal the next hand, once this one has been scored
class FortyFives : public Game {
 public:
  const char* id() const override { return "forty_fives"; }
  const char* title() const override { return "45s"; }

  Bot bot() const override;
  uint32_t botPauseMs() const override;
  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override { return winner() >= 0; }
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  static constexpr int kTarget = 45;
  static constexpr int kTrick = 5;  // points for a trick, and for the best trump

  void deal(int dealer, GameContext& ctx);
  std::vector<std::string> moves(int seat) const;

  ff::Suit trump() const { return ff::suitOf(turnUp_); }
  bool holds(int seat, ff::Card card) const;
  bool mayRob(int seat) const;
  bool bothReady() const { return ready_[0] && ready_[1]; }
  bool handDone() const { return played_.size() == 10; }

  // Everything about the tricks follows from the dealer and the cards played.
  int trickLeader(int trick) const;
  int trickWinner(int trick) const;
  int playerOf(int index) const;  // who plays, or played, the card at `index`
  int turn() const { return playerOf(static_cast<int>(played_.size())); }
  int tricksWon(int seat) const;
  int bestTrump() const;  // index into played_, or -1 if no trump was played
  int points(int seat) const;
  int score(int seat) const { return scores_[seat] + (handDone() ? points(seat) : 0); }
  int winner() const;  // -1 until the match is decided

  int scores_[2] = {0, 0};      // before this hand
  int lastPoints_[2] = {0, 0};  // from the hand before; both 0 if there wasn't one
  int dealer_ = 0;
  ff::Card turnUp_ = 0;  // its suit stays trump after it has been robbed
  int robber_ = -1;
  bool ready_[2] = {false, false};
  std::vector<ff::Card> hands_[2];
  std::vector<ff::Card> played_;  // this hand, in order
};
