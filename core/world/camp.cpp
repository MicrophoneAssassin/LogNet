#include "world/camp.h"

#include <algorithm>
#include <cstring>

#include "world/chance.h"

namespace {

// These keep apart the different uses of the trip's seed.
constexpr uint32_t kEventLuck = 3;
constexpr uint32_t kBaitLuck = 4;

constexpr int kStartWood = 8, kStartFood = 4;

// By length. Short jobs pay more per hour, so checking in is worth it.
constexpr int kChopped[] = {6, 20, 40};
constexpr int kForaged[] = {3, 12, 24};
constexpr int kBaitFound[] = {1, 3, 5};
constexpr int kBuilt[] = {20, 90, 200};

constexpr int kBuildingWood[] = {12, 20, 32, 48};
constexpr int kBuildingWork[] = {40, 80, 160, 240};
// In materials. A delve brings home about 10, so a weekend's three can pay for all.
constexpr int kTrim[] = {4, 6, 8, 10};
const char* const kBuildingNames[] = {"woodshed", "kitchen", "smokehouse", "workshop"};
const char* const kBuildingDoes[] = {
    "Room for 100 wood instead of 40.",
    "Cooks meals for the dungeon.",
    "Smokes fish into food, and holds 80 instead of 40.",
    "Chopping brings half again, and wood takes money off shop upgrades.",
};

struct Meal {
  const char* name;
  int food;
  int fish;
  int price;  // the cheapest fish that will do
  const char* bonus;
};
const Meal kMealList[kMeals] = {
    {"trail mix", 4, 0, 0, "Quicker feet"},
    {"berry pancakes", 8, 0, 0, "Sharper eyes"},
    {"mushroom stew", 12, 0, 0, "Thicker skin"},
    {"fried fish", 3, 1, 0, "Harder hits"},
    {"fish chowder", 6, 2, 0, "A second wind"},
    {"shore dinner", 8, 1, 14, "Luckier dice"},
};

// What one choice gives, or with a minus, takes.
struct Effect {
  int wood;
  int food;
  int money;
  int fish;
  int bait;
  int baits;
};
struct Choice {
  const char* label;
  Effect effect;
  const char* result;
};
enum When { kAnyTime, kByDay, kAtNight, kInRain };
struct Event {
  When when;
  const char* text;
  Choice choices[2];  // the second is what happens if nobody answers, and is never refused
};

const Event kEvents[] = {
    {kAtNight, "A raccoon is sniffing around the food box.",
     {{"Leave out a fish", {0, 0, 0, -1, 0, 0}, "The raccoon took the fish and left the rest alone."},
      {"Chase it off", {0, -4, 0, 0, 0, 0}, "The raccoon ran off with some food."}}},
    {kAtNight, "A raccoon has the lid off the cooler!",
     {{"Toss it a snack", {0, -3, 0, 0, 0, 0}, "The raccoon took the snack and went to bed."},
      {"Shout at it", {0, 0, 0, -2, 0, 0}, "The raccoon got into the fish."}}},
    {kByDay, "A hungry hiker asks if you can spare something.",
     {{"Share lunch", {0, -4, 8, 0, 0, 0}, "The hiker insisted on paying $8."},
      {"Wave them on", {0, 0, 0, 0, 0, 0}, "The hiker walked on."}}},
    {kByDay, "A man in a truck wants to buy firewood.",
     {{"Sell 8 wood", {-8, 0, 10, 0, 0, 0}, "The truck left with the firewood."},
      {"Keep it", {0, 0, 0, 0, 0, 0}, "The truck drove off empty."}}},
    {kAnyTime, "The tarp over the woodpile has come loose.",
     {{"Weigh it down with a log", {-2, 0, 0, 0, 0, 0}, "The woodpile stayed dry."},
      {"Leave it", {-6, 0, 0, 0, 0, 0}, "Some of the wood was spoiled."}}},
    {kByDay, "There's a patch of ripe blackberries past the dock.",
     {{"Fill your hats", {0, 7, 0, 0, 0, 0}, "Blackberries for everyone."},
      {"Sell them at the shop", {0, 0, 7, 0, 0, 0}, "The blackberries sold for $7."}}},
    {kAtNight, "Fireflies are all over the meadow.",
     {{"Bait a jar with jam", {0, -2, 0, 0, kFirefly, 4}, "A jar full of fireflies, for the tackle box."},
      {"Just watch", {0, 0, 0, 0, kFirefly, 1}, "One firefly wandered into the tackle box."}}},
    {kByDay, "A fallen tree lies across the path.",
     {{"Pack a lunch and saw it up", {12, -4, 0, 0, 0, 0}, "The fallen tree is firewood now."},
      {"Break off a branch", {2, 0, 0, 0, 0, 0}, "A branch came home with someone."}}},
    {kByDay, "Old Pete has more minnows than he can use.",
     {{"Buy a bucket, $6", {0, 0, -6, 0, kMinnow, 8}, "A bucket of minnows, for the tackle box."},
      {"No thanks", {0, 0, 0, 0, 0, 0}, "Old Pete took his minnows home."}}},
    {kAnyTime, "The next camp over would like to trade.",
     {{"Swap food for wood", {9, -6, 0, 0, 0, 0}, "A fair swap with the neighbors."},
      {"Not today", {0, 0, 0, 0, 0, 0}, "The neighbors went back to their fire."}}},
    {kAtNight, "Something big is moving in the trees.",
     {{"Build up the fire", {-4, 0, 0, 0, 0, 0}, "Whatever it was stayed away."},
      {"Hide in the tent", {0, -5, 0, 0, 0, 0}, "Something helped itself to the food."}}},
    {kInRain, "The rain is getting into the tent.",
     {{"Patch it up", {-5, 0, 0, 0, 0, 0}, "Everyone slept dry."},
      {"Make hot soup instead", {0, -3, 0, 0, 0, 0}, "A damp night, helped by soup."}}},
    {kByDay, "A heron has dropped a fish on the dock.",
     {{"Take the fish", {0, 0, 0, 1, 0, 0}, "A free fish, thanks to the heron."},
      {"Leave it for the heron", {0, 0, 0, 0, kCrayfish, 3}, "The heron stirred up some crayfish."}}},
    {kByDay, "Ranger Lou is looking for help clearing a trail.",
     {{"Pack food and help", {0, -3, 12, 0, 0, 0}, "Ranger Lou paid $12 for the help."},
      {"Too busy", {0, 0, 0, 0, 0, 0}, "Ranger Lou managed alone."}}},
    {kAnyTime, "A mouse has found the trail mix.",
     {{"Set out a few crumbs", {0, -2, 0, 0, 0, 0}, "The mouse was happy with crumbs."},
      {"Ignore it", {0, -5, 0, 0, 0, 0}, "The mouse told its friends."}}},
};
constexpr int kEventCount = sizeof kEvents / sizeof *kEvents;
constexpr int kEventPercent = 6;  // at each step with none open: about one in three hours
constexpr uint32_t kEventMinutes = 6 * 60;

bool readIndex(JsonVariantConst in, int limit, int& out) {
  if (!in.is<int>() || in.as<int>() < 0 || in.as<int>() >= limit) return false;
  out = in;
  return true;
}

int countFish(const std::array<int, kFish>& fish) {
  int total = 0;
  for (int count : fish) total += count;
  return total;
}

bool affordable(const Effect& effect, const Stores& stores) {
  return stores.wood + effect.wood >= 0 && stores.food + effect.food >= 0 &&
         stores.money + effect.money >= 0 && countFish(stores.fish) + effect.fish >= 0;
}

// Never above the storage limit, and never below what was already there.
void change(int& store, int by, int max) {
  store = by > 0 ? std::max(store, std::min(max, store + by)) : std::max(0, store + by);
}

}  // namespace

