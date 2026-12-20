#pragma once

#include <string>
#include <vector>

#include "game.h"
#include "games/forty_fives_rules.h"

// Auction 45s for 2 to 4 players: 2 or 3 each play for themselves, 4 play as
// two partnerships (seats 0 and 2 against 1 and 3). See docs/45s-rules.md.
//
// A move is one of:
//   "bid:20"         bid 15, 20, 25 or 30, higher than any bid so far
//   "pass"           pass in the bidding
//   "trump:H"        the winning bidder names trump: S, C, D or H
//   {"discard": m}   throw away cards and draw as many back. Bit i of m is the
//                    i-th card of the hand as view() shows it. The bidder holds
//                    the kitty too, so throws away at least 3, and ends with 5.
//   "KD"             play a card
//   "deal"           deal the next hand, once this one has been scored
class FortyFives : public Game {
 public:
  static constexpr int kTarget = 120;
  static constexpr int kTrick = 5;  // points for a trick, and for the best trump
  static constexpr int kHand = 5;
  static constexpr int kKitty = 3;

  const char* id() const override { return "forty_fives"; }
  const char* title() const override { return "Auction 45s"; }
  int minPlayers() const override { return 2; }
  int maxPlayers() const override { return 4; }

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
  enum Phase { Bid, Trump, Draw, Play, Scored };

  int sides() const { return players_ == 4 ? 2 : players_; }
  int sideOf(int seat) const { return seat % sides(); }
  int next(int seat) const { return (seat + 1) % players_; }
  bool seated(int seat) const { return seat >= 0 && seat < players_; }

  void deal(int dealer, GameContext* ctx);  // shuffles unless ctx is null
  Phase phase() const;
  int turn() const;  // -1 when nobody is to move

  // The bidding, in seat order from the dealer's left: 0 for a pass.
  int highBid() const;
  int bidder() const;  // -1 until someone has bid
  bool trumpKnown() const { return trump_ >= 0; }
  ff::Suit trump() const { return static_cast<ff::Suit>(trump_); }

  // The draw goes round from the dealer's left, with the bidder last.
  int drawer(int index) const;

  // The hand in the order view() shows it, which discard masks refer to.
  std::vector<ff::Card> shown(int seat) const;

  bool doBid(int seat, int amount, GameContext* ctx);
  bool doTrump(int seat, ff::Suit suit);
  bool doDiscard(int seat, const std::vector<ff::Card>& cards);
  bool doPlay(int seat, ff::Card card);
  std::vector<ff::Card> playableNow(int seat) const;

  // Everything about the tricks follows from the bidder and the cards played.
  int trickLeader(int trick) const;
  int trickWinner(int trick) const;
  int playerOf(int index) const;  // who plays, or played, the card at `index`
  int sideTricks(int side) const;
  int bestTrump() const;  // index into played_, or -1 if no trump was played
  int taken(int side) const;  // points taken in tricks this hand
  int change(int side) const;  // what this hand adds to the side's score
  bool made() const;           // whether the bidder's side made the bid
  bool handDone() const { return static_cast<int>(played_.size()) == kHand * players_; }
  int score(int side) const { return scores_[side] + (handDone() ? change(side) : 0); }
  int winner() const;  // a side, or -1 until the match is decided

  int players_ = 2;
  int scores_[kMaxSeats] = {};  // per side, before this hand
  int last_[kMaxSeats] = {};    // per side, what the hand before added
  bool hadLast_ = false;        // whether a hand has been scored yet
  bool redealt_ = false;        // everyone passed on the deal before this one
  int dealer_ = 0;
  ff::Card deck_[52] = {};
  int dealt_ = 0;  // cards taken from deck_ so far
  std::vector<int> bids_;
  int trump_ = -1;
  std::vector<std::vector<ff::Card>> discards_;  // in drawing order
  int drew_[kMaxSeats] = {};
  std::vector<ff::Card> hands_[kMaxSeats];
  std::vector<ff::Card> played_;  // this hand, in order
};
