#pragma once

#include <ArduinoJson.h>
#include <unity.h>

#include "game.h"

// Has the game's bot make one move for `seat`, the way Room does. Returns false
// if the seat has nothing to do. Fails the test if the move isn't legal.
inline bool botMove(Game& game, int seat, GameContext& ctx) {
  JsonDocument legal, view;
  game.legalMoves(seat, legal.to<JsonArray>());
  if (legal.size() == 0) return false;
  game.view(seat, view.to<JsonObject>());
  size_t choice = game.bot()(seat, view.as<JsonObjectConst>(), legal.as<JsonArrayConst>(), ctx);
  TEST_ASSERT_TRUE(choice < legal.size());
  TEST_ASSERT_TRUE(game.apply(seat, legal[choice].as<JsonVariantConst>(), ctx));
  return true;
}

// Makes any legal move, as a player to measure a bot against.
inline bool randomMove(Game& game, int seat, GameContext& ctx) {
  JsonDocument legal;
  game.legalMoves(seat, legal.to<JsonArray>());
  if (legal.size() == 0) return false;
  size_t choice = ctx.next() % legal.size();
  TEST_ASSERT_TRUE(game.apply(seat, legal[choice].as<JsonVariantConst>(), ctx));
  return true;
}
