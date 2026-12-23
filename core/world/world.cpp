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
    if (!in["money"].is<int>() || !in["fish"].is<JsonArrayConst>() || !shop_.restore(in["shop"])) return false;
    if (!clock_.restore(in["clock"], host_.nowMs())) return false;
    seed_ = in["seed"];
    steps_ = in["steps"];
    stores_.money = in["money"];
    for (size_t i = 0; i < stores_.fish.size(); i++) stores_.fish[i] = in["fish"][i] | 0;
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
  stores_ = Stores();
  shop_.start(0);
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

void World::step(uint32_t number, bool present) {
  Moment now = momentAt(seed_, (number - 1) * kStepMinutes);
  Report report;
  shop_.step(seed_, number, now, present, stores_, report);
  write(number * kStepMinutes, report);
}

void World::write(uint32_t minute, Report& report) {
  if (report.sold) journal_.addSales(minute, report.sold, report.earned);
  for (const std::string& line : report.journal) journal_.add(minute, line);
  for (std::string& line : report.news) news_.push_back(std::move(line));
}

const char* World::act(const Shop::Player& player, JsonObjectConst in, JsonObject reply) {
  Report report;
  const char* refused = shop_.act(player, in, momentAt(seed_, minute()), host_.nowMs(),
                                  [this] { return host_.random(); }, stores_, report, reply);
  if (refused) return refused;
  write(minute(), report);
  // A line in the water isn't saved until it is over.
  if (in["do"] != "cast") save();
  return nullptr;
}

std::vector<std::string> World::takeNews() {
  std::vector<std::string> news;
  news.swap(news_);
  return news;
}

// The journal goes second: a power cut in between loses a line, never goods.
void World::save() {
  JsonDocument doc;
  doc["seed"] = seed_;
  doc["steps"] = steps_;
  doc["money"] = stores_.money;
  JsonArray fish = doc["fish"].to<JsonArray>();
  for (int count : stores_.fish) fish.add(count);
  shop_.save(doc["shop"].to<JsonObject>());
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
  out["money"] = stores_.money;
}

void World::describeShop(const std::string& token, JsonObject out) const {
  shop_.describe(token, stores_, out);
}

bool World::describeAway(JsonObjectConst since, JsonObject out) const {
  if (since["trip"] != seed_ || !since["minute"].is<uint32_t>()) return false;
  uint32_t from = since["minute"];
  if (minute() < from + kAwayMinutes) return false;
  out["t"] = "away";
  out["minutes"] = minute() - from;
  return journal_.describeSince(from, out["list"].to<JsonArray>()) > 0;
}
