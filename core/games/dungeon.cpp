#include "games/dungeon.h"

#include <algorithm>
#include <cstring>

#include "games/dungeon_tables.h"

using namespace delve;

namespace {

constexpr int kTrapRoom = 100, kDoorRoom = 101, kEventRoom = 102;  // then which event
constexpr int kFires[] = {3, 7};
constexpr int kBossStage = Dungeon::kStages - 1;
constexpr int kEnrage = 8;  // after this many rounds enemies hit harder each round

const char* const kPhaseNames[] = {"path", "fight", "trap", "door", "event", "camp", "over"};
const char* const kOutcomeNames[] = {nullptr, "won", "lost", "home"};
const char* const kActionNames[] = {nullptr, "attack", "skill", "guard", "step"};
const char* const kWayNames[] = {"Left", "Middle", "Right"};
const char* const kWordNames[] = {"Moss", "Ember", "Hollow"};

struct Event {
  const char* text;
  const char* choices[2];
};
const Event kEventList[Dungeon::kEvents] = {
    {"A stone basin of dark water.", {"Drink", "Pass it by"}},
    {"A stranger offers a trade.", {"Give a material", "Walk on"}},
    {"A patch of berries.", {"Eat them", "Look under them"}},
    {"An old chest, half buried.", {"Open it", "Leave it"}},
};

int die6(GameContext& ctx) { return static_cast<int>(ctx.next() % 6) + 1; }

bool isFire(int stage) { return stage == kFires[0] || stage == kFires[1]; }

// Which of the eight rooms a stage is.
int roomAt(int stage) { return stage - (stage > kFires[0]) - (stage > kFires[1]); }

}  // namespace

int Dungeon::health(Class cls, int level, int gear) {
  return kHp[cls] + kHpPerLevel[cls] * (level - 1) + 2 * gear;
}

int Dungeon::power(const Hero& hero) { return kPower[hero.cls] + (hero.level >= 3) + (hero.level >= 5); }

// The damage to each enemy hit. A 1 misses.
int Dungeon::strike(const Hero& hero, Action action) const {
  int die = hero.die;
  if (die == 1) return 0;
  int bonus = power(hero) + (meal_ == kFriedFish);
  if (action == kSkill) {
    if (hero.cls == kScout) return die * kAim / 4 + bonus;
    return die / 2 + kSweep[hero.cls] + bonus;
  }
  return die + bonus + (die == 6 ? 3 : 0);
}

int Dungeon::level() const {
  int sum = 0;
  for (int i = 0; i < players_; i++) sum += heroes_[i].level;
  return (sum + players_ / 2) / players_;
}

bool Dungeon::votes(int seat) const {
  if (!heroes_[seat].hired) return true;
  for (int i = 0; i < players_; i++) {
    if (!heroes_[i].hired) return false;
  }
  return true;
}

const char* Dungeon::option(int pick) const {
  switch (phase_) {
    case kPath: {
      int code = map_[roomAt(stage_)][pick];
      return code < kKinds          ? kKindList[code].hint
             : code == kTrapRoom    ? "A narrow passage"
             : code == kDoorRoom    ? "A carved door"
                                    : "Something odd";
    }
    case kTrap: return kWayNames[pick];
    case kDoor: return kWordNames[pick];
    case kEvent: return kEventList[event_].choices[pick];
    default: return pick ? "Go deeper" : "Go home";
  }
}

void Dungeon::prepare(JsonObjectConst in) {
  std::vector<Member> party;
  for (JsonObjectConst each : in["party"].as<JsonArrayConst>()) {
    Member member;
    member.name = each["name"] | "";
    member.cls = static_cast<Class>(std::clamp(each["cls"] | 0, 0, kClasses - 1));
    member.level = each["level"] | 1;
    member.gear = each["gear"] | 0;
    member.hired = each["hired"] | false;
    party.push_back(member);
  }
  setParty(party);
  setDelve(in["night"] | false, static_cast<Meal>(std::clamp(in["meal"] | 0, 0, kMealCount - 1)));
}