const char* Camp::mealName(int meal) { return kMealList[meal].name; }
int Camp::wood(Building building) { return kBuildingWood[building]; }
int Camp::work(Building building) { return kBuildingWork[building]; }
int Camp::trim(Building building) { return kTrim[building]; }
int Camp::woodMax(int woodshed) { return woodshed ? 100 : 40; }

void Camp::start(Stores& stores) {
  *this = Camp();
  stores.wood = kStartWood;
  stores.food = kStartFood;
}

bool Camp::handles(const char* what) {
  for (const char* name : {"job", "collect", "hurry", "cook", "smoke", "trim", "answer"}) {
    if (strcmp(what, name) == 0) return true;
  }
  return false;
}

Camp::Camper* Camp::find(const std::string& token) {
  for (Camper& camper : campers_) {
    if (camper.token == token) return &camper;
  }
  return nullptr;
}

// Each action names the result it wants, so doing it twice does nothing more:
//   {"do":"job","job":0,"length":1}       chop (0), forage (1) or, with "build"
//                                         naming a building, build (2)
//   {"do":"collect"}                      everything every camper has brought back
//   {"do":"hurry","who":0,"end":125}      pay to finish that camper's job now
//   {"do":"cook","meal":3,"from":1}       one more, if there is still just 1
//   {"do":"smoke","fish":3,"from":4}      smoke one, if the cooler still has 4
//   {"do":"trim","build":1}               decorate a building with materials
//   {"do":"answer","event":7,"choice":0}
const char* Camp::act(const Shop::Player& player, JsonObjectConst in, const Moment& now, uint32_t seed,
                      Stores& stores, Shop& shop, Report& report) {
  const char* what = in["do"] | "";
  auto is = [what](const char* name) { return strcmp(what, name) == 0; };
  if (is("job")) return begin(player, in, now, seed, stores, shop, report);
  if (is("answer")) return answer(player, in, stores, shop, report);
  if (is("collect")) {
    for (Camper& camper : campers_) {
      if (camper.busy && camper.done) collect(camper, stores, shop, report);
    }
    return nullptr;
  }
  if (is("hurry")) {
    int who = 0;
    if (!readIndex(in["who"], static_cast<int>(campers_.size()), who) || !in["end"].is<uint32_t>()) return "bad_message";
    Camper& camper = campers_[who];
    if (!camper.busy || camper.done || camper.end != in["end"].as<uint32_t>() || camper.end <= now.minute) return nullptr;
    int price = static_cast<int>((camper.end - now.minute + 9) / 10);
    if (stores.money < price) return "no_money";
    stores.money -= price;
    camper.end = now.minute;
    if (price > 20) report.journal.push_back(player.name + " paid $" + std::to_string(price) + " to hurry " + camper.name + "'s camper.");
    settle(now.minute, stores, report);
    return nullptr;
  }
  if (is("cook")) {
    int index = 0;
    if (!readIndex(in["meal"], kMeals, index) || !in["from"].is<int>()) return "bad_message";
    if (!built(kKitchen)) return "not_built";
    if (in["from"] != stores.meals[index]) return nullptr;  // someone else just cooked one
    const Meal& meal = kMealList[index];
    if (stores.meals[index] >= kMaxMeals) return "meals_full";
    if (stores.food < meal.food) return "no_food";
    std::array<int, kFish> fish = stores.fish;
    for (int i = 0; i < meal.fish; i++) {
      int used = cheapestFish(fish, meal.price);
      if (used < 0) return "no_fish";
      fish[used]--;
    }
    stores.fish = fish;
    stores.food -= meal.food;
    stores.meals[index]++;
    report.deeds[kCooked]++;
    return nullptr;
  }
  if (is("smoke")) {
    int fish = 0;
    if (!readIndex(in["fish"], kFish, fish) || !in["from"].is<int>()) return "bad_message";
    if (!built(kSmokehouse)) return "not_built";
    if (in["from"] != stores.fish[fish]) return nullptr;
    if (stores.fish[fish] == 0) return "no_fish";
    if (stores.food >= foodMax()) return "storage_full";
    stores.fish[fish]--;
    change(stores.food, 2 + kLake[fish].price / 8, foodMax());
    return nullptr;
  }
  if (is("trim")) {
    int build = 0;
    if (!readIndex(in["build"], kBuildings, build)) return "bad_message";
    if (!built(static_cast<Building>(build))) return "not_built";
    if (trimmed_[build]) return nullptr;  // someone else just did
    if (stores.materials < kTrim[build]) return "no_materials";
    stores.materials -= kTrim[build];
    trimmed_[build] = true;
    report.journal.push_back(player.name + " trimmed the " + kBuildingNames[build] + " with finds from the woods.");
    report.news.push_back(report.journal.back());
    return nullptr;
  }
  return "bad_message";
}

