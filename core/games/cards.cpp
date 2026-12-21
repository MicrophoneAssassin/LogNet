#include "games/cards.h"

#include <string_view>

namespace cards {
namespace {
constexpr char kRanks[] = "A23456789TJQK";  // T is written "10" outside this file
constexpr char kSuits[] = "SCDH";
}  // namespace

Suit suitOf(Card card) { return static_cast<Suit>(card / 13); }

char suitLetter(Suit suit) { return kSuits[suit]; }

std::string cardCode(Card card) {
  char rank = kRanks[card % 13];
  return (rank == 'T' ? std::string("10") : std::string(1, rank)) + suitLetter(suitOf(card));
}

Card parseCard(const std::string& code) {
  size_t length = code.size();
  if (length < 2 || length > 3) return kNoCard;
  char letter = code[0];
  if (length == 3) {
    if (code[0] != '1' || code[1] != '0') return kNoCard;
    letter = 'T';
  } else if (letter == 'T') {
    return kNoCard;  // only ever written "10"
  }
  size_t rank = std::string_view(kRanks).find(letter);
  size_t suit = std::string_view(kSuits).find(code[length - 1]);
  if (rank == std::string_view::npos || suit == std::string_view::npos) return kNoCard;
  return static_cast<Card>(suit * 13 + rank);
}

}  // namespace cards
