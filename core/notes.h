#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <deque>
#include <string>

#include "host.h"
#include "saved.h"

// A shared scratchpad that anyone can edit, and a list of short messages. Both
// are capped in size and saved after every change.
class Notes {
 public:
  static constexpr size_t kMaxPadChars = 4000;
  static constexpr size_t kMaxMessageChars = 240;
  static constexpr size_t kMaxMessages = 50;
  static constexpr size_t kMaxMessageBytes = 8192;  // text of all of them together

  explicit Notes(Host& host);

  void load();

  // Returns false if the pad changed since `version`, so nobody's writing is
  // overwritten unseen.
  bool writePad(uint32_t version, const std::string& text, const std::string& name);

  // `at` is in Unix seconds. Oldest messages go when the list is full.
  // Returns false if there is nothing to add.
  bool addMessage(const std::string& token, const std::string& name, const std::string& text,
                  uint32_t at);

  // Clears messages up to the newest one the player had seen.
  void clearMessages(uint32_t upTo);

  void describePad(JsonObject out) const;
  void describeMessages(const std::string& token, JsonObject out) const;
  bool saved() const { return padFile_.ok() && messagesFile_.ok(); }

 private:
  struct Message {
    uint32_t id;
    uint32_t at;
    std::string token;
    std::string name;
    std::string text;
  };

  void trim();
  void saveMessages();

  Saved padFile_;
  Saved messagesFile_;
  uint32_t padVersion_ = 0;
  std::string padText_;
  std::string padBy_;
  uint32_t nextId_ = 1;  // never reused, even after a clear
  std::deque<Message> messages_;
};
