#pragma once

#include <cstdint>
#include <string>

enum class TxPower { Low, Medium, High };

// Everything the core needs from the machine it runs on. The simulator, the
// firmware and the tests each provide one. Nothing in core/ may include
// Arduino headers.
class Host {
 public:
  virtual ~Host() = default;

  virtual void send(uint32_t client, const std::string& message) = 0;

  // Must replace the old value completely or not at all, because the power can
  // go at any moment.
  virtual bool save(const std::string& key, const std::string& data) = 0;
  virtual bool load(const std::string& key, std::string& data) = 0;

  virtual void setLed(bool on) = 0;
  virtual void setTxPower(TxPower power) = 0;

  virtual uint32_t random() = 0;
  virtual uint32_t nowMs() = 0;
  virtual void log(const std::string& text) = 0;
};