const char* Camp::begin(const Shop::Player& player, JsonObjectConst in, const Moment& now, uint32_t seed,
                        Stores& stores, Shop& shop, Report& report) {
  int job = 0, length = 0, build = 0;
  if (!readIndex(in["job"], kJobs, job) || !readIndex(in["length"], kLengths, length)) return "bad_message";
  if (job == kBuild && !readIndex(in["build"], kBuildings, build)) return "bad_message";
  Camper* camper = find(player.token);
  if (camper && camper->busy && !camper->done) {
    bool same = camper->job == job && camper->length == length && (job != kBuild || camper->build == build);
    return same ? nullptr : "busy";
  }
  Building building = static_cast<Building>(build);
  if (job == kBuild) {
    if (built(building)) return "built";
    // Wood this camper is standing there holding counts too.
    bool holding = camper && camper->busy && camper->job == kChop;
    int have = holding ? std::min(woodMax(), stores.wood + camper->haul) : stores.wood;
    if (!paid_[building] && have < wood(building)) return "no_wood";
  }
  if (!camper) {
    if (campers_.size() >= kMaxCampers) {
      auto idle = std::find_if(campers_.begin(), campers_.end(), [](const Camper& other) { return !other.busy; });
      if (idle == campers_.end()) return "camp_full";
      campers_.erase(idle);
    }
    campers_.push_back(Camper());
    camper = &campers_.back();
    camper->token = player.token;
  }
  camper->name = player.name;
  // Whatever it had brought back is put away first.
  if (camper->busy) collect(*camper, stores, shop, report);
  if (job == kBuild && !paid_[building]) {
    stores.wood -= wood(building);
    paid_[building] = true;
    report.journal.push_back(player.name + " started on the " + kBuildingNames[building] + ".");
  }
  uint32_t minutes = kMinutes[length];
  if (now.weather == Weather::Rain) minutes += minutes / 4;
  camper->busy = true;
  camper->done = false;
  camper->job = job;
  camper->length = length;
  camper->build = build;
  camper->end = now.minute + minutes;
  camper->haul = camper->baitCount = 0;
  if (job == kForage) {
    Chance chance(seed, now.minute, kBaitLuck);
    camper->bait = now.night ? kFirefly : chance.below(2) ? kMinnow : kCrayfish;
  }
  return nullptr;
}