// Before it is over, only what was sent home from a campfire.
bool Dungeon::reward(JsonObject out) const {
  if (outcome_ != kWon && banked_ == 0 && bankedGear_ == 0) return false;
  out["materials"] = banked_;
  out["gear"] = bankedGear_;
  out["won"] = outcome_ == kWon;
  return true;
}

void Dungeon::takeOver(int seat, bool bot, GameContext& ctx) {
  if (over() || seat < 0 || seat >= players_) return;
  heroes_[seat].hired = bot;
  if (phase_ == kFight) return;
  // The others may only have been waiting for the vote of whoever left.
  for (int i = 0; i < players_; i++) {
    if (votes(i) && heroes_[i].vote < 0) return;
  }
  resolveVote(ctx);
}

bool Dungeon::awaits(int seat) const {
  if (over() || seat < 0 || seat >= players_) return false;
  const Hero& hero = heroes_[seat];
  return phase_ == kFight ? hero.hp > 0 && hero.action == kWaiting : votes(seat) && hero.vote < 0;
}

int Dungeon::options() const {
  switch (phase_) {
    case kPath:
    case kEvent:
    case kCamp: return 2;
    case kTrap:
    case kDoor: return kWays;
    default: return 0;
  }
}

bool Dungeon::frontStanding() const {
  return std::any_of(enemies_.begin(), enemies_.end(),
                     [](const Enemy& e) { return e.hp > 0 && kKindList[e.kind].front; });
}

// The fighter must get through the front row before reaching the back.
bool Dungeon::reachable(int seat, int enemy) const {
  if (enemy < 0 || enemy >= static_cast<int>(enemies_.size()) || enemies_[enemy].hp <= 0) return false;
  return heroes_[seat].cls != kFighter || kKindList[enemies_[enemy].kind].front || !frontStanding();
}

void Dungeon::start(int players, int, GameContext& ctx) {
  players_ = players;
  night_ = wantNight_;
  meal_ = wantMeal_;
  for (int i = 0; i < kMaxSeats; i++) {
    Member member;
    member.cls = static_cast<Class>(i % kClasses);
    if (i < static_cast<int>(wanted_.size())) member = wanted_[i];
    Hero hero;
    hero.cls = member.cls;
    hero.name = member.name.empty() ? kClassNames[member.cls] : member.name;
    hero.level = std::clamp(member.level, 1, kMaxLevel);
    hero.gear = std::clamp(member.gear, 0, kMaxGear);
    hero.hired = member.hired;
    hero.front = member.cls == kFighter;
    hero.hp = maxHp(hero);
    heroes_[i] = hero;
  }

  // Four fights and four other rooms, in a random order. Both paths into a room
  // are the same sort, so no choice can dodge the fighting.
  bool fight[kRooms];
  for (int i = 0; i < kRooms; i++) fight[i] = i < kRooms / 2;
  for (int i = kRooms - 1; i > 0; i--) std::swap(fight[i], fight[ctx.next() % (i + 1)]);
  for (int room = 0; room < kRooms; room++) {
    int kinds = fight[room] ? kKinds : 2 + kEvents;
    int first = static_cast<int>(ctx.next() % kinds);
    int second = (first + 1 + static_cast<int>(ctx.next() % (kinds - 1))) % kinds;
    for (int path = 0; path < 2; path++) {
      int code = path ? second : first;
      if (!fight[room]) code = code == 0 ? kTrapRoom : code == 1 ? kDoorRoom : kEventRoom + code - 2;
      map_[room][path] = code;
    }
  }

  enemies_.clear();
  outcome_ = kNone;
  answer_ = event_ = round_ = number_ = 0;
  pot_ = potGear_ = banked_ = bankedGear_ = 0;
  secondWind_ = meal_ == kChowder;
  dodged_ = false;
  log_.clear();
  enter(0, ctx);
}

