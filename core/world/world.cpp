#include "world/world.h"

#include <algorithm>

namespace {

constexpr int64_t kMinuteMs = 60000;
// A shorter look elsewhere isn't being away.
constexpr uint32_t kAwayMinutes = 20;

}  // namespace

World::World(Host& host) : host_(host), file_(host, "world"), journal_(host), history_(host) {}

void World::load() {
  history_.load();
  unreadable_ = !file_.read([this](JsonObjectConst in) {
    if (!in["seed"].is<uint32_t>() || in["seed"] == 0u || !in["steps"].is<uint32_t>()) return false;
    if (!in["money"].is<int>() || !in["fish"].is<JsonArrayConst>() || !shop_.restore(in["shop"])) return false;
    if (!clock_.restore(in["clock"], host_.nowMs())) return false;
    seed_ = in["seed"];
    steps_ = in["steps"];
    stores_.money = in["money"];
    for (size_t i = 0; i < stores_.fish.size(); i++) stores_.fish[i] = in["fish"][i] | 0;
    // A trip from before there was a camp gets a new one.
    if (in["camp"].isNull() || !camp_.restore(in["camp"], stores_)) {
      camp_.start(stores_);
    } else {
      stores_.wood = in["wood"] | 0;
      stores_.food = in["food"] | 0;
      for (size_t i = 0; i < stores_.meals.size(); i++) stores_.meals[i] = in["meals"][i] | 0;
    }
    stores_.materials = in["materials"] | 0;
    stores_.gear = in["gear"] | 0;
    stores_.tokens = in["tokens"] | 0;
    prizes_.restore(in["prizes"]);
    visitors_.restore(in["visitors"]);
    heroes_.restore(in["heroes"]);
    slayers_ = in["slayers"] | "";
    paid_.clear();
    for (JsonVariantConst id : in["paid"].as<JsonArrayConst>()) paid_.push_back(id | 0u);
    trips_ = in["trips"] | 0u;
    JsonObjectConst ending = in["ending"];
    ending_ = {ending["next"] | 0u, ending["title"] | "", ending["names"] | "", ending["date"] | ""};
    return true;
  });
  if (!started()) return;
  journal_.load(seed_);
  if (ending_.next) finishTrip();  // the power went during a new trip
  shownTurn_ = nextTurn(minute());
}

void World::start() {
  if (!unreadable_) startTrip(host_.random() | 1);
}

void World::startTrip(uint32_t seed) {
  seed_ = seed;
  ending_ = Ending();
  steps_ = 0;
  clock_.start(host_.nowMs());
  shownTurn_ = nextTurn(0);
  stores_ = Stores();
  shop_.start(0);
  camp_.start(stores_);
  heroes_.start();
  prizes_ = Prizes();
  visitors_ = Visitors();
  paid_.clear();
  slayers_.clear();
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
  bool stepped = catchUp(false);
  if (!settle() && !stepped) save();
  return clock_.ms() != before;
}

bool World::tick(bool present) {
  if (!started()) return false;
  clock_.advance(host_.nowMs());
  bool stepped = catchUp(present);
  bool finished = settle();
  uint32_t turn = nextTurn(minute());
  bool turned = turn != shownTurn_;
  shownTurn_ = turn;
  return stepped || finished || turned;
}

// Camp jobs finish on their own minute, not only at a step.
bool World::settle() {
  Report report;
  if (!camp_.settle(minute(), stores_, report)) return false;
  write(minute(), report);
  save();
  return true;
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
  camp_.step(seed_, number, now, stores_, shop_, report);
  visitors_.step(seed_, number, now, camp_.built(Camp::kKitchen), shop_, report);
  write(number * kStepMinutes, report);
}

void World::write(uint32_t minute, Report& report) {
  visitors_.did(report, stores_);
  if (report.sold) journal_.addSales(minute, report.sold, report.earned);
  for (const std::string& line : report.journal) journal_.add(minute, line);
  for (std::string& line : report.news) news_.push_back(std::move(line));
}

const char* World::act(const Shop::Player& player, JsonObjectConst in, JsonObject reply) {
  settle();
  Report report;
  Moment now = momentAt(seed_, minute());
  const char* refused =
      Heroes::handles(in["do"] | "") ? heroes_.act(player, in, stores_, report)
      : Prizes::handles(in["do"] | "") ? prizes_.act(player, in, stores_, report)
      : Visitors::handles(in["do"] | "") ? visitors_.act(player, in, now.minute, stores_, shop_, report)
      : Camp::handles(in["do"] | "")
          ? camp_.act(player, in, now, seed_, stores_, shop_, report)
          : shop_.act(player, in, now, host_.nowMs(), [this] { return host_.random(); }, stores_, report, reply);
  if (refused) return refused;
  write(minute(), report);
  // A line in the water isn't saved until it is over.
  if (in["do"] != "cast") save();
  return nullptr;
}

