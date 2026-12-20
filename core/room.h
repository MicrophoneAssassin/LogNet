#pragma once

#include <ArduinoJson.h>

#include <functional>
#include <memory>
#include <string>

#include "game.h"
#include "host.h"
#include "saved.h"

// One table: a game, two seats, and a version number that goes up whenever the
// game or the seating changes. Every change is saved before it is announced.
class Room {
 public:
  enum class Result { Ok, Taken, AlreadySeated, NotSeated, Stale, NotPlaying, Illegal };

  using IsOnline = std::function<bool(const std::string& token)>;

  Room(std::unique_ptr<Game> game, Host& host);

  const char* id() const { return game_->id(); }
  uint32_t version() const { return version_; }
  int seatOf(const std::string& token) const;  // kSpectator if not seated

  void load();

  Result sit(int seat, const std::string& token, const std::string& name);
  Result leave(const std::string& token);
  // Empties a seat whose phone was lost or replaced. The game is kept, so
  // whoever sits down next carries on from the same position.
  Result freeSeat(int seat, uint32_t version);
  Result act(const std::string& token, uint32_t version, JsonVariantConst move);
  Result playAgain(const std::string& token, uint32_t version);
  // Returns true if the name of a seated player changed.
  bool rename(const std::string& token, const std::string& name);

  void describe(const std::string& token, const IsOnline& online, JsonObject out) const;
  // The short version for the game list.
  void summarize(const std::string& token, const IsOnline& online, JsonObject out) const;
  bool saved() const { return file_.ok(); }

 private:
  struct Seat {
    std::string token;
    std::string name;
    bool taken() const { return !token.empty(); }
  };

  bool full() const { return seats_[0].taken() && seats_[1].taken(); }
  bool playing() const { return started_ && full() && !game_->over(); }
  const char* state() const;
  void describeCommon(const std::string& token, const IsOnline& online, JsonObject out) const;
  GameContext context();
  void startGame();
  void clearSeat(int seat);
  void commit();  // bump the version and save
  bool restore(JsonObjectConst in);

  std::unique_ptr<Game> game_;
  Host& host_;
  Saved file_;
  Seat seats_[2];
  uint32_t version_ = 0;
  bool started_ = false;
  int lastStarter_ = -1;  // -1 until the first game; alternates after that
};
