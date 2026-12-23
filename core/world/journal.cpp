#include "world/journal.h"

#include <algorithm>

Journal::Journal(Host& host)
    : files_{Saved(host, "journal_0"), Saved(host, "journal_1"), Saved(host, "journal_2"),
             Saved(host, "journal_3")} {}

void Journal::start(uint32_t trip) {
  trip_ = trip;
  next_ = 1;
  entries_.clear();
  changed_ = {};
}

void Journal::load(uint32_t trip) {
  start(trip);
  for (Saved& file : files_) {
    file.read([&](JsonObjectConst in) {
      if (!in["list"].is<JsonArrayConst>()) return false;
      if (in["trip"] != trip) return true;
      for (JsonArrayConst entry : in["list"].as<JsonArrayConst>()) {
        entries_.push_back({entry[0] | 0u, entry[1] | 0u, entry[2] | "", entry[3] | 0, entry[4] | 0});
      }
      return true;
    });
  }
  std::sort(entries_.begin(), entries_.end(),
            [](const Entry& a, const Entry& b) { return a.id < b.id; });
  if (!entries_.empty()) next_ = entries_.back().id + 1;
}

void Journal::add(uint32_t minute, const std::string& text) { add({0, minute, text, 0, 0}); }

void Journal::addSales(uint32_t minute, int fish, int money) { add({0, minute, "", fish, money}); }

void Journal::add(Entry entry) {
  entry.id = next_++;
  entries_.push_back(std::move(entry));
  // Whatever the file held on its last turn makes way for this.
  uint32_t file = entries_.back().id / kPerFile;
  if (file >= kFiles) {
    uint32_t oldest = (file - kFiles + 1) * kPerFile;
    entries_.erase(entries_.begin(),
                   std::find_if(entries_.begin(), entries_.end(),
                                [oldest](const Entry& kept) { return kept.id >= oldest; }));
  }
  changed_[file % kFiles] = true;
}

void Journal::save() {
  for (size_t i = 0; i < kFiles; i++) {
    if (!changed_[i]) continue;
    JsonDocument doc;
    doc["trip"] = trip_;
    JsonArray list = doc["list"].to<JsonArray>();
    for (const Entry& entry : entries_) {
      if (entry.id / kPerFile % kFiles != i) continue;
      JsonArray out = list.add<JsonArray>();
      out.add(entry.id);
      out.add(entry.minute);
      out.add(entry.text);
      if (entry.fish == 0) continue;
      out.add(entry.fish);
      out.add(entry.money);
    }
    files_[i].write(doc);
    changed_[i] = !files_[i].ok();  // so a failed write is tried again
  }
}

bool Journal::saved() const {
  return std::all_of(files_.begin(), files_.end(), [](const Saved& file) { return file.ok(); });
}

void Journal::describe(const Entry& entry, JsonObject out) {
  out["id"] = entry.id;
  out["minute"] = entry.minute;
  if (entry.fish) {
    out["fish"] = entry.fish;
    out["money"] = entry.money;
  } else {
    out["text"] = entry.text;
  }
}

void Journal::describe(uint32_t before, JsonObject out) const {
  out["t"] = "journal";
  out["trip"] = trip_;
  JsonArray list = out["list"].to<JsonArray>();
  size_t end = entries_.size();
  while (before && end > 0 && entries_[end - 1].id >= before) end--;
  size_t from = end > kPerPage ? end - kPerPage : 0;
  for (size_t i = end; i > from; i--) describe(entries_[i - 1], list.add<JsonObject>());
  out["older"] = from > 0;
  out["newer"] = end < entries_.size();
}

void Journal::describeAll(JsonArray out) const {
  for (const Entry& entry : entries_) describe(entry, out.add<JsonObject>());
}

size_t Journal::describeSince(uint32_t minute, JsonArray out) const {
  size_t count = 0;
  for (size_t i = entries_.size(); i > 0 && entries_[i - 1].minute > minute; i--) {
    if (count++ < kPerPage) describe(entries_[i - 1], out.add<JsonObject>());
  }
  return count;
}