void Dungeon::enter(int stage, GameContext& ctx) {
  stage_ = stage;
  number_++;
  for (Hero& hero : heroes_) hero.vote = -1;
  if (stage == kBossStage) {
    say("The Hollow Bear rears up.");
    startFight(kBoss, ctx);
  } else if (isFire(stage)) {
    phase_ = kCamp;
    for (int i = 0; i < players_; i++) heal(heroes_[i], 50);
    say("A campfire. The party rests.");
  } else {
    phase_ = kPath;
  }
}

void Dungeon::startFight(int lead, GameContext& ctx) {
  phase_ = kFight;
  round_ = 0;
  dodged_ = false;
  enemies_.clear();
  const Scale& scale = kScale[players_ - 2];
  for (int i = 0; i < players_; i++) {
    Enemy enemy;
    enemy.kind = i == 0 ? lead : static_cast<int>(ctx.next() % kKinds);
    int hp = kKindList[enemy.kind].hp;
    // Followers of the boss are weaker than usual.
    if (lead == kBoss && i > 0) hp = hp * 3 / 4;
    hp = hp * scale.hp / 100 * kHpGrowth[level() - 1] / 100;
    if (night_) hp = hp * kNight / 100;
    enemy.max = enemy.hp = std::max(hp, 1);
    enemies_.push_back(enemy);
  }
  for (int i = 0; i < players_; i++) {
    Hero& hero = heroes_[i];
    hero.rerolls = meal_ == kShoreDinner ? 2 : 1;
    hero.skills = hero.level >= 4 ? 3 : 2;
    hero.front = hero.cls == kFighter;
  }
  newRound(ctx);
}

// Rolls the heroes' dice and shows what each enemy is about to do.
void Dungeon::newRound(GameContext& ctx) {
  round_++;
  number_++;
  for (int i = 0; i < players_; i++) {
    heroes_[i].die = die6(ctx);
    heroes_[i].action = kWaiting;
    heroes_[i].at = -1;
  }
  const Scale& scale = kScale[players_ - 2];
  for (Enemy& enemy : enemies_) {
    if (enemy.hp <= 0) continue;
    const Kind& kind = kKindList[enemy.kind];
    int targets[kMaxSeats], count = 0;
    bool front = false;
    for (int i = 0; i < players_; i++) front |= heroes_[i].hp > 0 && heroes_[i].front;
    for (int i = 0; i < players_; i++) {
      if (heroes_[i].hp > 0 && (kind.reaches || !front || heroes_[i].front)) targets[count++] = i;
    }
    enemy.target = count ? targets[ctx.next() % count] : 0;
    // Percentages are applied to tenths, so that small numbers still move.
    int damage = kind.damage * scale.damage * kDamageGrowth[level() - 1] / 1000;
    if (night_) damage = damage * kNight / 100;
    damage = (damage + static_cast<int>(ctx.next() % 10)) / 10;
    enemy.damage = std::max(damage + std::max(round_ - kEnrage, 0) * 2, 1);
  }
}

