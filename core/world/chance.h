#pragma once

#include <cstdint>

// Luck that comes out the same every time for the same trip, step and purpose,
// so catching up twelve hours at once matches living through them, and pulling
// the plug can't reroll anything.
class Chance {
 public:
  Chance(uint32_t seed, uint32_t step, uint32_t purpose)
      : state_((static_cast<uint64_t>(seed) << 32 | step) + purpose * 0xd1342543de82ef95ull) {}

  uint32_t next() {  // SplitMix64
    uint64_t z = (state_ += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
  }
  int below(int limit) { return static_cast<int>(next() % static_cast<uint32_t>(limit)); }

 private:
  uint64_t state_;
};
