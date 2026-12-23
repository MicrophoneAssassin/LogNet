#include "world/heroes.h"

#include <algorithm>
#include <cstring>

#include "games/dungeon.h"
#include "world/camp.h"

bool Heroes::handles(const char* what) {
  for (const char* name : {"hero", "fit", "pack", "claim"}) {
    if (strcmp(what, name) == 0) return true;
  }
  return false;
}

Heroes::Hero* Heroes::find(const std::string& token) {
  for (Hero& hero : heroes_) {
    if (hero.token == token) return &hero;
  }
  return nullptr;
}

// Latecomers start one level below the highest, so nobody is left behind.
Heroes::Hero* Heroes::create(const std::string& token, const std::string& name, int cls) {
  if (heroes_.size() >= kMax) return nullptr;
  int level = 1;
  for (const Hero& hero : heroes_) level = std::max(level, hero.level - 1);
  heroes_.push_back({token, name, cls, level, 0});
  return &heroes_.back();
}

// Each action names the result it wants, so doing it twice does nothing more:
//   {"do":"hero","cls":1}     be a fighter (0), scout (1) or mage (2)
//   {"do":"fit","gear":2}     put a piece of the shared gear on your hero, as its 2nd
//   {"do":"pack","meal":3}    bring a meal on the next delve, from 1, or 0 for none
//   {"do":"claim","who":0}    take over that hero, for a lost or new phone. Its
//                             owner gets yours, if you had one
const char* Heroes::act(const Shop::Player& player, JsonObjectConst in, Stores& stores, Report& report) {
  const char* what = in["do"] | "";
  auto is = [what](const char* name) { return strcmp(what, name) == 0; };
  auto number = [&](const char* key) { return in[key].is<int>() ? in[key].as<int>() : -1; };
  Hero* mine = find(player.token);
  if (is("hero")) {
    int cls = number("cls");
    if (cls < 0 || cls >= Dungeon::kClasses) return "bad_message";
    if (!mine) mine = create(player.token, player.name, cls);
    if (!mine) return "heroes_full";
    mine->name = player.name;
    mine->cls = cls;
    return nullptr;
  }
  if (is("fit")) {
    int gear = number("gear");
    if (!mine || gear < 1 || gear > Dungeon::kMaxGear) return "bad_message";
    if (gear <= mine->gear) return nullptr;
    if (gear != mine->gear + 1) return "bad_message";
    if (stores.gear < 1) return "no_gear";
    stores.gear--;
    mine->gear = gear;
    return nullptr;
  }
  if (is("pack")) {
    int meal = number("meal");
    if (meal < 0 || meal > kMeals) return "bad_message";
    if (meal > 0 && stores.meals[meal - 1] == 0) return "no_meal";
    packed_ = meal;
    return nullptr;
  }
  int who = number("who");
  if (who < 0 || who >= static_cast<int>(heroes_.size())) return "bad_message";
  Hero& wanted = heroes_[who];
  if (wanted.token == player.token) return nullptr;
  report.journal.push_back(player.name + " took over " + wanted.name + "'s hero.");
  report.news.push_back(report.journal.back());
  if (mine) {
    std::swap(mine->token, wanted.token);
    std::swap(mine->name, wanted.name);
  } else {
    wanted.token = player.token;
  }
  wanted.name = player.name;
  return nullptr;
}

