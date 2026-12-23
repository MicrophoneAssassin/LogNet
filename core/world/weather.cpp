#include "world/weather.h"

#include "world/chance.h"

namespace {

constexpr uint32_t kWeatherLuck = 1;  // keeps this apart from other uses of the seed

}  // namespace

const char* weatherName(Weather weather) {
  constexpr const char* kNames[kWeathers] = {"Clear", "Cloudy", "Rain", "Wind", "Fog"};
  return kNames[static_cast<int>(weather)];
}

Weather weatherOn(uint32_t seed, uint32_t day) {
  if (day == 0) return Weather::Clear;
  int roll = Chance(seed, day, kWeatherLuck).below(100);
  if (roll < 32) return Weather::Clear;
  if (roll < 54) return Weather::Cloudy;
  if (roll < 74) return Weather::Rain;
  if (roll < 88) return Weather::Wind;
  return Weather::Fog;
}

Moment momentAt(uint32_t seed, uint32_t minute) {
  return {minute, isNight(minute), weatherOn(seed, minute / kDayMinutes)};
}