void Dungeon::resolveRound(GameContext& ctx) {
  log_.clear();
  for (int i = 0; i < players_; i++) {
    Hero& hero = heroes_[i];
    if (hero.hp <= 0 || hero.action != kStep) continue;
    hero.front = !hero.front;
    say(hero.name + (hero.front ? " steps up." : " falls back."));
  }
  for (int i = 0; i < players_; i++) {
    Hero& hero = heroes_[i];
    if (hero.hp <= 0 || (hero.action != kAttack && hero.action != kSkill)) continue;
    const std::string& who = hero.name;
    int damage = strike(hero, hero.action);
    if (hero.action == kSkill) hero.skills--;
    if (damage == 0) {
      say(who + " misses.");
      continue;
    }
    bool sweep = hero.action == kSkill && hero.cls != kScout;
    std::vector<int> hit;
    if (sweep) {
      for (int e = 0; e < static_cast<int>(enemies_.size()); e++) {
        if (reachable(i, e)) hit.push_back(e);
      }
      std::stable_sort(hit.begin(), hit.end(), [&](int a, int b) { return enemies_[a].hp < enemies_[b].hp; });
      if (hit.size() > kSwept) hit.resize(kSwept);
    } else {
      // If someone else felled the target first, go for the next one in reach.
      int at = hero.at;
      for (size_t e = 0; !reachable(i, at) && e < enemies_.size(); e++) at = static_cast<int>(e);
      if (reachable(i, at)) hit.push_back(at);
    }
    for (int e : hit) {
      Enemy& enemy = enemies_[e];
      enemy.hp = std::max(enemy.hp - damage, 0);
      say(who + " hits " + kKindList[enemy.kind].name + " for " + std::to_string(damage) +
          (enemy.hp ? "." : ", and it falls."));
    }
  }

  for (const Enemy& enemy : enemies_) {
    if (enemy.hp <= 0) continue;
    int target = enemy.target;
    for (int i = 0; heroes_[target].hp <= 0 && i < players_; i++) target = i;
    Hero& hero = heroes_[target];
    if (hero.hp <= 0) break;
    std::string who = kKindList[enemy.kind].name;
    if (meal_ == kTrailMix && !dodged_) {
      dodged_ = true;
      say(who + " misses " + hero.name + ".");
      continue;
    }
    int damage = enemy.damage - (meal_ == kStew);
    if (hero.action == kGuard) damage /= 2;
    damage = std::max(damage, 0);
    hero.hp = std::max(hero.hp - damage, 0);
    if (hero.hp == 0 && secondWind_) {
      secondWind_ = false;
      hero.hp = maxHp(hero) / 2;
      say(who + " knocks down " + hero.name + ", who gets a second wind.");
    } else {
      say(who + " hits " + hero.name + " for " + std::to_string(damage) +
          (hero.hp ? "." : ", who goes down."));
    }
  }

  bool won = std::none_of(enemies_.begin(), enemies_.end(), [](const Enemy& e) { return e.hp > 0; });
  bool standing = std::any_of(heroes_.begin(), heroes_.begin() + players_, [](const Hero& h) { return h.hp > 0; });
  // A party that falls with its last blow still loses.
  if (!standing) {
    finish(kLost);
    return;
  }
  if (!won) {
    newRound(ctx);
    return;
  }
  enemies_.clear();
  for (int i = 0; i < players_; i++) {
    Hero& hero = heroes_[i];
    if (hero.hp == 0) hero.hp = maxHp(hero) / 4;
    hero.action = kWaiting;
  }
  bool boss = stage_ == kBossStage;
  pot_ += boss ? (night_ ? 9 : 6) : (night_ ? 2 : 1);
  if (boss || die6(ctx) == 6) potGear_++;
  if (boss) {
    say("The bear is beaten!");
    finish(kWon);
  } else {
    say("The way is clear.");
    onward(ctx);
  }
}

void Dungeon::hurt(Hero& hero, int percent) {
  hero.hp = std::max(hero.hp - std::max(maxHp(hero) * percent / 100, 1), 1);
}

void Dungeon::heal(Hero& hero, int percent) { hero.hp = std::min(hero.hp + maxHp(hero) * percent / 100, maxHp(hero)); }

// Each side of a split rolls a die, and the highest has its way.
void Dungeon::resolveVote(GameContext& ctx) {
  std::vector<int> sides;
  for (int i = 0; i < players_; i++) {
    int vote = heroes_[i].vote;
    if (votes(i) && std::find(sides.begin(), sides.end(), vote) == sides.end()) sides.push_back(vote);
  }
  log_.clear();
  while (sides.size() > 1) {
    std::vector<int> best;
    int high = 0;
    for (int side : sides) {
      int roll = die6(ctx);
      say(std::string("\"") + option(side) + "\" rolls " + std::to_string(roll) + ".");
      if (roll > high) best.clear();
      if (roll >= high) {
        high = roll;
        best.push_back(side);
      }
    }
    // A random source that always says the same must not hang the board.
    if (best.size() == sides.size() && log_.size() > 30) best.resize(1);
    sides = best;
  }
  settle(sides[0], ctx);
}

