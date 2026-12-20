#pragma once

#include <ArduinoJson.h>

#include <cstdint>

// Clock and randomness are passed in so tests are repeatable.
struct GameContext {
  uint32_t (*random)(void* source);
  void* source;
  uint32_t nowMs;

  uint32_t next() { return random(source); }
};

constexpr int kSpectator = -1;

// Rules for one two-player game. Players are seat 0 and seat 1. A Game knows
// nothing about names, connections or storage; Room handles those.
class Game {
 public:
  virtual ~Game() = default;

  virtual const char* id() const = 0;
  virtual const char* title() const = 0;

  // Begin a new game. `starter` is the seat that goes first.
  virtual void start(int starter, GameContext& ctx) = 0;
  virtual bool over() const = 0;

  // Moves `seat` may make now, each in the form apply() accepts.
  virtual void legalMoves(int seat, JsonArray out) const = 0;

  // Returns false and changes nothing if the move is not legal.
  virtual bool apply(int seat, JsonVariantConst move, GameContext& ctx) = 0;

  // Only what `viewer` may know: a seat number or kSpectator.
  virtual void view(int viewer, JsonObject out) const = 0;

  // save() writes the full state, secrets included. restore() returns false if
  // the data does not describe a valid state.
  virtual void save(JsonObject out) const = 0;
  virtual bool restore(JsonObjectConst in) = 0;
};
