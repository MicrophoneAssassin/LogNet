#include "games/cribbage_rules.h"

#include <algorithm>

namespace crib {

int rankOf(Card card) { return card % 13 + 1; }
int valueOf(Card card) { return std::min(rankOf(card), 10); }

Count countHand(const std::vector<Card>& four, Card starter, bool isCrib) {
  Count count;
  // An array, not a vector: the bot counts hundreds of hands for each discard,
  // and allocating for each one is slow on the board.
  constexpr int size = 5;
  const Card all[size] = {four[0], four[1], four[2], four[3], starter};

  for (int mask = 1; mask < 1 << size; mask++) {
    int sum = 0;
    for (int i = 0; i < size; i++) {
      if (mask >> i & 1) sum += valueOf(all[i]);
    }
    if (sum == 15) count.fifteens += 2;
  }

  int held[15] = {};  // by rank, with an empty one at each end
  for (Card card : all) held[rankOf(card)]++;
  for (int number : held) count.pairs += number * (number - 1);
  int length = 0, ways = 1;
  for (int rank = 1; rank <= 14; rank++) {
    if (held[rank]) {
      length++;
      ways *= held[rank];
    } else {
      if (length >= 3) count.runs += length * ways;
      length = 0;
      ways = 1;
    }
  }

  cards::Suit suit = cards::suitOf(four[0]);
  bool same = std::all_of(four.begin(), four.end(), [suit](Card card) { return cards::suitOf(card) == suit; });
  if (same && cards::suitOf(starter) == suit) {
    count.flush = 5;
  } else if (same && !isCrib) {
    count.flush = 4;
  }
  for (Card card : four) {
    if (rankOf(card) == 11 && cards::suitOf(card) == cards::suitOf(starter)) count.nobs = 1;
  }
  return count;
}

Peg pegPoints(const std::vector<Card>& pile) {
  Peg peg;
  int size = static_cast<int>(pile.size()), sum = 0;
  if (size == 0) return peg;
  for (Card card : pile) sum += valueOf(card);
  if (sum == 15) peg.fifteen = 2;
  if (sum == 31) peg.thirtyOne = 2;

  int same = 1;
  while (same < size && rankOf(pile[size - 1 - same]) == rankOf(pile[size - 1])) same++;
  peg.pairs = same * (same - 1);

  // The longest run made by the latest cards, in any order.
  int low = 14, high = 0, seen = 0;
  for (int length = 1; length <= size; length++) {
    int rank = rankOf(pile[size - length]);
    if (seen >> rank & 1) break;
    seen |= 1 << rank;
    low = std::min(low, rank);
    high = std::max(high, rank);
    if (length >= 3 && high - low == length - 1) peg.run = length;
  }
  return peg;
}

}  // namespace crib