void Dungeon::settle(int pick, GameContext& ctx) {
  bool scout = false, mage = false;
  for (int i = 0; i < players_; i++) {
    scout |= heroes_[i].cls == kScout;
    mage |= heroes_[i].cls == kMage;
  }
  int luck = meal_ == kPancakes;

  switch (phase_) {
    case kPath: {
      int code = map_[roomAt(stage_)][pick];
      number_++;
      for (Hero& hero : heroes_) hero.vote = -1;
      if (code < kKinds) {
        startFight(code, ctx);
      } else if (code == kTrapRoom || code == kDoorRoom) {
        phase_ = code == kTrapRoom ? kTrap : kDoor;
        answer_ = static_cast<int>(ctx.next() % kWays);
      } else {
        phase_ = kEvent;
        event_ = code - kEventRoom;
      }
      return;
    }
    case kTrap:
      if (scout) {
        if (pick == answer_) {
          say("The party slips past the trap.");
        } else {
          say("The trap springs!");
          for (int i = 0; i < players_; i++) hurt(heroes_[i], 25);
        }
      } else {
        // Nobody can see it, so everyone has to be quick.
        for (int i = 0; i < players_; i++) {
          int roll = die6(ctx);
          bool safe = roll + luck >= 4;
          say(heroes_[i].name + " rolls " + std::to_string(roll) +
              (safe ? " and jumps clear." : " and is caught."));
          if (!safe) hurt(heroes_[i], 25);
        }
      }
      break;
    case kDoor: {
      bool open = mage && pick == answer_;
      if (!mage) {
        // Nobody can read it, so someone has to force it.
        for (int i = 0; i < players_ && !open; i++) {
          int roll = die6(ctx);
          open = roll + luck >= 6;
          say(heroes_[i].name + " heaves and rolls " + std::to_string(roll) + ".");
        }
      }
      if (open) {
        say("The door swings open. There are materials inside.");
        pot_ += 3;
      } else {
        say("The door snaps shut with a shower of sparks.");
        for (int i = 0; i < players_; i++) hurt(heroes_[i], 15);
      }
      break;
    }
    case kEvent:
      if (event_ == 0 && pick == 0) {
        bool good = die6(ctx) + luck >= 3;
        say(good ? "The water is sweet, and wounds close." : "The water is foul.");
        for (int i = 0; i < players_; i++) {
          if (good) {
            heal(heroes_[i], 30);
          } else {
            hurt(heroes_[i], 15);
          }
        }
      } else if (event_ == 1 && pick == 0 && pot_ > 0) {
        pot_--;
        potGear_++;
        say("The stranger hands over a piece of gear.");
      } else if (event_ == 2 && pick == 0) {
        say("The berries are good.");
        for (int i = 0; i < players_; i++) heal(heroes_[i], 25);
      } else if (event_ == 2) {
        say("Something was hidden under them.");
        pot_ += 2;
      } else if (event_ == 3 && pick == 0) {
        if (die6(ctx) + luck >= 3) {
          say("Materials!");
          pot_ += 3;
        } else {
          say("The chest bites.");
          for (int i = 0; i < players_; i++) hurt(heroes_[i], 15);
        }
      } else {
        say("The party moves on.");
      }
      break;
    case kCamp:
      if (pick == 0) {
        say("The party heads home with everything.");
        finish(kHome);
        return;
      }
      // Half is sent back down the trail. The rest goes on with the party.
      say("The party sends half its loot home and goes deeper.");
      banked_ += pot_ - pot_ / 2;
      pot_ /= 2;
      bankedGear_ += potGear_;
      potGear_ = 0;
      break;
    default: return;
  }
  onward(ctx);
}

void Dungeon::onward(GameContext& ctx) { enter(stage_ + 1, ctx); }

