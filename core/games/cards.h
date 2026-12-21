#pragma once

#include <string>

// A deck of 52, for every card game.
namespace cards {

// 0 to 51: the ace to the king of spades, then clubs, diamonds and hearts.
// Written as rank then suit in messages and saves: "AH", "10S", "5D".
using Card = int;
constexpr Card kNoCard = -1;

enum Suit { Spades, Clubs, Diamonds, Hearts };

Suit suitOf(Card card);
char suitLetter(Suit suit);  // S, C, D or H
std::string cardCode(Card card);
Card parseCard(const std::string& code);  // kNoCard if it isn't a card

}  // namespace cards
