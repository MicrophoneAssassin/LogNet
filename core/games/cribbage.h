#pragma once

#include <vector>

#include "game.h"
#include "games/cribbage_rules.h"

// Six-card Cribbage for two, to 121. Counting is automatic, and so is saying
// "go", so nobody can miss points.
//
// A move is one of:
//   {"crib": m}   throw two cards to the crib. Bit i of m is the i-th card of the
//                 hand as view() shows it. Both players do this at once.
//   "7D"          play a card
//   "deal"        deal the next hand, once this one has been counted
class Cribbage : public Game {
 public:
  static constexpr int kTarget = 121;
  static constexpr int kDealt = 6;
  static constexpr int kHand = 4;
  static constexpr int kLimit = 31;

  const char* id() const override { return "cribbage"; }
  const char* title() const override { return "Cribbage"; }

  Bot bot() const override;
  uint32_t botPauseMs() const override;
  // The starter is the first to play, so the other player deals first.
  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override { return winner() >= 0; }
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  enum Phase { Discard, Play, Scored };

  struct Played {
    int seat;
    cards::Card card;
    int count;  // after this card
    crib::Peg peg;
    int last;  // 1 for a go or the last card
  };
  struct Counted {
    int seat;
    bool isCrib;
    crib::Count count;
  };

  Phase phase() const;
  int winner() const;
  int count() const { return pile_ < played_.size() ? played_.back().count : 0; }
  cards::Card starterCard() const { return deck_[2 * kDealt]; }
  bool canPlay(int seat) const;
  std::vector<cards::Card> cribCards() const;

  void shuffle(GameContext& ctx);
  void deal(int dealer);  // from deck_
  void award(int seat, int points);
  bool doCrib(int seat, const std::vector<cards::Card>& two);
  bool doPlay(int seat, cards::Card card);
  void countHands();

  // Saved: the match when the hand was dealt, the deck, and each choice since.
  int dealer_ = 0;
  int base_[2] = {}, baseBack_[2] = {};
  cards::Card deck_[52] = {};
  std::vector<cards::Card> thrown_[2];  // to the crib
  std::vector<Played> played_;

  // Worked out from those.
  int score_[2] = {};
  int back_[2] = {};  // where the back peg is: the score before the last points
  std::vector<cards::Card> kept_[2], hands_[2];  // sorted
  size_t pile_ = 0;  // where in played_ the present pile starts
  int turn_ = -1;    // in the play
  std::vector<Counted> counted_;
};
