#include "world/trip_clock.h"

#include <algorithm>
#include <cstdlib>

namespace {

// Smaller changes are only the delay of the Wi-Fi, and not worth a write.
constexpr int64_t kWorthSaving = 30 * 1000;

}  // namespace

void TripClock::start(uint32_t uptime) {
  *this = TripClock();
  uptime_ = uptime;
}

void TripClock::advance(uint32_t uptime) {
  ms_ += static_cast<uint32_t>(uptime - uptime_);  // right even when uptime has wrapped
  uptime_ = uptime;
}

bool TripClock::phone(const std::string& token, int64_t phoneMs) {
  auto find = [&] {
    return std::find_if(phones_.begin(), phones_.end(),
                        [&](const Phone& phone) { return phone.token == token; });
  };
  auto known = find();
  bool worth = known == phones_.end();
  if (!settled_ && known != phones_.end() && known->start != start_) {
    settle(Phone(*known), phoneMs);
    worth = true;
    known = find();
  }
  int64_t ahead = phoneMs - ms_;
  if (known != phones_.end()) {
    worth = worth || std::abs(known->ahead - ahead) > kWorthSaving;
    phones_.erase(known);
  }
  phones_.push_back({token, ahead, start_});
  if (phones_.size() > kMaxPhones) phones_.erase(phones_.begin());
  return worth;
}

void TripClock::settle(const Phone& known, int64_t phoneMs) {
  int64_t gap = phoneMs - known.ahead - ms_;
  bool capped = gap > kMaxGap;
  int64_t credit = std::clamp<int64_t>(gap, 0, kMaxGap);
  settled_ = true;
  if (credit == 0) return;
  ms_ += credit;
  // Phones measured since this start didn't know about the gap.
  for (Phone& phone : phones_) {
    if (phone.start == start_) phone.ahead -= credit;
  }
  // Older ones still hold, unless part of the gap was cut off. Those measured
  // between this phone and now missed an unknown share of it, so drop them.
  phones_.erase(std::remove_if(phones_.begin(), phones_.end(),
                               [&](const Phone& phone) {
                                 return phone.start != start_ && (capped || phone.start > known.start);
                               }),
                phones_.end());
}

void TripClock::save(JsonObject out) const {
  out["ms"] = ms_;
  out["start"] = start_;
  JsonArray phones = out["phones"].to<JsonArray>();
  for (const Phone& phone : phones_) {
    JsonArray entry = phones.add<JsonArray>();
    entry.add(phone.token);
    entry.add(phone.ahead);
    entry.add(phone.start);
  }
}

bool TripClock::restore(JsonObjectConst in, uint32_t uptime) {
  if (!in["ms"].is<int64_t>() || in["ms"].as<int64_t>() < 0) return false;
  start(uptime);
  ms_ = in["ms"];
  start_ = (in["start"] | 0u) + 1;
  settled_ = false;
  for (JsonArrayConst entry : in["phones"].as<JsonArrayConst>()) {
    if (!entry[0].is<const char*>() || !entry[1].is<int64_t>()) continue;
    phones_.push_back({entry[0].as<const char*>(), entry[1], entry[2] | 0u});
  }
  return true;
}
