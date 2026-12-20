#pragma once

#include <ArduinoJson.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "host.h"
#include "room.h"

// Entry point of the core. A shell reports connections and messages here, all
// from one thread, and delivers what Host::send is given.
//
// Client to server:
//   {"t":"hello","token":"...","name":"Casey"}   always first
//   {"t":"open","game":"tictactoe"}              show this room and follow it
//   {"t":"sit","seat":0}  {"t":"leave"}
//   {"t":"act","v":12,"move":4}                  v = version the player saw
//   {"t":"again","v":12}  {"t":"free","seat":1,"v":12}
//   {"t":"ping"}
// Server to client: "welcome", "room" (the full view for this player),
// "error" (code), "pong".
class Hub {
 public:
  explicit Hub(Host& host);

  void addGame(std::unique_ptr<Game> game);  // restores its saved room

  void connected(uint32_t client);
  void disconnected(uint32_t client);
  void message(uint32_t client, const std::string& text);

 private:
  struct Client {
    std::string token;  // empty until hello
    std::string name;
    Room* room = nullptr;
  };

  bool online(const std::string& token) const;
  void hello(uint32_t id, Client& client, JsonObjectConst in);
  void sendRoom(uint32_t id, const Client& client);
  void broadcast(const Room& room);
  void announcePresence(const std::string& token);
  void sendError(uint32_t id, const char* code);

  Host& host_;
  std::map<uint32_t, Client> clients_;
  std::vector<std::unique_ptr<Room>> rooms_;
};

// Trims, drops control characters and limits the length to 16 characters
// without splitting a UTF-8 sequence. May return an empty string.
std::string cleanName(const std::string& raw);