void Camp::collect(Camper& camper, Stores& stores, Shop& shop, Report& report) {
  // What doesn't fit is left behind.
  if (camper.job == kChop) {
    change(stores.wood, camper.haul, woodMax());
    report.deeds[kWoodIn] += camper.haul;
  }
  if (camper.job == kForage) {
    change(stores.food, camper.haul, foodMax());
    report.deeds[kFoodIn] += camper.haul;
    shop.addBait(camper.bait, camper.baitCount);
  }
  camper.busy = camper.done = false;
}

bool Camp::settle(uint32_t minute, Stores& stores, Report& report) {
  bool any = false;
  while (true) {
    // In the order they finish, so it makes no difference how often this runs.
    Camper* next = nullptr;
    for (Camper& camper : campers_) {
      if (camper.busy && !camper.done && camper.end <= minute && (!next || camper.end < next->end)) next = &camper;
    }
    if (!next) break;
    any = true;
    next->done = true;
    if (next->job == kBuild) {
      Building building = static_cast<Building>(next->build);
      next->busy = false;  // nothing to collect
      if (built(building)) continue;
      progress_[building] = std::min(work(building), progress_[building] + kBuilt[next->length]);
      if (!built(building)) continue;
      std::string line = std::string("The ") + kBuildingNames[building] + " is built!";
      report.journal.push_back(line);
      report.news.push_back(line);
      stores.carpentry = built(kWorkshop);
      continue;
    }
    if (next->job == kChop) {
      next->haul = kChopped[next->length];
      if (built(kWorkshop)) next->haul += next->haul / 2;
    } else {
      next->haul = kForaged[next->length];
      next->baitCount = kBaitFound[next->length];
    }
    // Short jobs are too many to write down.
    if (next->length > 0) {
      report.journal.push_back(next->name + "'s camper came back with " + std::to_string(next->haul) +
                               (next->job == kChop ? " wood." : " food."));
    }
  }
  return any;
}

std::string Camp::resolve(int choice, Stores& stores, Shop& shop) {
  const Choice& chosen = kEvents[event_ - 1].choices[choice];
  const Effect& effect = chosen.effect;
  change(stores.wood, effect.wood, woodMax());
  change(stores.food, effect.food, foodMax());
  stores.money = std::max(0, stores.money + effect.money);
  for (int i = 0; i > effect.fish; i--) {
    int gone = cheapestFish(stores.fish, 0);
    if (gone >= 0) stores.fish[gone]--;
  }
  if (effect.fish > 0) stores.fish[1] += effect.fish;  // a perch, squeezed in even if there's no room
  shop.addBait(effect.bait, effect.baits);
  event_ = 0;
  return chosen.result;
}

