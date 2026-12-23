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
#include "world/world.h"

// Entry point of the core. A shell reports connections and messages here, all
// from one thread, and delivers what Host::send is given.
//
// Client to server:
//   {"t":"hello","token":"...","name":"Casey","time":1766400000000}
//        always first; send it again to change the name. "time" is the phone's
//        own clock, which tells Bobtown how long the power was off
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
//   {"t":"follow","page":"shop"}                 show a page of Bobtown and follow
//        it; "" stops. "since":{"trip":..,"minute":..} is what this phone saw
//        last, "before":120 asks the journal for older entries, and "past":1 for
//        an earlier trip's
//   {"t":"do","do":"cast",...}                   act in Bobtown; see act() in
//        world/shop.cpp, world/camp.cpp and world/heroes.cpp, and world/prizes.h
//        and world/visitors.h
//   {"t":"trip"}                                 ask what a new trip can keep
//   {"t":"newtrip","trip":..,"trophy":0,"date":"2026-12-23"}
//   {"t":"newtrip","aside":true}                 only for a trip that can't be read
// Server to client, each a complete replacement for the last of its kind:
//   "hub"       games, who is connected, device settings, save status
//   "pad"       the scratchpad
//   "checklist" the checklist
//   "room"      the full view of the open room for this player
//   "status"    memory, storage and so on; only sent when asked for
//   "world"     Bobtown's time and weather, for phones on any of its pages
//   "shop"      the whole tackle shop, for phones on that page
//   "journal"   one page of its journal, for phones on that page
//   "camp"      the whole camp, for phones on that page
//   "dungeon"   everyone's heroes and what they can bring, for phones on that page
//   "trip"      the trip and its trophies; only sent when asked for
//   "cast", "catch"   for one player: the line is out, and how it ended
//   "news"      one line to show for a moment, such as a new record
//   "away"      what happened since "since", if that was a while ago
// and "welcome", "error" (code), "pong". "welcome" has the version of the web files
// as "web", and a page that sees it change reloads itself.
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
    std::string page;  // of Bobtown, or empty
    uint32_t before = 0;  // where its page of the journal ends; 0 is the newest
    int past = 0;  // 1 + the earlier trip its journal shows, or 0
    int64_t phoneMs = 0;  // its clock at the last hello, or 0 if it didn't say
    uint32_t helloAt = 0;
  };

  bool online(const std::string& token) const;
  Room* findRoom(const char* id) const;
  bool allSaved() const;

  void hello(uint32_t id, Client& client, JsonObjectConst in);
  // These two return false if the message is not theirs or makes no sense.
  bool notesMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);
  void follow(uint32_t id, Client& client, JsonObjectConst in);
  void actInWorld(uint32_t id, const Client& client, JsonObjectConst in);
  void newTrip(uint32_t id, const Client& client, JsonObjectConst in);
  void sendTrip(uint32_t id);
  void timePhones();
  // Pays what a table has earned, and ends a delve whose trip is over.
  void settle(Room& room);
  void settleAll();  // the tables that still owe something
  bool roomMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in);

  void send(uint32_t id, const JsonDocument& doc);
  void sendError(uint32_t id, const char* code);
  void sendHub(uint32_t id, const Client& client);
  void sendPad(uint32_t id);
  void sendChecklist(uint32_t id, const Client& client);
  void sendRoom(uint32_t id, const Client& client);
  void sendStatus(uint32_t id);
  void sendWorld(uint32_t id);
  void sendPage(uint32_t id, const Client& client);
  // Calls send(id, client) for everyone who has said hello.
  template <typename Send>
  void everyone(Send send);
  void announceHub();
  void announceRoom(const Room& room);
  // News doesn't go to `actor`, who can see what they did.
  void announceWorld(const std::string& actor = "");
  void announcePresence(const std::string& token);

  Host& host_;
  std::map<uint32_t, Client> clients_;
  std::vector<std::unique_ptr<Room>> rooms_;
  Notes notes_;
  Settings settings_;
  World world_;
  Room* dungeon_ = nullptr;
  uint32_t settledMs_ = 0;  // when rewards that could not be saved were last tried
};
