#include "notes.h"

#include <algorithm>

#include "text.h"

Notes::Notes(Host& host) : padFile_(host, "pad"), checklistFile_(host, "checklist") {}

void Notes::load() {
  padFile_.read([this](JsonObjectConst in) {
    if (!in["v"].is<uint32_t>() || !in["text"].is<const char*>()) return false;
    padVersion_ = in["v"];
    padText_ = in["text"].as<const char*>();
    padBy_ = in["by"] | "";
    return true;
  });
  checklistFile_.read([this](JsonObjectConst in) {
    if (!in["next"].is<uint32_t>() || !in["list"].is<JsonArrayConst>()) return false;
    nextId_ = in["next"];
    for (JsonObjectConst item : in["list"].as<JsonArrayConst>()) {
      items_.push_back({item["id"] | 0u, item["token"] | "", item["name"] | "",
                        item["text"] | "", item["done"] | false, item["doneBy"] | ""});
    }
    return true;
  });
}

bool Notes::writePad(uint32_t version, const std::string& raw, const std::string& name) {
  if (version != padVersion_) return false;
  std::string text = cleanBlock(raw, kMaxPadChars);
  if (text == padText_) return true;
  padText_ = text;
  padBy_ = name;
  padVersion_++;
  JsonDocument doc;
  doc["v"] = padVersion_;
  doc["text"] = padText_;
  doc["by"] = padBy_;
  padFile_.write(doc);
  return true;
}

Notes::Added Notes::addItem(const std::string& token, const std::string& name,
                            const std::string& raw) {
  std::string text = cleanLine(raw, kMaxItemChars);
  if (text.empty()) return Added::Empty;
  if (items_.size() >= kMaxItems) return Added::Full;
  items_.push_back({nextId_++, token, name, text, false, ""});
  saveChecklist();
  return Added::Ok;
}

void Notes::checkItem(uint32_t id, bool done, const std::string& name) {
  for (Item& item : items_) {
    if (item.id != id || item.done == done) continue;
    item.done = done;
    item.doneBy = done ? name : "";
    saveChecklist();
  }
}

bool Notes::removeDone(uint32_t id) {
  auto it = std::find_if(items_.begin(), items_.end(),
                         [id](const Item& item) { return item.id == id && item.done; });
  if (it == items_.end()) return false;
  items_.erase(it);
  return true;
}

void Notes::saveChecklist() {
  JsonDocument doc;
  doc["next"] = nextId_;
  JsonArray list = doc["list"].to<JsonArray>();
  for (const Item& item : items_) {
    JsonObject out = list.add<JsonObject>();
    out["id"] = item.id;
    out["token"] = item.token;
    out["name"] = item.name;
    out["text"] = item.text;
    out["done"] = item.done;
    out["doneBy"] = item.doneBy;
  }
  checklistFile_.write(doc);
}

void Notes::describePad(JsonObject out) const {
  out["t"] = "pad";
  out["v"] = padVersion_;
  out["text"] = padText_;
  out["by"] = padBy_;
}

void Notes::describeChecklist(const std::string& token, JsonObject out) const {
  out["t"] = "checklist";
  JsonArray list = out["list"].to<JsonArray>();
  for (const Item& item : items_) {
    JsonObject entry = list.add<JsonObject>();
    entry["id"] = item.id;
    entry["name"] = item.name;
    entry["text"] = item.text;
    entry["done"] = item.done;
    entry["doneBy"] = item.doneBy;
    entry["mine"] = item.token == token;  // the token itself stays here
  }
}
