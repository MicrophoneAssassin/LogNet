#include "world/history.h"

#include <algorithm>

namespace {

std::string key(int slot) { return "past_" + std::to_string(slot); }

}  // namespace

History::History(Host& host) : host_(host), shelf_(host, "shelf") {}

void History::load() {
  shelf_.read([this](JsonObjectConst in) {
    if (!in["list"].is<JsonArrayConst>()) return false;
    for (JsonArrayConst entry : in["list"].as<JsonArrayConst>()) {
      trophies_.push_back({entry[0] | 0u, entry[1] | "", entry[2] | "", entry[3] | ""});
    }
    return true;
  });
  for (int slot = 0; slot < kPast; slot++) {
    Saved file(host_, key(slot));
    file.read([&](JsonObjectConst in) {
      if (!in["list"].is<JsonArrayConst>()) return false;
      past_[slot] = {true, in["number"] | 0u, in["date"] | ""};
      return true;
    });
  }
}

bool History::shelve(const Trophy& trophy) {
  std::vector<Trophy> shelf = trophies_;
  // One a trip. Another try may have picked a different one.
  if (!shelf.empty() && shelf.back().trip == trophy.trip) shelf.pop_back();
  shelf.push_back(trophy);
  if (shelf.size() > kShelf) shelf.erase(shelf.begin());
  JsonDocument doc;
  JsonArray list = doc["list"].to<JsonArray>();
  for (const Trophy& kept : shelf) {
    JsonArray entry = list.add<JsonArray>();
    entry.add(kept.trip);
    entry.add(kept.title);
    entry.add(kept.names);
    entry.add(kept.date);
  }
  shelf_.write(doc);
  if (!shelf_.ok()) return false;
  trophies_ = std::move(shelf);
  return true;
}

bool History::archive(uint32_t number, JsonDocument& doc) {
  int slot = static_cast<int>(number % kPast);
  doc["number"] = number;
  Saved file(host_, key(slot));
  file.write(doc);
  if (!file.ok()) return false;
  past_[slot] = {true, number, doc["date"] | ""};
  return true;
}

uint32_t History::next() const {
  uint32_t next = 0;
  for (const Past& past : past_) {
    if (past.there) next = std::max(next, past.number + 1);
  }
  return next;
}

void History::describeShelf(JsonArray out) const {
  for (size_t i = trophies_.size(); i-- > 0;) {
    JsonObject entry = out.add<JsonObject>();
    entry["title"] = trophies_[i].title;
    entry["names"] = trophies_[i].names;
    entry["date"] = trophies_[i].date;
  }
}

void History::describeIndex(JsonArray out) const {
  std::vector<int> slots;
  for (int slot = 0; slot < kPast; slot++) {
    if (past_[slot].there) slots.push_back(slot);
  }
  std::sort(slots.begin(), slots.end(), [this](int a, int b) { return past_[a].number > past_[b].number; });
  for (int slot : slots) {
    JsonObject entry = out.add<JsonObject>();
    entry["n"] = past_[slot].number;
    entry["date"] = past_[slot].date;
  }
}

void History::describeTrip(int n, JsonObject out) {
  int slot = n % kPast;
  if (n < 0 || !past_[slot].there || past_[slot].number != static_cast<uint32_t>(n)) return;
  Saved file(host_, key(slot));
  file.read([&](JsonObjectConst in) {
    out["list"] = in["list"];
    out["records"] = in["records"];
    return true;
  });
}