void Dungeon::finish(Outcome outcome) {
  outcome_ = outcome;
  phase_ = kOver;
  number_++;
  enemies_.clear();
  if (outcome != kLost) {
    banked_ += pot_;
    bankedGear_ += potGear_;
  }
  pot_ = potGear_ = 0;
  for (Hero& hero : heroes_) {
    hero.vote = -1;
    hero.action = kWaiting;
  }
}

void Dungeon::legalMoves(int seat, JsonArray out) const {
  if (phase_ == kOver || seat < 0 || seat >= players_) return;
  const Hero& hero = heroes_[seat];
  auto add = [&]() {
    JsonObject move = out.add<JsonObject>();
    move["n"] = number_;
    return move;
  };
  if (phase_ != kFight) {
    if (!votes(seat) || (hero.hired && hero.vote >= 0)) return;
    for (int pick = 0; pick < options(); pick++) add()["pick"] = pick;
    return;
  }
  if (hero.hp <= 0 || (hero.hired && hero.action != kWaiting)) return;
  int count = static_cast<int>(enemies_.size());
  for (int e = 0; e < count; e++) {
    if (!reachable(seat, e)) continue;
    JsonObject move = add();
    move["do"] = "attack";
    move["at"] = e;
  }
  if (hero.skills > 0) {
    if (hero.cls == kScout) {
      for (int e = 0; e < count; e++) {
        if (!reachable(seat, e)) continue;
        JsonObject move = add();
        move["do"] = "skill";
        move["at"] = e;
      }
    } else {
      add()["do"] = "skill";
    }
  }
  add()["do"] = "guard";
  add()["do"] = "step";
  if (hero.rerolls > 0) add()["do"] = "reroll";
}

bool Dungeon::apply(int seat, JsonVariantConst move, GameContext& ctx) {
  if (!move.is<JsonObjectConst>()) return false;
  JsonDocument legal;
  legalMoves(seat, legal.to<JsonArray>());
  bool found = false;
  for (JsonVariantConst each : legal.as<JsonArrayConst>()) found |= each == move;
  if (!found) return false;
  Hero& hero = heroes_[seat];

  if (phase_ != kFight) {
    hero.vote = move["pick"];
    for (int i = 0; i < players_; i++) {
      if (votes(i) && heroes_[i].vote < 0) return true;
    }
    resolveVote(ctx);
    return true;
  }

  const char* what = move["do"] | "";
  if (!std::strcmp(what, "reroll")) {
    hero.rerolls--;
    hero.die = die6(ctx);
    return true;
  }
  for (int action = kAttack; action <= kStep; action++) {
    if (!std::strcmp(what, kActionNames[action])) hero.action = static_cast<Action>(action);
  }
  hero.at = move["at"] | -1;
  for (int i = 0; i < players_; i++) {
    if (heroes_[i].hp > 0 && heroes_[i].action == kWaiting) return true;
  }
  resolveRound(ctx);
  return true;
}

