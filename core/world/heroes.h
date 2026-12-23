#pragma once

#include <ArduinoJson.h>

#include <string>
#include <vector>

#include "world/shop.h"

// Everyone's dungeon characters, which last all trip, and what the next delve
// takes along. See "Characters" in docs/bobtown.md. A table works on a copy, and
// what it earns comes back through World::pay().
class Heroes {
 public:
  static constexpr size_t kMax = 16;

  // Someone at the table. A bot has no token.
  struct Seat {
    std::string token;
    std::string name;
  };

  void start() { *this = Heroes(); }

  // Handles {"do":...}; see act() in heroes.cpp. Returns null, or the reason it
  // was refused, having changed nothing.
  const char* act(const Shop::Player& player, JsonObjectConst in, Stores& stores, Report& report);
  static bool handles(const char* what);

  // Who goes on a delve, for Dungeon::prepare(). People without a hero get one,
  // and bots are hired hands in a class the party lacks. Adds the number of each
  // person's hero to `ids`.
  void party(const std::vector<Seat>& seats, JsonArray out, JsonArray ids);
  void levelUp(int hero);
  std::string names(JsonArrayConst ids) const;

  int packed(const Stores& stores) const;  // 1 + the meal to bring, or 0
  void unpack() { packed_ = 0; }

  // `seated` is who has each seat at the table, so the page can tell which hero
  // sits where even if two share a name.
  void describe(const std::string& token, const std::vector<std::string>& seated, const Stores& stores,
                JsonObject out) const;
  void save(JsonObject out) const;
  void restore(JsonObjectConst in);

 private:
  struct Hero {
    std::string token;
    std::string name;
    int cls;
    int level;
    int gear;
  };

  Hero* find(const std::string& token);
  Hero* create(const std::string& token, const std::string& name, int cls);

  std::vector<Hero> heroes_;  // never removed, so its place here is its number
  int packed_ = 0;
};
