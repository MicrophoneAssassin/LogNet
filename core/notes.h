#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <vector>

#include "host.h"
#include "saved.h"

// A shared scratchpad that anyone can edit, and a shared checklist. Both are
// capped in size and saved after every change.
class Notes {
 public:
  static constexpr size_t kMaxPadChars = 4000;
  static constexpr size_t kMaxItemChars = 80;
  static constexpr size_t kMaxItems = 50;

  explicit Notes(Host& host);

  void load();

  // Returns false if the pad changed since `version`, so nobody's writing is
  // overwritten unseen.
  bool writePad(uint32_t version, const std::string& text, const std::string& name);

  enum class Added { Ok, Empty, Full };
  Added addItem(const std::string& token, const std::string& name, const std::string& text);

  // Ticking something twice keeps the first name. An item that is already gone
  // is ignored.
  void checkItem(uint32_t id, bool done, const std::string& name);

  // Removes an item if it is still ticked, so one that someone has just
  // unticked stays. Returns whether it went.
  bool removeDone(uint32_t id);

  // Call after removing items.
  void saveChecklist();

  void describePad(JsonObject out) const;
  void describeChecklist(const std::string& token, JsonObject out) const;
  bool saved() const { return padFile_.ok() && checklistFile_.ok(); }

 private:
  struct Item {
    uint32_t id;
    std::string token;  // who added it
    std::string name;
    std::string text;
    bool done;
    std::string doneBy;
  };

  Saved padFile_;
  Saved checklistFile_;
  uint32_t padVersion_ = 0;
  std::string padText_;
  std::string padBy_;
  uint32_t nextId_ = 1;  // never reused, even after a removal
  std::vector<Item> items_;
};
