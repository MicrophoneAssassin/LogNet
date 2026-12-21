#pragma once

#include <string>
#include <vector>

#include "games/cards.h"

// Counting for Cribbage, without any game state.
namespace crib {

using cards::Card;

int rankOf(Card card);   // 1 for an ace to 13 for a king
int valueOf(Card card);  // what it adds to a count: face cards are 10

// The points in a hand or crib, by kind.
struct Count {
  int fifteens = 0, pairs = 0, runs = 0, flush = 0, nobs = 0;
  int total() const { return fifteens + pairs + runs + flush + nobs; }
};

// Four cards and the starter. A crib only scores a flush of all five.
Count countHand(const std::vector<Card>& four, Card starter, bool isCrib);

// The points for the last card of a pile in the play. `pile` holds every card
// since the count was last 0. The point for a go or the last card isn't here.
struct Peg {
  int fifteen = 0, thirtyOne = 0, pairs = 0, run = 0;
  int total() const { return fifteen + thirtyOne + pairs + run; }
};
Peg pegPoints(const std::vector<Card>& pile);

}  // namespace crib
