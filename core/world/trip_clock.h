#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

// Trip time in milliseconds. It follows the board's uptime, and after a restart
// the first phone the board already knew says how long the power was off. See
// "Trip clock" in docs/bobtown.md.
class TripClock {
 public:
  static constexpr int64_t kMaxGap = 12ll * 60 * 60 * 1000;
  static constexpr size_t kMaxPhones = 16;

  void start(uint32_t uptime);
  void advance(uint32_t uptime);  // call at least every 49 days, when uptime wraps
  int64_t ms() const { return ms_; }

  // A phone connected, and its own clock says `phoneMs` (UTC). Call advance()
  // first. Returns whether anything changed that is worth saving.
  bool phone(const std::string& token, int64_t phoneMs);

  void save(JsonObject out) const;
  bool restore(JsonObjectConst in, uint32_t uptime);

 private:
  struct Phone {
    std::string token;
    int64_t ahead;   // its clock minus trip time
    uint32_t start;  // which start of the board that was measured in
  };

  void settle(const Phone& known, int64_t phoneMs);

  int64_t ms_ = 0;
  uint32_t uptime_ = 0;
  uint32_t start_ = 0;    // counts restarts
  bool settled_ = true;   // the time without power is known, or there was none
  std::vector<Phone> phones_;  // most recently seen last
};
