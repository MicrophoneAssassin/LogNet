#pragma once

#include <ArduinoJson.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "host.h"
#include "notes.h"
#include "room.h"
#include "settings.h"

// Entry point of the core. A shell reports connections and messages here, all
// from one thread, and delivers what Host::send is given.
//
// Client to server:
//   {"t":"hello","token":"...","name":"Casey","time":1790000000}
//        always first; send it again to change the name
//   {"t":"ping"}
//   {"t":"open","game":"tictactoe"}              show this room and follow it
//   {"t":"sit","seat":0}  {"t":"leave"}
//   {"t":"act","v":12,"move":4}                  v = version the player saw
//   {"t":"start","v":12}  {"t":"free","seat":1,"v":12}
//   {"t":"bot","seat":1}                         put a bot in an empty seat
//        these act on the open room, or on another one named by "game"
//   {"t":"pad","v":3,"text":"..."}               replace the scratchpad
//   {"t":"say","text":"..."}                     add a message
//   {"t":"clear","upto":41}                      remove messages up to this id
//   {"t":"set","led":true,"tx":"low"}            either or both
// Server to client, each a complete replacement for the last of its kind:
//   "hub"       games, who is connected, device settings, save status
//   "pad"       the scratchpad
//   "messages"  the message list
//   "room"      the full view of the open room for this player
// and "welcome", "error" (code), "pong".
class Hub {
 public:
  explicit Hub(Host& host);

  void addGame(std::unique_ptr<Game> game);  // restores its saved room

  // `address` is shown to players, who need it for RetroArch netplay.
  void connected(uint32_t client, const std::string& address = "");
  void disconnected(uint32_t client);
  void message(uint32_t client, const std::string& text);
  void tick();  // call several times a second; bots move here

 private:
  struct Client {
    std::string address;
    std::string token;  // empty until hello
    std::string name;
    Room* room = nullptr;
  };

  bool online(const std::string& token) const;
  Room* findRoom(const char* id) const;
  bool allSaved() const;
  void setClock(uint32_t unixSeconds);
  uint32_t now();  // Unix seconds, or 0 if no phone has told us yet

  void hello(uint32_t id, Client& client, JsonObjectConst in);
  // These two return false if the message is not theirs or makes no sense.
  bool notesMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);
  bool roomMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);

  void send(uint32_t id, const JsonDocument& doc);
  void sendError(uint32_t id, const char* code);
  void sendHub(uint32_t id, const Client& client);
  void sendPad(uint32_t id);
  void sendMessages(uint32_t id, const Client& client);
  void sendRoom(uint32_t id, const Client& client);
  // Calls send(id, client) for everyone who has said hello.
  template <typename Send>
  void everyone(Send send);
  void announceHub();
  void announceRoom(const Room& room);
  void announcePresence(const std::string& token);

  Host& host_;
  std::map<uint32_t, Client> clients_;
  std::vector<std::unique_ptr<Room>> rooms_;
  Notes notes_;
  Settings settings_;
  uint32_t clock_ = 0;
  uint32_t clockMs_ = 0;  // nowMs() when clock_ was right
};
