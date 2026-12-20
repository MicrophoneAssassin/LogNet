#pragma once

#include <ArduinoJson.h>

#include "host.h"
#include "saved.h"

// Settings of the device itself, shared by everyone. Night Mode and names
// belong to each phone and are kept there.
class Settings {
 public:
  explicit Settings(Host& host);

  void load();  // also applies them to the hardware

  // Takes any of {"led":true,"tx":"low|medium|high"}. Returns false and
  // changes nothing if a value is not valid.
  bool change(JsonObjectConst in);
  void describe(JsonObject out) const;
  bool saved() const { return file_.ok(); }

 private:
  Host& host_;
  Saved file_;
  bool led_ = false;  // not saved: the LED is always off after a restart
  TxPower tx_ = TxPower::High;
};
