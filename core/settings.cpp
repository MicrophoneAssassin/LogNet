#include "settings.h"

#include <cstring>

namespace {

constexpr const char* kTxNames[] = {"low", "medium", "high"};

const char* txName(TxPower tx) { return kTxNames[static_cast<int>(tx)]; }

bool parseTx(JsonVariantConst in, TxPower& tx) {
  const char* name = in | "";
  for (int i = 0; i < 3; i++) {
    if (strcmp(name, kTxNames[i]) == 0) {
      tx = static_cast<TxPower>(i);
      return true;
    }
  }
  return false;
}

}  // namespace

Settings::Settings(Host& host) : host_(host), file_(host, "settings") {}

void Settings::load() {
  file_.read([this](JsonObjectConst in) { return parseTx(in["tx"], tx_); });
  host_.setLed(led_);
  host_.setTxPower(tx_);
}

bool Settings::change(JsonObjectConst in) {
  bool led = led_;
  TxPower tx = tx_;
  if (!in["led"].isNull()) {
    if (!in["led"].is<bool>()) return false;
    led = in["led"];
  }
  if (!in["tx"].isNull() && !parseTx(in["tx"], tx)) return false;

  if (led != led_) {
    led_ = led;
    host_.setLed(led_);
  }
  if (tx != tx_) {
    tx_ = tx;
    host_.setTxPower(tx_);
    JsonDocument doc;
    doc["tx"] = txName(tx_);
    file_.write(doc);
  }
  return true;
}

void Settings::describe(JsonObject out) const {
  out["led"] = led_;
  out["tx"] = txName(tx_);
}