void World::prepareDelve(const std::vector<Heroes::Seat>& seats, JsonObject out) {
  if (!started()) start();
  out["night"] = momentAt(seed_, minute()).night;
  JsonObject stake = out["stake"].to<JsonObject>();
  stake["trip"] = seed_;
  heroes_.party(seats, out["party"].to<JsonArray>(), stake["heroes"].to<JsonArray>());
  int meal = heroes_.packed(stores_);
  out["meal"] = meal;
  if (meal) out["cost"]["meal"] = meal;
  save();
}

bool World::arcadeReward(int people, JsonObject stake, JsonObject loot) const {
  int tokens = started() ? std::min(Prizes::worth(people), prizes_.left(day())) : 0;
  if (people < 1 || tokens < 1) return false;
  stake["trip"] = seed_;
  loot["tokens"] = tokens;
  return true;
}

bool World::pay(JsonObjectConst reward) {
  JsonObjectConst stake = reward["stake"], loot = reward["loot"];
  uint32_t id = reward["id"] | 0u;
  if (!started() || stake["trip"] != seed_) return true;
  if (std::find(paid_.begin(), paid_.end(), id) != paid_.end()) {
    if (!file_.ok()) save();
    return file_.ok();
  }
  paid_.push_back(id);
  if (paid_.size() > kPaid) paid_.erase(paid_.begin());

  prizes_.earn(day(), loot["tokens"] | 0, stores_);
  int meal = loot["meal"] | 0;
  if (meal > 0 && meal <= kMeals) {
    stores_.meals[meal - 1] = std::max(0, stores_.meals[meal - 1] - 1);
    heroes_.unpack();
  }
  int materials = loot["materials"] | 0, gear = loot["gear"] | 0;
  stores_.materials += materials;
  stores_.gear += gear;
  bool won = loot["won"] | false;
  std::string who = heroes_.names(stake["heroes"]);
  if (won) {
    for (JsonVariantConst hero : stake["heroes"].as<JsonArrayConst>()) heroes_.levelUp(hero | -1);
    if (slayers_.empty()) slayers_ = who;
  }
  if (won || materials || gear) {
    std::string line = who + (won ? " beat the Hollow Bear" : " came back from the woods") + " with " +
                       std::to_string(materials) + (materials == 1 ? " material" : " materials");
    if (gear) line += " and " + std::to_string(gear) + (gear == 1 ? " piece of gear" : " pieces of gear");
    Report report;
    report.journal.push_back(line + ".");
    report.news = report.journal;
    report.deeds[kMaterialsIn] = materials;
    report.deeds[kBearsBeaten] = won;
    write(minute(), report);
  }
  save();
  return file_.ok();
}

std::vector<std::string> World::takeNews() {
  std::vector<std::string> news;
  news.swap(news_);
  return news;
}

// The journal goes second: a power cut in between loses a line, never goods.
void World::save() {
  if (unreadable_) return;
  JsonDocument doc;
  doc["seed"] = seed_;
  doc["steps"] = steps_;
  doc["money"] = stores_.money;
  JsonArray fish = doc["fish"].to<JsonArray>();
  for (int count : stores_.fish) fish.add(count);
  shop_.save(doc["shop"].to<JsonObject>());
  clock_.save(doc["clock"].to<JsonObject>());
  doc["wood"] = stores_.wood;
  doc["food"] = stores_.food;
  JsonArray meals = doc["meals"].to<JsonArray>();
  for (int count : stores_.meals) meals.add(count);
  camp_.save(doc["camp"].to<JsonObject>());
  doc["materials"] = stores_.materials;
  doc["gear"] = stores_.gear;
  doc["tokens"] = stores_.tokens;
  prizes_.save(doc["prizes"].to<JsonObject>());
  visitors_.save(doc["visitors"].to<JsonObject>());
  heroes_.save(doc["heroes"].to<JsonObject>());
  if (!slayers_.empty()) doc["slayers"] = slayers_;
  JsonArray paid = doc["paid"].to<JsonArray>();
  for (uint32_t id : paid_) paid.add(id);
  doc["trips"] = trips_;
  if (ending_.next) {
    JsonObject ending = doc["ending"].to<JsonObject>();
    ending["next"] = ending_.next;
    ending["title"] = ending_.title;
    ending["names"] = ending_.names;
    ending["date"] = ending_.date;
  }
  file_.write(doc);
  if (file_.ok()) journal_.save();
}

