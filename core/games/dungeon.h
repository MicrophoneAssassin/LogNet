#pragma once

#include <array>
#include <string>
#include <vector>

#include "game.h"

// Bobtown's dungeon: a delve of eight rooms and a boss for two to four heroes,
// with a campfire after the third and sixth rooms. See "Dungeon" in
// docs/bobtown.md. Its page is web/world/dungeon.js.
//
// Every move carries "n", which goes up each time the party gets something new to
// decide, so a late tap can't count for the next decision. In a fight:
//   {"n":N,"do":"attack","at":e}   hit enemy e
//   {"n":N,"do":"skill"}           the fighter's cleave or the mage's blast
//   {"n":N,"do":"skill","at":e}    the scout's aimed shot
//   {"n":N,"do":"guard"}           take half damage
//   {"n":N,"do":"step"}            move between the front and back rows
//   {"n":N,"do":"reroll"}          roll your die again
// Everywhere else, {"n":N,"pick":k} picks one of the options on offer.
//
// Picks are shown to the party and can be changed until the last one is in. A
// hired hand, which is any hero a bot is playing, can't change its pick, and doesn't
// vote while anyone else can.
class Dungeon : public Game {
 public:
  enum Class { kFighter, kScout, kMage, kClasses };
  enum Phase { kPath, kFight, kTrap, kDoor, kEvent, kCamp, kOver };
  enum Outcome { kNone, kWon, kLost, kHome };
  enum Meal { kNoMeal, kTrailMix, kPancakes, kStew, kFriedFish, kChowder, kShoreDinner, kMealCount };

  static constexpr int kMaxLevel = 5;
  static constexpr int kMaxGear = 3;
  static constexpr int kRooms = 8;  // not counting the campfires and the boss
  static constexpr int kStages = kRooms + 3;
  static constexpr int kKinds = 10;  // of enemy, not counting the boss
  static constexpr int kBoss = kKinds;
  static constexpr int kEvents = 4;
  static constexpr size_t kSwept = 2;  // enemies a cleave or blast hits: the weakest in reach
  static constexpr int kWays = 3;  // ways past a trap, or words for a door

  struct Member {
    std::string name;  // the class, if left empty
    Class cls = kFighter;
    int level = 1;
    int gear = 0;
    bool hired = false;
  };

  // Who goes, for the next start(). Seats beyond the list get a level 1 hero.
  void setParty(const std::vector<Member>& party) { wanted_ = party; }
  void setDelve(bool night, Meal meal) {
    wantNight_ = night;
    wantMeal_ = meal;
  }

  static int health(Class cls, int level, int gear);

  // {"night":...,"meal":...,"party":[{"name":...,"cls":...,"level":...,
  // "gear":...,"hired":...}]}
  void prepare(JsonObjectConst in) override;
  bool inBobtown() const override { return true; }
  bool startsWhenFull() const override { return false; }  // there's a meal to pick
  bool reward(JsonObject out) const override;
  void takeOver(int seat, bool bot, GameContext& ctx) override;
  bool awaits(int seat) const override;

  const char* id() const override { return "dungeon"; }
  const char* title() const override { return "Dungeon"; }
  int maxPlayers() const override { return kMaxSeats; }
  Bot bot() const override;
  uint32_t botPauseMs() const override { return 900; }

  void start(int players, int starter, GameContext& ctx) override;
  bool over() const override { return phase_ == kOver; }
  void legalMoves(int seat, JsonArray out) const override;
  bool apply(int seat, JsonVariantConst move, GameContext& ctx) override;
  void view(int viewer, JsonObject out) const override;
  void save(JsonObject out) const override;
  bool restore(JsonObjectConst in) override;

  Outcome outcome() const { return outcome_; }
  // What the party keeps. All of it once over() is true.
  int materials() const { return banked_; }
  int gear() const { return bankedGear_; }

 private:
  enum Action { kWaiting, kAttack, kSkill, kGuard, kStep };

  struct Hero {
    std::string name;
    Class cls = kFighter;
    int level = 1;
    int gear = 0;
    bool hired = false;
    int hp = 0;
    bool front = false;
    int die = 1;
    int rerolls = 0;  // left in this fight
    int skills = 0;   // left in this fight
    Action action = kWaiting;
    int at = -1;    // the enemy it is aimed at
    int vote = -1;  // outside fights
  };
  struct Enemy {
    int kind = 0;
    int hp = 0;
    int max = 0;
    int target = 0;  // the hero it is about to hit
    int damage = 0;
  };

  static int maxHp(const Hero& hero) { return health(hero.cls, hero.level, hero.gear); }
  static int power(const Hero& hero);
  int strike(const Hero& hero, Action action) const;

  int level() const;  // the party's, rounded
  bool votes(int seat) const;
  int options() const;
  const char* option(int pick) const;  // what it is called
  bool frontStanding() const;  // any enemy
  bool reachable(int seat, int enemy) const;

  void enter(int stage, GameContext& ctx);
  void startFight(int lead, GameContext& ctx);
  void newRound(GameContext& ctx);
  void resolveRound(GameContext& ctx);
  void resolveVote(GameContext& ctx);
  void settle(int pick, GameContext& ctx);
  void onward(GameContext& ctx);
  void finish(Outcome outcome);
  void hurt(Hero& hero, int percent);  // outside a fight, so never to nothing
  void heal(Hero& hero, int percent);
  void say(const std::string& line) { log_.push_back(line); }

  std::vector<Member> wanted_;
  bool wantNight_ = false;
  Meal wantMeal_ = kNoMeal;

  int players_ = 2;
  std::array<Hero, kMaxSeats> heroes_;
  std::vector<Enemy> enemies_;
  bool night_ = false;
  Meal meal_ = kNoMeal;
  Phase phase_ = kOver;
  Outcome outcome_ = kNone;
  int stage_ = 0;  // which room, fire or boss
  // Two paths into each room: a fight's leading enemy, a trap, a door or an event.
  int map_[kRooms][2] = {};
  int answer_ = 0;  // the safe way or the right word
  int event_ = 0;
  int round_ = 0;  // of this fight
  bool dodged_ = false;  // trail mix: the first blow of a fight misses
  bool secondWind_ = false;  // chowder: still to be used
  int number_ = 0;  // "n"
  int pot_ = 0, potGear_ = 0;        // carried, and lost with the delve
  int banked_ = 0, bankedGear_ = 0;  // safe
  std::vector<std::string> log_;  // what the last decision led to
};
