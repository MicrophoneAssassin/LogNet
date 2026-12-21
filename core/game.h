#pragma once

#include <ArduinoJson.h>

#include <cstddef>
#include <cstdint>

// Clock and randomness are passed in so tests are repeatable.
struct GameContext {
  uint32_t (*random)(void* source);
  void* source;
  uint32_t nowMs;

  uint32_t next() { return random(source); }
};

constexpr int kSpectator = -1;
constexpr int kMaxSeats = 4;

// Picks a move for a computer player: returns an index into `legal`, which is
// never empty. It is a plain function given only what a person in that seat
// would be sent, so it cannot look at hidden cards.
using Bot = size_t (*)(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx);

// Rules for one game of 2 to kMaxSeats players, who are seats 0, 1 and so on. A
// Game knows nothing about names, bots, connections or storage; Room handles
// those.
class Game {
 public:
  virtual ~Game() = default;

  virtual const char* id() const = 0;
  virtual const char* title() const = 0;

  virtual int minPlayers() const { return 2; }
  virtual int maxPlayers() const { return 2; }

  virtual Bot bot() const { return nullptr; }  // null if only people can play
  // How long a bot waits before its next move, so people can follow the game.
  virtual uint32_t botPauseMs() const { return 1000; }

  // Begin a new game. `starter` is the seat that goes first. `players` is
  // within the limits above, and save() must include it if it can vary.
  virtual void start(int players, int starter, GameContext& ctx) = 0;
  virtual bool over() const = 0;

  // Moves `seat` may make now, each in the form apply() accepts. If two seats
  // have moves at once, a tap made just before the other seat's move still counts
  // while this list stays the same. So if that move can start a new choice with
  // the same list, such as the next round, put something in the moves that differs.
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
