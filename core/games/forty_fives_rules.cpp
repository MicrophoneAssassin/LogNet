#include "games/forty_fives_rules.h"

#include <cstring>

namespace ff {
namespace {

constexpr char kRanks[] = "A23456789TJQK";  // T is written "10" outside this file
constexpr char kSuits[] = "SCDH";

// High to low. * is the ace of hearts, whatever suit is trump.
constexpr char kBlackTrumps[] = "5J*AKQ2346789T";
constexpr char kRedTrumps[] = "5J*AKQT9876432";
constexpr char kBlackPlain[] = "KQJA23456789T";
constexpr char kRedPlain[] = "KQJT98765432A";

char rankOf(Card card) { return kRanks[card % 13]; }
bool isRed(Suit suit) { return suit == Diamonds || suit == Hearts; }

// The 5, the jack and the ace of hearts may be held back from a lower trump.
bool mayHoldBack(Card card, Card led, Suit trump) {
  bool special = card == aceOf(Hearts) || rankOf(card) == '5' || rankOf(card) == 'J';
  return special && strength(card, trump) > strength(led, trump);
}

}  // namespace

Suit suitOf(Card card) { return static_cast<Suit>(card / 13); }

char suitLetter(Suit suit) { return kSuits[suit]; }

std::string cardCode(Card card) {
  char rank = rankOf(card);
  return (rank == 'T' ? std::string("10") : std::string(1, rank)) + suitLetter(suitOf(card));
}

Card parseCard(const std::string& code) {
  for (Card card = 0; card < 52; card++) {
    if (cardCode(card) == code) return card;
  }
  return kNoCard;
}

Card aceOf(Suit suit) { return suit * 13; }

bool isTrump(Card card, Suit trump) { return suitOf(card) == trump || card == aceOf(Hearts); }

int strength(Card card, Suit trump) {
  if (isTrump(card, trump)) {
    const char* order = isRed(trump) ? kRedTrumps : kBlackTrumps;
    char symbol = card == aceOf(Hearts) ? '*' : rankOf(card);
    return 100 - static_cast<int>(strchr(order, symbol) - order);
  }
  const char* order = isRed(suitOf(card)) ? kRedPlain : kBlackPlain;
  return 50 - static_cast<int>(strchr(order, rankOf(card)) - order);
}

bool beats(Card second, Card led, Suit trump) {
  bool comparable = isTrump(second, trump) || suitOf(second) == suitOf(led);
  return comparable && strength(second, trump) > strength(led, trump);
}

std::vector<Card> playable(const std::vector<Card>& hand, Card led, Suit trump) {
  if (led == kNoCard) return hand;
  bool trumpLed = isTrump(led, trump);
  bool mustFollow = false;
  for (Card card : hand) {
    if (trumpLed) {
      mustFollow |= isTrump(card, trump) && !mayHoldBack(card, led, trump);
    } else {
      // The ace of hearts is a trump, so it never has to follow hearts.
      mustFollow |= !isTrump(card, trump) && suitOf(card) == suitOf(led);
    }
  }
  if (!mustFollow) return hand;

  std::vector<Card> allowed;
  for (Card card : hand) {
    if (isTrump(card, trump) || (!trumpLed && suitOf(card) == suitOf(led))) {
      allowed.push_back(card);
    }
  }
  return allowed;
}

}  // namespace ff
