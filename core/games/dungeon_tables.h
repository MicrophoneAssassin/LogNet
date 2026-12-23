#pragma once

// The dungeon's numbers, shared by its rules and its bot. The balance tests in
// test/test_dungeon are what to tune them against.

#include "games/dungeon.h"

namespace delve {

constexpr const char* kClassNames[] = {"Fighter", "Scout", "Mage"};
constexpr int kHp[] = {21, 20, 19};
constexpr int kHpPerLevel[] = {3, 2, 2};
constexpr int kPower[] = {1, 1, 2};
// A cleave or blast does half the die plus this, to each enemy it hits.
constexpr int kSweep[] = {4, 0, 1};
constexpr int kAim = 7;  // quarters of the die that an aimed shot does
// How strong enemies are at each party level, in percent. Bigger steps go with
// the levels that make heroes hit harder.
constexpr int kHpGrowth[] = {100, 105, 120, 127, 140};
constexpr int kDamageGrowth[] = {100, 105, 118, 124, 136};
constexpr int kNight = 105;  // percent, of both

struct Kind {
  const char* name;
  const char* hint;  // shown on the path it leads
  int hp;
  int damage;
  bool front;    // stands in the front row
  bool reaches;  // can hit the back row
};
constexpr Kind kKindList[] = {
    {"Wolf", "Howling", 12, 4, true, false},
    {"Cave spider", "Thick webs", 9, 3, true, true},
    {"Skeleton", "Rattling bones", 14, 3, true, false},
    {"Bog toad", "Wet croaking", 16, 3, true, false},
    {"Wisp", "A pale light", 8, 4, false, true},
    {"Poacher", "A campfire gone cold", 10, 3, false, true},
    {"Shade", "A sudden chill", 10, 4, false, true},
    {"Boar", "Torn-up ground", 15, 5, true, false},
    {"Bat swarm", "Squeaking", 10, 3, true, true},
    {"Old witch", "Bitter smoke", 11, 4, false, true},
    {"The Hollow Bear", "The bear's den", 34, 6, true, false},
};

struct Scale {
  int hp;      // percent of the numbers above
  int damage;  // percent
};
// By party size, from 2.
constexpr Scale kScale[] = {{119, 124}, {162, 126}, {196, 120}};

}  // namespace delve
