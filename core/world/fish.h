#pragma once

#include <cstdint>

#include "world/weather.h"

// The lake: what lives in it, and what each fish likes. Tuned by the scripted
// trips in test/test_shop.

enum Spot { kDock, kReeds, kRocks, kIsland, kSpots };
enum Depth { kShallow, kMiddle, kDeep, kDepths };
enum Bait { kWorm, kCorn, kMinnow, kCrayfish, kFirefly, kBaits };

struct Fish {
  const char* name;
  const char* plural;
  int common;     // how often it bites, against the others
  int price;      // on the shelf, at a fair price
  int min, max;   // weight in tenths of a pound
  int fight;      // 1 to 6
  Spot spot;
  Depth depth;
  int time;       // 0 any, 1 day, 2 night
  Bait bait;
  Weather likes;
  Weather hates;
};

constexpr int kFish = 12;
extern const Fish kLake[kFish];

// What can be learned about a fish, one bit each.
enum Fact { kKnowsSpot, kKnowsDepth, kKnowsTime, kKnowsBait, kKnowsLikes, kKnowsHates, kFacts };

struct Tackle {
  Spot spot;
  Depth depth;
  Bait bait;
};

// How readily a fish bites there and then. 0 is never.
int biteWeight(const Fish& fish, const Tackle& tackle, const Moment& now);

// Facts that this catch is evidence of, as bits.
int factsShown(const Fish& fish, const Tackle& tackle, const Moment& now);
