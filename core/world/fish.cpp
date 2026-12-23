#include "world/fish.h"

const Fish kLake[kFish] = {
    {"bluegill", "bluegill", 100, 3, 2, 15, 1, kDock, kShallow, 1, kWorm, Weather::Clear, Weather::Wind},
    {"perch", "perch", 80, 4, 3, 25, 1, kDock, kMiddle, 0, kWorm, Weather::Cloudy, Weather::Fog},
    {"crappie", "crappie", 55, 5, 4, 30, 2, kReeds, kMiddle, 0, kMinnow, Weather::Cloudy, Weather::Wind},
    {"bullhead", "bullheads", 60, 5, 5, 40, 2, kDock, kMiddle, 2, kWorm, Weather::Rain, Weather::Clear},
    {"carp", "carp", 30, 7, 40, 280, 4, kReeds, kShallow, 1, kCorn, Weather::Clear, Weather::Rain},
    {"smallmouth bass", "smallmouth bass", 45, 9, 10, 70, 3, kRocks, kMiddle, 1, kCrayfish, Weather::Wind, Weather::Fog},
    {"largemouth bass", "largemouth bass", 34, 10, 10, 110, 3, kReeds, kShallow, 0, kCrayfish, Weather::Rain, Weather::Wind},
    {"rainbow trout", "rainbow trout", 34, 11, 10, 90, 3, kRocks, kMiddle, 0, kCorn, Weather::Rain, Weather::Clear},
    {"walleye", "walleyes", 26, 15, 20, 130, 4, kIsland, kMiddle, 2, kMinnow, Weather::Wind, Weather::Clear},
    {"catfish", "catfish", 24, 17, 50, 350, 5, kDock, kDeep, 2, kCrayfish, Weather::Rain, Weather::Wind},
    {"pike", "pike", 20, 20, 40, 250, 5, kReeds, kDeep, 1, kMinnow, Weather::Cloudy, Weather::Rain},
    {"lake sturgeon", "lake sturgeon", 7, 60, 200, 900, 6, kIsland, kDeep, 2, kFirefly, Weather::Fog, Weather::Clear},
};

int biteWeight(const Fish& fish, const Tackle& tackle, const Moment& now) {
  int apart = tackle.depth > fish.depth ? tackle.depth - fish.depth : fish.depth - tackle.depth;
  if (apart == 2) return 0;
  int weight = fish.common * 12;
  weight = apart == 0 ? weight * 2 : weight / 4;
  weight = tackle.spot == fish.spot ? weight * 2 : weight / 2;
  if (fish.time != 0) weight = now.night == (fish.time == 2) ? weight * 2 : weight / 6;
  weight = tackle.bait == fish.bait ? weight * 3 : weight;
  if (now.weather == fish.likes) weight = weight * 2;
  if (now.weather == fish.hates) weight = weight / 5;
  return weight;
}

int factsShown(const Fish& fish, const Tackle& tackle, const Moment& now) {
  int facts = 0;
  if (tackle.spot == fish.spot) facts |= 1 << kKnowsSpot;
  if (tackle.depth == fish.depth) facts |= 1 << kKnowsDepth;
  if (fish.time == 0 || now.night == (fish.time == 2)) facts |= 1 << kKnowsTime;
  if (tackle.bait == fish.bait) facts |= 1 << kKnowsBait;
  if (now.weather == fish.likes) facts |= 1 << kKnowsLikes;
  if (now.weather == fish.hates) facts |= 1 << kKnowsHates;
  return facts;
}
