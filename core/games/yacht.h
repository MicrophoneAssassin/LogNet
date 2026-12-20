#pragma once

#include "game.h"

// Five dice, up to three rolls a turn, and twelve boxes on a score sheet to
// fill, one per turn. Two to four players.
//
// A move is one of two objects:
//   {"roll": keep}    roll the dice not kept. `keep` is a bit mask, bit i set to
//                     keep die i. The first roll of a turn must be {"roll":0}.
//   {"score": box}    write the dice in box 0 to 11 and end the turn.
//
// Boxes: 0-5 are ones to sixes, then Choice, Four of a Kind, Full House, Little
// Straight, Big Straight and Yacht.
class Yacht : public Game {
 public:
  static constexpr int kDice = 5;
  static constexpr int kBoxes = 12;
  static constexpr int kRolls = 3;
  static constexpr int kUnused = -1;

  static constexpr int kChoice = 6, kFourKind = 7, kFullHouse = 8, kLittle = 9, kBig = 10, kYacht = 11;
  static constexpr int kBonusNeeded = 63;
  static constexpr int kBonus = 35;

  Yacht();

  const char* id() const override { return "yacht"; }
  const char* title() const override { return "Yacht"; }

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
  int filled(int seat) const;

  int players_ = 2;
  int starter_ = 0;
  int turn_ = 0;
  int dice_[kDice] = {};  // 1 to 6, or all 0 before the first roll of a turn
  int kept_ = 0;          // the mask of the latest roll, for the page to show
  int rollsLeft_ = kRolls;
  int sheet_[kMaxSeats][kBoxes];
};
