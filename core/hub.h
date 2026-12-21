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
//   {"t":"hello","token":"...","name":"Casey"}
//        always first; send it again to change the name
//   {"t":"ping"}
//   {"t":"open","game":"tictactoe"}              show this room and follow it
//   {"t":"sit","seat":0}  {"t":"leave"}
//   {"t":"act","v":12,"move":4}                  v = version the player saw; an older
//        one will do while the choice of moves is still the same
//   {"t":"start","v":12}  {"t":"free","seat":1,"v":12}
//   {"t":"bot","seat":1}                         put a bot in an empty seat
//   {"t":"close","v":12}                         end the game and empty the table
//        these act on the open room, or on another one named by "game"
//   {"t":"pad","v":3,"text":"..."}               replace the scratchpad
//   {"t":"add","text":"..."}                     add to the checklist
//   {"t":"check","id":7,"done":true}             tick or untick an item
//   {"t":"remove","ids":[7,9]}                   remove these, if still ticked
//   {"t":"set","led":true,"tx":"low"}            either or both
//   {"t":"status"}                               ask how the board is doing
// Server to client, each a complete replacement for the last of its kind:
//   "hub"       games, who is connected, device settings, save status
//   "pad"       the scratchpad
//   "checklist" the checklist
//   "room"      the full view of the open room for this player
//   "status"    memory, storage and so on; only sent when asked for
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

  void hello(uint32_t id, Client& client, JsonObjectConst in);
  // These two return false if the message is not theirs or makes no sense.
  bool notesMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);
  bool roomMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);

  void send(uint32_t id, const JsonDocument& doc);
  void sendError(uint32_t id, const char* code);
  void sendHub(uint32_t id, const Client& client);
  void sendPad(uint32_t id);
  void sendChecklist(uint32_t id, const Client& client);
  void sendRoom(uint32_t id, const Client& client);
  void sendStatus(uint32_t id);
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
};
