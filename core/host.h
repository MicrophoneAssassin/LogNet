#pragma once

#include <cstdint>
#include <optional>
#include <string>

enum class TxPower { Low, Medium, High };

// How the machine is doing, for the Task Manager. Leave out what can't be
// measured, so nobody is shown a made-up number.
struct BoardStatus {
  struct Space {  // in bytes; a total of 0 means unknown
    uint32_t used = 0;
    uint32_t total = 0;
  };
  std::string name;
  std::string lastRestart;  // why it last started, such as "Power on"
  Space ram, psram, storage;
  std::optional<int> chipCelsius;
};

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
  // Failed is for a value that is there but can't be read, so that nobody takes
  // it for missing and saves over it.
  enum class Load { Found, Missing, Failed };
  virtual Load load(const std::string& key, std::string& data) = 0;

  virtual void setLed(bool on) = 0;
  virtual void setTxPower(TxPower power) = 0;

  virtual BoardStatus status() = 0;

  // Changes whenever the web files do, so a page left open knows that it is out
  // of date. Empty if unknown.
  virtual std::string webVersion() { return ""; }

  virtual uint32_t random() = 0;
  virtual uint32_t nowMs() = 0;
  virtual void log(const std::string& text) = 0;
};
