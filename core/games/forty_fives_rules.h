#pragma once

#include <string>
#include <vector>

// Cards and trick rules for 45s, without any game state. See PLAN.md,
// "45s rules", for the house rules these follow.
namespace ff {

// 0 to 51. Written as rank then suit in messages and saves: "AH", "10S", "5D".
using Card = int;
constexpr Card kNoCard = -1;

enum Suit { Spades, Clubs, Diamonds, Hearts };

Suit suitOf(Card card);
std::string cardCode(Card card);
Card parseCard(const std::string& code);  // kNoCard if it isn't a card
char suitLetter(Suit suit);               // S, C, D or H

Card aceOf(Suit suit);
bool isTrump(Card card, Suit trump);  // the ace of hearts always is

// Higher is stronger. Any trump is above any plain card. Two plain cards can
// only be compared within one suit.
int strength(Card card, Suit trump);

// Whether the second card of a trick takes it from the card that was led.
bool beats(Card second, Card led, Suit trump);

// The cards that may be played from `hand`, given the card led or kNoCard.
std::vector<Card> playable(const std::vector<Card>& hand, Card led, Suit trump);

}  // namespace ff