const char* Camp::answer(const Shop::Player& player, JsonObjectConst in, Stores& stores, Shop& shop,
                         Report& report) {
  int choice = 0;
  if (!in["event"].is<uint32_t>() || !readIndex(in["choice"], 2, choice)) return "bad_message";
  if (!event_ || in["event"].as<uint32_t>() != eventId_) return "event_gone";
  if (choice == 0 && !affordable(kEvents[event_ - 1].choices[0].effect, stores)) return "cannot_afford";
  std::string line = player.name + ": " + resolve(choice, stores, shop);
  report.journal.push_back(line);
  report.news.push_back(line);
  return nullptr;
}

void Camp::step(uint32_t seed, uint32_t number, const Moment& now, Stores& stores, Shop& shop,
                Report& report) {
  uint32_t end = now.minute + 10;
  settle(end, stores, report);
  if (event_) {
    if (end >= eventEnds_) report.journal.push_back("Nobody answered. " + resolve(1, stores, shop));
    return;
  }
  Chance chance(seed, number, kEventLuck);
  if (chance.below(100) >= kEventPercent) return;
  auto fits = [&](const Event& event) {
    if (event.when == kByDay) return !now.night;
    if (event.when == kAtNight) return now.night;
    if (event.when == kInRain) return now.weather == Weather::Rain;
    return true;
  };
  int count = static_cast<int>(std::count_if(kEvents, kEvents + kEventCount, fits));
  int pick = chance.below(count);
  int index = 0;
  while (!fits(kEvents[index]) || pick-- > 0) index++;
  event_ = index + 1;
  eventId_++;
  eventEnds_ = end + kEventMinutes;
  report.news.push_back(kEvents[index].text);
}

void Camp::describe(const std::string& token, const Moment& now, const Stores& stores,
                    JsonObject out) const {
  out["t"] = "camp";
  out["wood"] = stores.wood;
  out["woodMax"] = woodMax();
  out["food"] = stores.food;
  out["foodMax"] = foodMax();
  out["materials"] = stores.materials;

  JsonArray minutes = out["minutes"].to<JsonArray>();
  JsonArray chop = out["chop"].to<JsonArray>();
  JsonArray forage = out["forage"].to<JsonArray>();
  JsonArray work = out["work"].to<JsonArray>();
  for (int i = 0; i < kLengths; i++) {
    uint32_t base = kMinutes[i];
    minutes.add(now.weather == Weather::Rain ? base + base / 4 : base);
    chop.add(built(kWorkshop) ? kChopped[i] + kChopped[i] / 2 : kChopped[i]);
    forage.add(kForaged[i]);
    work.add(kBuilt[i]);
  }

  int ready = 0;
  JsonArray campers = out["campers"].to<JsonArray>();
  for (const Camper& camper : campers_) {
    JsonObject entry = campers.add<JsonObject>();
    entry["name"] = camper.name;
    entry["mine"] = camper.token == token;
    if (!camper.busy) continue;
    entry["job"] = camper.job;
    entry["end"] = camper.end;
    entry["done"] = camper.done;
    if (camper.job == kBuild) entry["build"] = camper.build;
    if (!camper.done) continue;
    ready++;
    entry["haul"] = camper.haul;
    if (camper.job == kForage) {
      entry["bait"] = camper.bait;
      entry["baits"] = camper.baitCount;
    }
  }
  out["ready"] = ready;

  JsonArray buildings = out["buildings"].to<JsonArray>();
  for (int i = 0; i < kBuildings; i++) {
    JsonObject entry = buildings.add<JsonObject>();
    entry["name"] = kBuildingNames[i];
    entry["does"] = kBuildingDoes[i];
    entry["wood"] = kBuildingWood[i];
    entry["work"] = kBuildingWork[i];
    entry["progress"] = progress_[i];
    entry["paid"] = paid_[i];
    entry["trim"] = kTrim[i];
    entry["trimmed"] = trimmed_[i];
  }

  if (event_) {
    const Event& event = kEvents[event_ - 1];
    JsonObject entry = out["event"].to<JsonObject>();
    entry["id"] = eventId_;
    entry["text"] = event.text;
    entry["until"] = eventEnds_;
    JsonArray choices = entry["choices"].to<JsonArray>();
    for (int i = 0; i < 2; i++) {
      const Effect& effect = event.choices[i].effect;
      JsonObject choice = choices.add<JsonObject>();
      choice["label"] = event.choices[i].label;
      choice["ok"] = i == 1 || affordable(effect, stores);
      // What it costs or brings, so nobody has to guess.
      choice["wood"] = effect.wood;
      choice["food"] = effect.food;
      choice["money"] = effect.money;
      choice["fish"] = effect.fish;
      if (effect.baits) {
        choice["bait"] = effect.bait;
        choice["baits"] = effect.baits;
      }
    }
  }

  JsonArray meals = out["meals"].to<JsonArray>();
  for (int i = 0; i < kMeals; i++) {
    const Meal& meal = kMealList[i];
    JsonObject entry = meals.add<JsonObject>();
    entry["name"] = meal.name;
    entry["bonus"] = meal.bonus;
    entry["food"] = meal.food;
    entry["fish"] = meal.fish;
    entry["price"] = meal.price;
    entry["count"] = stores.meals[i];
    std::array<int, kFish> fish = stores.fish;
    bool ok = stores.food >= meal.food && stores.meals[i] < kMaxMeals;
    for (int n = 0; ok && n < meal.fish; n++) {
      int used = cheapestFish(fish, meal.price);
      ok = used >= 0;
      if (ok) fish[used]--;
    }
    entry["ok"] = ok;
  }

  // Only the fish there are, for the smokehouse.
  JsonArray smoke = out["smoke"].to<JsonArray>();
  for (int i = 0; i < kFish; i++) {
    if (stores.fish[i] == 0) continue;
    JsonObject entry = smoke.add<JsonObject>();
    entry["fish"] = i;
    entry["name"] = kLake[i].name;
    entry["cooler"] = stores.fish[i];
    entry["food"] = 2 + kLake[i].price / 8;
  }
}

