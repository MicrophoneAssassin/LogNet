#include "notes.h"

#include "text.h"

Notes::Notes(Host& host) : padFile_(host, "pad"), messagesFile_(host, "messages") {}

void Notes::load() {
  padFile_.read([this](JsonObjectConst in) {
    if (!in["v"].is<uint32_t>() || !in["text"].is<const char*>()) return false;
    padVersion_ = in["v"];
    padText_ = in["text"].as<const char*>();
    padBy_ = in["by"] | "";
    return true;
  });
  messagesFile_.read([this](JsonObjectConst in) {
    if (!in["next"].is<uint32_t>() || !in["list"].is<JsonArrayConst>()) return false;
    nextId_ = in["next"];
    for (JsonObjectConst item : in["list"].as<JsonArrayConst>()) {
      messages_.push_back({item["id"] | 0u, item["at"] | 0u, item["token"] | "",
                           item["name"] | "", item["text"] | ""});
    }
    trim();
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

bool Notes::addMessage(const std::string& token, const std::string& name,
                       const std::string& raw, uint32_t at) {
  std::string text = cleanLine(raw, kMaxMessageChars);
  if (text.empty()) return false;
  messages_.push_back({nextId_++, at, token, name, text});
  trim();
  saveMessages();
  return true;
}

void Notes::clearMessages(uint32_t upTo) {
  if (messages_.empty() || messages_.front().id > upTo) return;
  while (!messages_.empty() && messages_.front().id <= upTo) messages_.pop_front();
  saveMessages();
}

void Notes::trim() {
  size_t bytes = 0;
  for (const Message& message : messages_) bytes += message.text.size();
  while (messages_.size() > kMaxMessages || bytes > kMaxMessageBytes) {
    bytes -= messages_.front().text.size();
    messages_.pop_front();
  }
}

void Notes::saveMessages() {
  JsonDocument doc;
  doc["next"] = nextId_;
  JsonArray list = doc["list"].to<JsonArray>();
  for (const Message& message : messages_) {
    JsonObject item = list.add<JsonObject>();
    item["id"] = message.id;
    item["at"] = message.at;
    item["token"] = message.token;
    item["name"] = message.name;
    item["text"] = message.text;
  }
  messagesFile_.write(doc);
}

void Notes::describePad(JsonObject out) const {
  out["t"] = "pad";
  out["v"] = padVersion_;
  out["text"] = padText_;
  out["by"] = padBy_;
}

void Notes::describeMessages(const std::string& token, JsonObject out) const {
  out["t"] = "messages";
  JsonArray list = out["list"].to<JsonArray>();
  for (const Message& message : messages_) {
    JsonObject item = list.add<JsonObject>();
    item["id"] = message.id;
    item["at"] = message.at;
    item["name"] = message.name;
    item["text"] = message.text;
    item["mine"] = message.token == token;  // the token itself stays here
  }
}
