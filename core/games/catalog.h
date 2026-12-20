#pragma once

#include "games/tictactoe.h"
#include "hub.h"

// Every game LogNet offers. Both shells call this, so they always match.
inline void addAllGames(Hub& hub) { hub.addGame(std::make_unique<TicTacToe>()); }