void Heroes::party(const std::vector<Seat>& seats, JsonArray out, JsonArray ids) {
  int counts[Dungeon::kClasses] = {};
  auto rarest = [&] { return static_cast<int>(std::min_element(counts, counts + Dungeon::kClasses) - counts); };
  for (const Seat& seat : seats) {
    if (const Hero* hero = seat.token.empty() ? nullptr : find(seat.token)) counts[hero->cls]++;
  }
  int levels = 0, people = 0;
  std::vector<Hero> going;
  for (const Seat& seat : seats) {
    if (seat.token.empty()) continue;
    Hero* hero = find(seat.token);
    if (!hero) {
      int cls = rarest();
      hero = create(seat.token, seat.name, cls);
      counts[cls]++;
      if (!hero) {
        going.push_back({seat.token, seat.name, cls, 1, 0});  // no room to keep one
        levels++;
        people++;
        continue;
      }
    }
    hero->name = seat.name;
    ids.add(static_cast<int>(hero - heroes_.data()));
    going.push_back(*hero);
    levels += hero->level;
    people++;
  }
  size_t next = 0;
  for (const Seat& seat : seats) {
    JsonObject member = out.add<JsonObject>();
    member["name"] = seat.name;
    member["hired"] = seat.token.empty();
    if (seat.token.empty()) {
      int cls = rarest();
      counts[cls]++;
      member["cls"] = cls;
      member["level"] = people ? (levels + people / 2) / people : 1;
      member["gear"] = 0;
    } else {
      const Hero& hero = going[next++];
      member["cls"] = hero.cls;
      member["level"] = hero.level;
      member["gear"] = hero.gear;
    }
  }
}

void Heroes::levelUp(int hero) {
  if (hero < 0 || hero >= static_cast<int>(heroes_.size())) return;
  heroes_[hero].level = std::min(heroes_[hero].level + 1, Dungeon::kMaxLevel);
}

std::string Heroes::names(JsonArrayConst ids) const {
  std::string names;
  for (size_t i = 0; i < ids.size(); i++) {
    int id = ids[i] | -1;
    if (id < 0 || id >= static_cast<int>(heroes_.size())) continue;
    if (!names.empty()) names += i + 1 == ids.size() ? " and " : ", ";
    names += heroes_[id].name;
  }
  return names.empty() ? "Someone" : names;
}

int Heroes::packed(const Stores& stores) const {
  return packed_ > 0 && stores.meals[packed_ - 1] > 0 ? packed_ : 0;
}

void Heroes::describe(const std::string& token, const std::vector<std::string>& seated, const Stores& stores,
                      JsonObject out) const {
  out["t"] = "dungeon";
  JsonArray heroes = out["heroes"].to<JsonArray>();
  for (const Hero& hero : heroes_) {
    JsonObject entry = heroes.add<JsonObject>();
    entry["name"] = hero.name;
    entry["mine"] = hero.token == token;
    auto seat = std::find(seated.begin(), seated.end(), hero.token);
    if (!hero.token.empty() && seat != seated.end()) entry["seat"] = static_cast<int>(seat - seated.begin());
    entry["cls"] = hero.cls;
    entry["level"] = hero.level;
    entry["gear"] = hero.gear;
    entry["health"] = Dungeon::health(static_cast<Dungeon::Class>(hero.cls), hero.level, hero.gear);
  }
  out["materials"] = stores.materials;
  out["gear"] = stores.gear;
  out["packed"] = packed(stores);
  JsonArray meals = out["meals"].to<JsonArray>();
  for (int i = 0; i < kMeals; i++) {
    JsonObject entry = meals.add<JsonObject>();
    entry["name"] = Camp::mealName(i);
    entry["count"] = stores.meals[i];
  }
}

void Heroes::save(JsonObject out) const {
  out["packed"] = packed_;
  JsonArray list = out["list"].to<JsonArray>();
  for (const Hero& hero : heroes_) {
    JsonArray entry = list.add<JsonArray>();
    entry.add(hero.token);
    entry.add(hero.name);
    entry.add(hero.cls);
    entry.add(hero.level);
    entry.add(hero.gear);
  }
}

// A trip from before there was a dungeon has no heroes yet.
void Heroes::restore(JsonObjectConst in) {
  start();
  packed_ = std::clamp(in["packed"] | 0, 0, kMeals);
  for (JsonArrayConst entry : in["list"].as<JsonArrayConst>()) {
    if (heroes_.size() >= kMax) break;
    heroes_.push_back({entry[0] | "", entry[1] | "", std::clamp(entry[2] | 0, 0, Dungeon::kClasses - 1),
                       std::clamp(entry[3] | 1, 1, Dungeon::kMaxLevel), std::clamp(entry[4] | 0, 0, Dungeon::kMaxGear)});
  }
}