std::string Camp::names() const {
  std::string names;
  for (size_t i = 0; i < campers_.size(); i++) {
    if (i) names += i + 1 == campers_.size() ? " and " : ", ";
    names += campers_[i].name;
  }
  return names;
}

void Camp::describeTrophies(JsonArray out) const {
  std::string names = this->names();
  for (int i = 0; i < kBuildings; i++) {
    if (!built(static_cast<Building>(i))) continue;
    JsonObject entry = out.add<JsonObject>();
    entry["title"] = std::string("The ") + kBuildingNames[i] + " at camp";
    entry["names"] = names;
  }
}

void Camp::save(JsonObject out) const {
  JsonArray campers = out["campers"].to<JsonArray>();
  for (const Camper& camper : campers_) {
    JsonArray entry = campers.add<JsonArray>();
    entry.add(camper.token);
    entry.add(camper.name);
    entry.add(camper.busy);
    entry.add(camper.done);
    entry.add(camper.job);
    entry.add(camper.length);
    entry.add(camper.build);
    entry.add(camper.end);
    entry.add(camper.haul);
    entry.add(camper.bait);
    entry.add(camper.baitCount);
  }
  JsonArray progress = out["progress"].to<JsonArray>();
  JsonArray paid = out["paid"].to<JsonArray>();
  JsonArray trimmed = out["trimmed"].to<JsonArray>();
  for (int i = 0; i < kBuildings; i++) {
    progress.add(progress_[i]);
    paid.add(paid_[i]);
    trimmed.add(trimmed_[i]);
  }
  out["event"] = event_;
  out["eventId"] = eventId_;
  out["ends"] = eventEnds_;
}

bool Camp::restore(JsonObjectConst in, Stores& stores) {
  Camp camp;
  for (JsonArrayConst entry : in["campers"].as<JsonArrayConst>()) {
    Camper camper;
    camper.token = entry[0] | "";
    camper.name = entry[1] | "";
    camper.busy = entry[2] | false;
    camper.done = entry[3] | false;
    if (!readIndex(entry[4], kJobs, camper.job) || !readIndex(entry[5], kLengths, camper.length) ||
        !readIndex(entry[6], kBuildings, camper.build) || !readIndex(entry[9], kBaits, camper.bait)) {
      return false;
    }
    camper.end = entry[7] | 0u;
    camper.haul = entry[8] | 0;
    camper.baitCount = entry[10] | 0;
    camp.campers_.push_back(camper);
  }
  if (camp.campers_.size() > kMaxCampers) return false;
  for (int i = 0; i < kBuildings; i++) {
    camp.progress_[i] = std::clamp(in["progress"][i] | 0, 0, kBuildingWork[i]);
    camp.paid_[i] = in["paid"][i] | false;
    camp.trimmed_[i] = in["trimmed"][i] | false;  // not in older saves
  }
  camp.event_ = in["event"] | 0;
  if (camp.event_ < 0 || camp.event_ > kEventCount) return false;
  camp.eventId_ = in["eventId"] | 0u;
  camp.eventEnds_ = in["ends"] | 0u;
  *this = std::move(camp);
  stores.carpentry = built(kWorkshop);
  return true;
}
