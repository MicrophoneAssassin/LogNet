#pragma once

#include "game.h"

// Six dice, pushing your luck. On your turn you roll, set aside scoring dice,
// and either roll the rest again or bank the turn's points. A roll with nothing
// to score is a Farkle and loses the turn's points. First to 10000 starts the
// last round. Two to four players.
//
// House rules (the HELP text in web/games/farkle must say the same):
//   * Single 1 is 100, single 5 is 50. Three of a kind is 100 times the face
//     (three 1s are 1000). Each extra die doubles it: four is twice three, five
//     four times, six eight times.
//   * 1-2-3-4-5-6 and three different pairs are worth 1500, but only taken as
//     all six dice at once.
//   * Every die you set aside must score. Set aside at least one per roll.
//   * Hot dice: setting aside all six lets you roll all six again.
//   * You need 500 in one turn to get on the board. After that, any amount.
//   * Reach 10000 and every other player gets one last turn. Highest wins.
//
// A move is one of:
//   "roll"           roll the dice not set aside (the start of a turn, or after
//                    setting some aside).
//   {"take": mask}   set aside the dice in `mask`, bit i for die i, which must be
//                    rolled dice that all score.
//   "bank"           add the turn's points to your score and end the turn.
class Farkle : public Game {
 public:
  static constexpr int kDice = 6;
  static constexpr int kAll = (1 << kDice) - 1;
  static constexpr int kTarget = 10000;
  static constexpr int kEntry = 500;

  // What the dice in `mask` are worth if every one of them scores, else 0.
  static int worth(const int* dice, int mask);

  const char* id() const override { return "farkle"; }
  const char* title() const override { return "Farkle"; }

  int minPlayers() const override { return 2; }
  int maxPlayers() const override { return 4; }

  Bot bot() const override;
  uint32_t botPauseMs() const override { return 1200; }  // long enough to see the dice

  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override;
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

 private:
  void endTurn();

  int players_ = 2;
  int starter_ = 0;
  int turn_ = 0;
  int dice_[kDice] = {};  // 1 to 6, or 0 for a die not showing
  int held_ = 0;          // mask of dice set aside this turn
  bool rolled_ = false;   // dice are showing and something must be set aside
  int points_ = 0;        // this turn's points, not yet banked
  int scores_[kMaxSeats] = {};
  int farkled_ = -1;  // the seat that just lost a turn, until the next move
  int final_ = -1;    // the seat that reached the target, once someone has
};