void World::describeTrophies(const std::string& starter, JsonArray out) const {
  JsonObject trip = out.add<JsonObject>();
  std::string names = camp_.names();
  trip["title"] = "A trip to Bobtown";
  trip["names"] = names.empty() ? starter : names;
  shop_.describeRecords(out);
  camp_.describeTrophies(out);
  if (slayers_.empty()) return;
  JsonObject claw = out.add<JsonObject>();
  claw["title"] = "A claw of the Hollow Bear";
  claw["names"] = slayers_;
}

// What is ending is saved first, so a power cut can't lose the old trip halfway.
const char* World::newTrip(const std::string& name, JsonObjectConst in) {
  if (in["aside"] | false) {
    if (!unreadable_) return nullptr;  // someone else already did
    if (!file_.setAside()) return "not_saved";
    unreadable_ = false;
    trips_ = history_.next();
    start();
    news_.push_back(name + " started a new trip.");
    return nullptr;
  }
  if (!started() || !in["trip"].is<uint32_t>() || !in["trophy"].is<int>()) return "bad_message";
  if (in["trip"] != seed_) return nullptr;  // someone else already did
  std::string date = in["date"] | "";
  if (date.size() != 10 || date.find_first_not_of("0123456789-") != std::string::npos) return "bad_message";
  JsonDocument doc;
  describeTrophies(name, doc.to<JsonArray>());
  int pick = in["trophy"];
  if (pick < 0 || pick >= static_cast<int>(doc.size())) return "bad_message";

  uint32_t next = host_.random() | 1;
  if (next == seed_) next ^= 2;
  ending_ = {next, doc[pick]["title"].as<std::string>(), doc[pick]["names"].as<std::string>(), date};
  save();
  if (!file_.ok() || !finishTrip()) {
    ending_ = Ending();
    save();
    return "not_saved";
  }
  news_.push_back(name + " started a new trip.");
  return nullptr;
}

bool World::finishTrip() {
  if (!history_.shelve({seed_, ending_.title, ending_.names, ending_.date})) return false;
  JsonDocument past;
  past["date"] = ending_.date;
  journal_.describeAll(past["list"].to<JsonArray>());
  shop_.describeRecords(past["records"].to<JsonArray>());
  if (!history_.archive(trips_, past)) return false;
  trips_++;
  startTrip(ending_.next);
  return true;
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

void World::describeCamp(const std::string& token, JsonObject out) const {
  camp_.describe(token, momentAt(seed_, minute()), stores_, out);
  prizes_.describe(day(), stores_, out);
  visitors_.describe(stores_, out);
  history_.describeShelf(out["shelf"].to<JsonArray>());
}

void World::describeDungeon(const std::string& token, const std::vector<std::string>& seated, JsonObject out) const {
  heroes_.describe(token, seated, stores_, out);
}

void World::describeJournal(uint32_t before, int past, JsonObject out) {
  journal_.describe(before, out);
  history_.describeIndex(out["trips"].to<JsonArray>());
  if (past <= 0) return;
  JsonDocument old;
  history_.describeTrip(past - 1, old.to<JsonObject>());
  if (old["list"].isNull()) return;  // it has made way for a newer one
  out["past"] = past - 1;
  out["list"] = old["list"];
  out["records"] = old["records"];
  out["older"] = out["newer"] = false;
}

void World::describeTrip(JsonObject out) const {
  out["t"] = "trip";
  out["trip"] = seed_;
  if (unreadable_) out["unreadable"] = true;
  if (!started()) return;
  out["day"] = minute() / kDayMinutes + 1;
  describeTrophies("", out["trophies"].to<JsonArray>());
}

bool World::describeAway(JsonObjectConst since, JsonObject out) const {
  if (since["trip"] != seed_ || !since["minute"].is<uint32_t>()) return false;
  uint32_t from = since["minute"];
  if (minute() < from + kAwayMinutes) return false;
  out["t"] = "away";
  out["minutes"] = minute() - from;
  return journal_.describeSince(from, out["list"].to<JsonArray>()) > 0;
}
