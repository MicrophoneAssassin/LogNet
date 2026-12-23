#pragma once

#include "games/cribbage.h"
#include "games/dungeon.h"
#include "games/farkle.h"
#include "games/forty_fives.h"
#include "games/four_in_a_row.h"
#include "games/mancala.h"
#include "games/tictactoe.h"
#include "games/yacht.h"
#include "hub.h"

// Every game LogNet offers. Both shells call this, so they always match.
inline void addAllGames(Hub& hub) {
  hub.addGame(std::make_unique<FortyFives>());
  hub.addGame(std::make_unique<TicTacToe>());
  hub.addGame(std::make_unique<FourInARow>());
  hub.addGame(std::make_unique<Yacht>());
  hub.addGame(std::make_unique<Farkle>());
  hub.addGame(std::make_unique<Cribbage>());
  hub.addGame(std::make_unique<Mancala>());
  hub.addGame(std::make_unique<Dungeon>());
}
