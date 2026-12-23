#pragma once

#include <cstdint>

// The calendar of Bobtown: a day lasts 100 minutes of trip time, the last 35 of
// them night, and each day has one kind of weather.

enum class Weather { Clear, Cloudy, Rain, Wind, Fog };
constexpr int kWeathers = 5;

const char* weatherName(Weather weather);

constexpr uint32_t kDayMinutes = 100;
constexpr uint32_t kLightMinutes = 65;

constexpr bool isNight(uint32_t minute) { return minute % kDayMinutes >= kLightMinutes; }

// The minute of the next nightfall or dawn after this one.
constexpr uint32_t nextTurn(uint32_t minute) {
  return minute - minute % kDayMinutes + (isNight(minute) ? kDayMinutes : kLightMinutes);
}

// `day` counts from 0, the day the trip began, which is always clear.
Weather weatherOn(uint32_t seed, uint32_t day);

// A point in trip time, with everything the games ask about it.
struct Moment {
  uint32_t minute;
  bool night;
  Weather weather;
};
Moment momentAt(uint32_t seed, uint32_t minute);