void Dungeon::view(int viewer, JsonObject out) const {
  out["phase"] = kPhaseNames[phase_];
  out["n"] = number_;
  out["stage"] = stage_;
  out["night"] = night_;
  out["meal"] = static_cast<int>(meal_);
  if (outcome_ == kNone) {
    out["outcome"] = nullptr;
  } else {
    out["outcome"] = kOutcomeNames[outcome_];
  }

  JsonArray party = out["party"].to<JsonArray>();
  bool scoutSpeaks = false, mageSpeaks = false;
  for (int i = 0; i < players_; i++) {
    const Hero& hero = heroes_[i];
    scoutSpeaks |= hero.hired && hero.cls == kScout;
    mageSpeaks |= hero.hired && hero.cls == kMage;
    JsonObject info = party.add<JsonObject>();
    info["name"] = hero.name;
    info["cls"] = static_cast<int>(hero.cls);
    info["level"] = hero.level;
    info["hired"] = hero.hired;
    info["hp"] = hero.hp;
    info["max"] = maxHp(hero);
    info["front"] = hero.front;
    info["die"] = hero.die;
    info["rerolls"] = hero.rerolls;
    info["skills"] = hero.skills;
    // What the die is worth, so nobody has to work it out.
    info["hit"] = strike(hero, kAttack);
    info["big"] = strike(hero, kSkill);
    if (hero.action != kWaiting) {
      info["do"] = kActionNames[hero.action];
      info["at"] = hero.at;
    }
    if (hero.vote >= 0) info["vote"] = hero.vote;
  }

  JsonArray enemies = out["enemies"].to<JsonArray>();
  for (const Enemy& enemy : enemies_) {
    const Kind& kind = kKindList[enemy.kind];
    JsonObject info = enemies.add<JsonObject>();
    info["kind"] = enemy.kind;
    info["name"] = kind.name;
    info["hp"] = enemy.hp;
    info["max"] = enemy.max;
    info["front"] = kind.front;
    info["target"] = enemy.target;
    info["damage"] = enemy.damage;
  }

  JsonArray choices = out["options"].to<JsonArray>();
  for (int pick = 0; pick < options(); pick++) choices.add(option(pick));
  if (phase_ == kTrap || phase_ == kDoor) {
    Class reader = phase_ == kTrap ? kScout : kMage;
    bool sees = viewer >= 0 && viewer < players_ && heroes_[viewer].cls == reader;
    // Only the scout sees a trap and only the mage reads a door. A hired one
    // says so out loud.
    if (sees) out["secret"] = answer_;
    if (phase_ == kTrap ? scoutSpeaks : mageSpeaks) out["said"] = answer_;
  } else if (phase_ == kEvent) {
    out["text"] = kEventList[event_].text;
  }

  out["pot"] = pot_;
  out["potGear"] = potGear_;
  out["banked"] = banked_;
  out["bankedGear"] = bankedGear_;
  JsonArray log = out["log"].to<JsonArray>();
  for (const std::string& line : log_) log.add(line);
}

void Dungeon::save(JsonObject out) const {
  out["players"] = players_;
  out["night"] = night_;
  out["meal"] = static_cast<int>(meal_);
  out["phase"] = static_cast<int>(phase_);
  out["outcome"] = static_cast<int>(outcome_);
  out["stage"] = stage_;
  out["answer"] = answer_;
  out["event"] = event_;
  out["round"] = round_;
  out["dodged"] = dodged_;
  out["wind"] = secondWind_;
  out["n"] = number_;
  out["pot"] = pot_;
  out["potGear"] = potGear_;
  out["banked"] = banked_;
  out["bankedGear"] = bankedGear_;
  JsonArray map = out["map"].to<JsonArray>();
  for (const auto& room : map_) {
    map.add(room[0]);
    map.add(room[1]);
  }
  JsonArray heroes = out["heroes"].to<JsonArray>();
  for (int i = 0; i < players_; i++) {
    const Hero& h = heroes_[i];
    JsonArray row = heroes.add<JsonArray>();
    for (int value : {static_cast<int>(h.cls), h.level, h.gear, static_cast<int>(h.hired), h.hp,
                      static_cast<int>(h.front), h.die, h.rerolls, h.skills, static_cast<int>(h.action),
                      h.at, h.vote}) {
      row.add(value);
    }
    row.add(h.name);
  }
  JsonArray enemies = out["enemies"].to<JsonArray>();
  for (const Enemy& e : enemies_) {
    JsonArray row = enemies.add<JsonArray>();
    for (int value : {e.kind, e.hp, e.max, e.target, e.damage}) row.add(value);
  }
  JsonArray log = out["log"].to<JsonArray>();
  for (const std::string& line : log_) log.add(line);
}

