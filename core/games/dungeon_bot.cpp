// The hired hand: a plain player that sees only what its seat is sent.

#include <algorithm>
#include <cstring>

#include "games/dungeon.h"

namespace {

// The index of the legal move that does `what`, aimed at `at`, or -1.
int find(JsonArrayConst legal, const char* what, int at = -1) {
  for (size_t i = 0; i < legal.size(); i++) {
    if (!std::strcmp(legal[i]["do"] | "", what) && (legal[i]["at"] | -1) == at) return static_cast<int>(i);
  }
  return -1;
}

size_t vote(JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  const char* phase = view["phase"] | "";
  if (!std::strcmp(phase, "trap") || !std::strcmp(phase, "door")) {
    int known = view["secret"] | (view["said"] | -1);
    if (known >= 0) return known;
  } else if (!std::strcmp(phase, "camp")) {
    // Go on unless the party is in a bad way.
    int hp = 0, max = 0;
    for (JsonObjectConst hero : view["party"].as<JsonArrayConst>()) {
      hp += hero["hp"].as<int>();
      max += hero["max"].as<int>();
    }
    return hp * 5 >= max * 2 ? 1 : 0;
  }
  // Side with whoever has already picked, rather than start an argument.
  for (JsonObjectConst hero : view["party"].as<JsonArrayConst>()) {
    if (hero["vote"].is<int>()) return hero["vote"].as<int>();
  }
  if (!std::strcmp(phase, "event")) return 0;
  return ctx.next() % legal.size();
}

size_t choose(int seat, JsonObjectConst view, JsonArrayConst legal, GameContext& ctx) {
  if (std::strcmp(view["phase"] | "", "fight") != 0) return vote(view, legal, ctx);

  JsonArrayConst party = view["party"];
  JsonArrayConst enemies = view["enemies"];
  JsonObjectConst me = party[seat];
  int cls = me["cls"], hit = me["hit"], big = me["big"], hp = me["hp"];

  int reroll = find(legal, "reroll");
  if (reroll >= 0 && me["die"].as<int>() <= 2) return reroll;

  // Takes a cleave or blast off the weakest enemies in reach, as the rules do.
  // Returns the damage done, and counts the kills.
  auto sweep = [&](int* health, int who, int damage, int& kills) {
    int total = 0;
    bool front = false, done[kMaxSeats] = {};
    for (size_t e = 0; e < enemies.size(); e++) front |= health[e] > 0 && enemies[e]["front"].as<bool>();
    for (size_t n = 0; n < Dungeon::kSwept; n++) {
      int weakest = -1;
      for (int e = 0; e < static_cast<int>(enemies.size()); e++) {
        if (done[e] || health[e] <= 0 || (who == Dungeon::kFighter && front && !enemies[e]["front"].as<bool>())) continue;
        if (weakest < 0 || health[e] < health[weakest]) weakest = e;
      }
      if (weakest < 0) break;
      done[weakest] = true;
      total += std::min(damage, health[weakest]);
      kills += damage >= health[weakest];
      health[weakest] -= damage;
    }
    return total;
  };

  // What the others have already aimed at each enemy.
  int left[kMaxSeats] = {}, threat[kMaxSeats] = {};
  int count = static_cast<int>(enemies.size());
  for (int e = 0; e < count; e++) {
    left[e] = enemies[e]["hp"];
    threat[e] = enemies[e]["damage"];
  }
  for (size_t i = 0; i < party.size(); i++) {
    if (static_cast<int>(i) == seat) continue;
    JsonObjectConst other = party[i];
    const char* does = other["do"] | "";
    int at = other["at"] | -1;
    if (!std::strcmp(does, "attack") && at >= 0) left[at] -= other["hit"].as<int>();
    if (!std::strcmp(does, "skill")) {
      if (at >= 0) {
        left[at] -= other["big"].as<int>();
      } else {
        int kills = 0;
        sweep(left, other["cls"], other["big"], kills);
      }
    }
  }

  // The best single blow: a kill if there is one, and of those the most
  // dangerous enemy. Otherwise wear down the one closest to falling.
  auto aim = [&](const char* what, int damage, int& score) {
    int best = -1;
    score = -1;
    for (int e = 0; e < count; e++) {
      int move = find(legal, what, e);
      if (move < 0 || left[e] <= 0) continue;
      int value = damage >= left[e] ? 1000 + threat[e] * 20 + left[e]
                                    : damage * 4 + threat[e] * 6 - left[e];
      value = std::max(value, 0);
      if (value > score) {
        score = value;
        best = move;
      }
    }
    return best;
  };

  int normal, strong = -1;
  int attack = aim("attack", hit, normal);

  int incoming = 0;
  for (int e = 0; e < count; e++) {
    if (enemies[e]["hp"].as<int>() > 0 && enemies[e]["target"].as<int>() == seat) incoming += threat[e];
  }
  int guard = find(legal, "guard");
  // Someone about to go down guards, unless this blow takes down a threat.
  if (incoming >= hp && incoming / 2 < hp && normal < 1000) return guard;

  if (cls == Dungeon::kScout) {
    int skill = aim("skill", big, strong);
    if (skill >= 0 && big > 0 && normal < 1000 && (strong >= 1000 || me["die"].as<int>() >= 4)) return skill;
  } else {
    int skill = find(legal, "skill");
    if (skill >= 0 && big > 0) {
      int kills = 0, after[kMaxSeats];
      std::copy(left, left + kMaxSeats, after);
      int total = sweep(after, cls, big, kills);
      if (kills >= 2 || total >= hit * 3 / 2) return skill;
    }
  }
  if (attack >= 0 && hit > 0) return attack;
  if (guard >= 0 && incoming > 0) return guard;
  return attack >= 0 ? static_cast<size_t>(attack) : static_cast<size_t>(std::max(guard, 0));
}

}  // namespace

Bot Dungeon::bot() const { return choose; }
