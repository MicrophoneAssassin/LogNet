#pragma once

#include <ArduinoJson.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "game.h"
#include "host.h"
#include "saved.h"

// One table: a game, its seats, and a version number that goes up whenever the
// game or the seating changes. Every change is saved before it is announced.
//
// Each seat is empty, a person or a bot. A game starts by itself when every
// seat is filled. With fewer players, but enough, someone has to start it; they
// are then moved up to the first seats, and the others stay closed until it ends.
class Room {
 public:
  enum class Result { Ok, Taken, AlreadySeated, NotSeated, Stale, NotPlaying, InProgress, Illegal };

  using IsOnline = std::function<bool(const std::string& token)>;

  // Someone at the table, as setup is told. A bot has no token.
  struct Who {
    std::string token;
    std::string name;
  };
  // Fills in what the game is told before it starts. See Game::prepare().
  using Setup = std::function<void(const std::vector<Who>& who, JsonObject out)>;

  // For a game that knows nothing of rewards: says what finishing it earns with
  // this many people at the table, or returns false for nothing.
  using Prize = std::function<bool(int people, JsonObject stake, JsonObject loot)>;

  Room(std::unique_ptr<Game> game, Host& host, Setup setup = nullptr, Prize prize = nullptr);

  const char* id() const { return game_->id(); }
  uint32_t version() const { return version_; }
  int seatOf(const std::string& token) const;  // kSpectator if not seated
  // Each seat's player, or an empty string for a bot or an empty seat.
  std::vector<std::string> tokens() const;

  void load();

  Result sit(int seat, const std::string& token, const std::string& name);
  // Puts a bot in an empty seat. Only someone at the table can.
  Result addBot(int seat, const std::string& token);
  // The bots go too when the last person leaves.
  Result leave(const std::string& token);
  // Removes a bot, or a player whose phone was lost or replaced. The game is
  // kept, so whoever sits down next carries on from the same position.
  Result freeSeat(int seat, uint32_t version);
  // Ends the game and empties every seat. Anyone can, so a table that was
  // walked away from can be cleared.
  Result close(uint32_t version);
  // `version` may be older than the table's if this seat has had the same choice
  // since then, because players who choose at once can't wait for each other.
  Result act(const std::string& token, uint32_t version, JsonVariantConst move);
  // Begins the first game, or the next one.
  Result start(const std::string& token, uint32_t version);
  // Lets a bot move if one is due. Returns true if it did.
  bool tick();
  // Returns true if the name of a seated player changed.
  bool rename(const std::string& token, const std::string& name);

  void describe(const std::string& token, const IsOnline& online, JsonObject out) const;
  // The short version for the game list.
  void summarize(const std::string& token, const IsOnline& online, JsonObject out) const;
  bool saved() const { return file_.ok(); }

  // Rewards the players have earned that nobody has paid yet, oldest first:
  // {"id":...,"stake":...,"loot":...}. They are saved with the table until
  // forget(), so a power cut can't lose one. Pay one only once keep() is true.
  JsonArrayConst owed() const { return owed_.as<JsonArrayConst>(); }
  void forget();  // the oldest
  // Saves again if the last save failed. Returns whether the table is saved.
  bool keep();
  // What setup gave as "stake" for the present game; null if none has started.
  JsonVariantConst stake() const { return started_ ? stake_.as<JsonVariantConst>() : JsonVariantConst(); }
  // Ends the game with nothing earned. Everyone keeps their seat.
  void stop();

 private:
  struct Seat {
    std::string token;  // only people have one
    std::string name;
    bool bot = false;
    // The oldest version whose choice of moves is still this seat's. Not saved.
    uint32_t choosingSince = 0;
    bool person() const { return !token.empty(); }
    bool taken() const { return bot || person(); }
  };

  bool validSeat(int seat) const { return seat >= 0 && seat < static_cast<int>(seats_.size()); }
  int takenSeats() const;
  bool inProgress() const { return started_ && !game_->over(); }
  bool playing() const;  // in progress, with nobody missing
  bool canStart() const { return !inProgress() && takenSeats() >= game_->minPlayers(); }
  const char* state() const;
  void describeCommon(const std::string& token, const IsOnline& online, JsonObject out) const;
  GameContext context();
  Result fill(int seat, const Seat& who);
  std::string botName() const;
  // Makes the move, if it is legal, and saves it.
  bool play(int seat, JsonVariantConst move);
  // The moves a person in this seat has now, as text. Empty if there are none.
  std::string choices(int seat) const;
  void startGame();
  void clearTable();
  void owe(JsonVariantConst stake, JsonVariantConst loot);
  void collect();  // what the game has earned, once
  void commit();   // bump the version and save
  void save();
  // If only the game makes no sense, everything else is still restored, and the
  // table waits for a new one. Returns whether all of it was.
  bool restore(JsonObjectConst in);

  std::unique_ptr<Game> game_;
  Setup setup_;
  Prize prize_;
  Host& host_;
  Saved file_;
  std::vector<Seat> seats_;
  uint32_t version_ = 0;
  bool started_ = false;
  int players_ = 0;       // in the current game, in seats 0 to players_ - 1
  int lastStarter_ = -1;  // -1 until the first game; alternates after that
  JsonDocument stake_;
  JsonDocument owed_;
  bool collected_ = false;
  uint32_t changedMs_ = 0;   // when the version last went up
  bool botsIdle_ = false;    // no bot can move until something changes
};