bool Dungeon::restore(JsonObjectConst in) {
  bool ok = true;
  auto number = [&](JsonVariantConst value, int low, int high) {
    if (!value.is<int>() || value.as<int>() < low || value.as<int>() > high) {
      ok = false;
      return low;
    }
    return value.as<int>();
  };
  constexpr int kBig = 1000000;

  Dungeon next = *this;
  next.players_ = number(in["players"], minPlayers(), maxPlayers());
  next.night_ = in["night"] | false;
  next.meal_ = static_cast<Meal>(number(in["meal"], 0, kMealCount - 1));
  next.phase_ = static_cast<Phase>(number(in["phase"], 0, kOver));
  next.outcome_ = static_cast<Outcome>(number(in["outcome"], 0, kHome));
  next.stage_ = number(in["stage"], 0, kStages - 1);
  next.answer_ = number(in["answer"], 0, kWays - 1);
  next.event_ = number(in["event"], 0, kEvents - 1);
  next.round_ = number(in["round"], 0, kBig);
  next.dodged_ = in["dodged"] | false;
  next.secondWind_ = in["wind"] | false;
  next.number_ = number(in["n"], 0, kBig);
  next.pot_ = number(in["pot"], 0, kBig);
  next.potGear_ = number(in["potGear"], 0, kBig);
  next.banked_ = number(in["banked"], 0, kBig);
  next.bankedGear_ = number(in["bankedGear"], 0, kBig);
  if (!ok || (next.phase_ == kOver) != (next.outcome_ != kNone)) return false;
  // Fires are camps, and the last stage is the boss.
  if (next.phase_ != kOver) {
    if (isFire(next.stage_) != (next.phase_ == kCamp)) return false;
    if (next.stage_ == kBossStage && next.phase_ != kFight) return false;
  }

  JsonArrayConst map = in["map"];
  if (map.size() != kRooms * 2) return false;
  for (int i = 0; i < kRooms * 2; i++) {
    int code = number(map[i], 0, kEventRoom + kEvents - 1);
    if (code >= kKinds && code < kTrapRoom) return false;
    next.map_[i / 2][i % 2] = code;
  }

  JsonArrayConst heroes = in["heroes"];
  if (heroes.size() != static_cast<size_t>(next.players_)) return false;
  next.heroes_ = {};
  for (int i = 0; i < next.players_; i++) {
    JsonArrayConst row = heroes[i];
    if (row.size() != 13) return false;
    Hero& h = next.heroes_[i];
    h.cls = static_cast<Class>(number(row[0], 0, kClasses - 1));
    h.level = number(row[1], 1, kMaxLevel);
    h.gear = number(row[2], 0, kMaxGear);
    h.hired = number(row[3], 0, 1);
    if (!ok) return false;
    h.hp = number(row[4], 0, maxHp(h));
    h.front = number(row[5], 0, 1);
    h.die = number(row[6], 1, 6);
    h.rerolls = number(row[7], 0, 2);
    h.skills = number(row[8], 0, 3);
    h.action = static_cast<Action>(number(row[9], 0, kStep));
    h.at = number(row[10], -1, kMaxSeats - 1);
    h.vote = number(row[11], -1, kWays - 1);
    h.name = row[12] | "";
  }

  JsonArrayConst enemies = in["enemies"];
  if (next.phase_ == kFight ? enemies.size() != static_cast<size_t>(next.players_) : enemies.size() != 0) return false;
  next.enemies_.clear();
  for (JsonArrayConst row : enemies) {
    if (row.size() != 5) return false;
    Enemy e;
    e.kind = number(row[0], 0, kBoss);
    e.max = number(row[2], 1, kBig);
    e.hp = number(row[1], 0, e.max);
    e.target = number(row[3], 0, next.players_ - 1);
    e.damage = number(row[4], 0, kBig);
    next.enemies_.push_back(e);
  }
  // Someone must be able to act, and nobody may have voted for what isn't there.
  bool standing = false;
  for (int i = 0; i < next.players_; i++) {
    standing |= next.heroes_[i].hp > 0;
    if (next.heroes_[i].vote >= next.options()) return false;
  }
  if (next.phase_ == kFight && !standing) return false;
  next.log_.clear();
  for (JsonVariantConst line : in["log"].as<JsonArrayConst>()) next.log_.push_back(line | "");
  if (!ok) return false;
  *this = next;
  return true;
}
