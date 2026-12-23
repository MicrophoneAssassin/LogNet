#include "world/world.h"

namespace {

constexpr int64_t kMinuteMs = 60000;
// A shorter look elsewhere isn't being away.
constexpr uint32_t kAwayMinutes = 20;

}  // namespace

World::World(Host& host) : host_(host), file_(host, "world"), journal_(host) {}

void World::load() {
  file_.read([this](JsonObjectConst in) {
    if (!in["seed"].is<uint32_t>() || in["seed"] == 0u || !in["steps"].is<uint32_t>()) return false;
    if (!clock_.restore(in["clock"], host_.nowMs())) return false;
    seed_ = in["seed"];
    steps_ = in["steps"];
    return true;
  });
  if (!started()) return;
  journal_.load(seed_);
  shownTurn_ = nextTurn(minute());
}

void World::start() {
  seed_ = host_.random() | 1;
  steps_ = 0;
  clock_.start(host_.nowMs());
  shownTurn_ = nextTurn(0);
  journal_.start(seed_);
  journal_.add(0, "The trip began.");
  save();
}

bool World::phone(const std::string& token, int64_t phoneMs) {
  if (!started()) return false;
  clock_.advance(host_.nowMs());
  int64_t before = clock_.ms();
  if (!clock_.phone(token, phoneMs)) return false;
  // Nobody was there while the power was off.
  if (!catchUp(false)) save();
  return clock_.ms() != before;
}

bool World::tick(bool present) {
  if (!started()) return false;
  clock_.advance(host_.nowMs());
  bool stepped = catchUp(present);
  uint32_t turn = nextTurn(minute());
  bool turned = turn != shownTurn_;
  shownTurn_ = turn;
  return stepped || turned;
}

bool World::catchUp(bool present) {
  uint32_t due = minute() / kStepMinutes;
  if (steps_ >= due) return false;
  while (steps_ < due) step(++steps_, present);
  save();
  return true;
}

void World::step(uint32_t, bool) {}

// The journal goes second: a power cut in between loses a line, never goods.
void World::save() {
  JsonDocument doc;
  doc["seed"] = seed_;
  doc["steps"] = steps_;
  clock_.save(doc["clock"].to<JsonObject>());
  file_.write(doc);
  journal_.save();
}

void World::describe(JsonObject out) const {
  Moment now = momentAt(seed_, minute());
  uint32_t day = now.minute / kDayMinutes;
  out["t"] = "world";
  out["trip"] = seed_;
  out["ms"] = clock_.ms();
  out["day"] = day + 1;
  out["night"] = now.night;
  out["turnMs"] = nextTurn(now.minute) * kMinuteMs - clock_.ms();
  out["weather"] = weatherName(now.weather);
  out["tomorrow"] = weatherName(weatherOn(seed_, day + 1));
}

bool World::describeAway(JsonObjectConst since, JsonObject out) const {
  if (since["trip"] != seed_ || !since["minute"].is<uint32_t>()) return false;
  uint32_t from = since["minute"];
  if (minute() < from + kAwayMinutes) return false;
  out["t"] = "away";
  out["minutes"] = minute() - from;
  return journal_.describeSince(from, out["list"].to<JsonArray>()) > 0;
}
