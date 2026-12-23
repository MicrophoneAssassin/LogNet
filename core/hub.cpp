#include "hub.h"

#include <algorithm>
#include <cstring>

#include "text.h"

namespace {

// A full scratchpad of 4000 characters takes up to 3 bytes for each one.
constexpr size_t kMaxMessage = 16384;

bool validToken(const std::string& token) {
  if (token.size() < 16 || token.size() > 64) return false;
  for (char c : token) {
    bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              c == '-' || c == '_';
    if (!ok) return false;
  }
  return true;
}

const char* errorCode(Room::Result result) {
  switch (result) {
    case Room::Result::Ok: return "ok";
    case Room::Result::Taken: return "seat_taken";
    case Room::Result::AlreadySeated: return "already_seated";
    case Room::Result::NotSeated: return "not_seated";
    case Room::Result::Stale: return "stale";
    case Room::Result::NotPlaying: return "not_playing";
    case Room::Result::InProgress: return "in_progress";
    case Room::Result::Illegal: return "illegal";
  }
  return "illegal";
}

}  // namespace

Hub::Hub(Host& host) : host_(host), notes_(host), settings_(host), world_(host) {
  notes_.load();
  settings_.load();
  world_.load();
}

void Hub::addGame(std::unique_ptr<Game> game) {
  bool inBobtown = game->inBobtown();
  Room::Setup setup;
  Room::Prize prize;
  if (inBobtown) {
    setup = [this](const std::vector<Room::Who>& who, JsonObject out) {
      std::vector<Heroes::Seat> seats;
      for (const Room::Who& one : who) seats.push_back({one.token, one.name});
      world_.prepareDelve(seats, out);
    };
  } else {
    prize = [this](int people, JsonObject stake, JsonObject loot) { return world_.arcadeReward(people, stake, loot); };
  }
  rooms_.push_back(std::make_unique<Room>(std::move(game), host_, std::move(setup), std::move(prize)));
  rooms_.back()->load();
  if (inBobtown) dungeon_ = rooms_.back().get();
  settle(*rooms_.back());  // the power may have gone before it was paid
}

bool Hub::online(const std::string& token) const {
  for (const auto& entry : clients_) {
    if (entry.second.token == token) return true;
  }
  return false;
}

Room* Hub::findRoom(const char* id) const {
  for (const auto& room : rooms_) {
    if (strcmp(room->id(), id) == 0) return room.get();
  }
  return nullptr;
}

bool Hub::allSaved() const {
  bool saved = notes_.saved() && settings_.saved() && world_.saved();
  for (const auto& room : rooms_) saved = saved && room->saved();
  return saved;
}

void Hub::connected(uint32_t id, const std::string& address) {
  clients_[id] = Client();
  clients_[id].address = address;
}

void Hub::disconnected(uint32_t id) {
  auto it = clients_.find(id);
  if (it == clients_.end()) return;
  std::string token = it->second.token;
  clients_.erase(it);
  if (!token.empty() && !online(token)) announcePresence(token);
}

void Hub::message(uint32_t id, const std::string& text) {
  auto it = clients_.find(id);
  if (it == clients_.end()) return;
  Client& client = it->second;

  JsonDocument doc;
  if (text.size() > kMaxMessage || deserializeJson(doc, text) || !doc["t"].is<const char*>()) {
    return sendError(id, "bad_message");
  }
  JsonObjectConst in = doc.as<JsonObjectConst>();
  const char* type = in["t"];
  auto is = [type](const char* name) { return strcmp(type, name) == 0; };

  if (is("ping")) return host_.send(id, "{\"t\":\"pong\"}");
  if (is("hello")) return hello(id, client, in);
  if (client.token.empty()) return sendError(id, "need_hello");

  if (is("open")) {
    Room* room = findRoom(in["game"] | "");
    if (!room) return sendError(id, "no_such_game");
    client.room = room;
    return sendRoom(id, client);
  }
  if (is("status")) return sendStatus(id);
  if (is("follow")) return follow(id, client, in);
  if (is("do")) return actInWorld(id, client, in);
  if (is("trip")) return sendTrip(id);
  if (is("newtrip")) return newTrip(id, client, in);
  if (is("set")) {
    if (!settings_.change(in)) return sendError(id, "bad_message");
    return announceHub();
  }
  if (is("pad") || is("add") || is("check") || is("remove")) {
    bool wasSaved = allSaved();
    if (!notesMessage(id, client, type, in)) return sendError(id, "bad_message");
    if (allSaved() != wasSaved) announceHub();
    return;
  }
  if (!roomMessage(id, client, type, in)) sendError(id, "bad_message");
}

void Hub::tick() {
  for (auto& room : rooms_) {
    if (!room->tick()) continue;
    announceRoom(*room);
    announceHub();
    settle(*room);
  }
  // Only here if saving failed, so there's no hurry.
  if (host_.nowMs() - settledMs_ > 10000) settleAll();
  bool present = std::any_of(clients_.begin(), clients_.end(),
                             [](const auto& entry) { return !entry.second.page.empty(); });
  bool wasSaved = world_.saved();
  if (world_.tick(present)) announceWorld();
  if (world_.saved() != wasSaved) announceHub();
}

void Hub::hello(uint32_t id, Client& client, JsonObjectConst in) {
  std::string token = in["token"] | "";
  std::string name = cleanName(in["name"] | "");
  if (!validToken(token) || name.empty()) return sendError(id, "bad_hello");
  // One connection is one player. Switching would leave the old one "online".
  if (!client.token.empty() && client.token != token) return sendError(id, "bad_hello");

  bool news = !online(token);
  client.token = token;
  for (auto& entry : clients_) {
    Client& other = entry.second;
    if (other.token != token || other.name == name) continue;
    if (&other != &client || !other.name.empty()) news = true;
    other.name = name;
  }
  for (auto& room : rooms_) news |= room->rename(token, name);

  JsonDocument doc;
  doc["t"] = "welcome";
  doc["name"] = name;
  std::string web = host_.webVersion();
  if (!web.empty()) doc["web"] = web;
  send(id, doc);
  sendPad(id);
  sendChecklist(id, client);

  client.phoneMs = in["time"] | int64_t{0};
  client.helloAt = host_.nowMs();
  bool wasSaved = world_.saved();
  if (client.phoneMs > 0 && world_.phone(token, client.phoneMs)) announceWorld();
  news |= world_.saved() != wasSaved;

  if (news) {
    announcePresence(token);
  } else {
    sendHub(id, client);
  }
}

void Hub::follow(uint32_t id, Client& client, JsonObjectConst in) {
  std::string page = in["page"] | "";
  if (!page.empty() && page != "journal" && page != "shop" && page != "camp" && page != "dungeon") return sendError(id, "bad_message");
  client.page = page;
  client.before = in["before"] | 0u;
  client.past = in["past"] | 0;
  if (page.empty()) return;
  if (world_.unreadable()) {
    client.page.clear();
    return sendError(id, "unreadable");
  }
  if (!world_.started()) {
    bool wasSaved = world_.saved();
    world_.start();
    timePhones();
    if (world_.saved() != wasSaved) announceHub();
  }
  sendWorld(id);
  sendPage(id, client);
  JsonDocument away;
  if (world_.describeAway(in["since"], away.to<JsonObject>())) send(id, away);
}

// A new trip's clock knows no phones yet.
void Hub::timePhones() {
  for (const auto& entry : clients_) {
    const Client& other = entry.second;
    if (other.phoneMs <= 0) continue;
    world_.phone(other.token, other.phoneMs + static_cast<uint32_t>(host_.nowMs() - other.helloAt));
  }
}

void Hub::settleAll() {
  settledMs_ = host_.nowMs();
  for (auto& room : rooms_) {
    if (room->owed().size()) settle(*room);
  }
}

void Hub::settle(Room& room) {
  if (world_.unreadable()) return;  // what is owed may be for that trip
  JsonVariantConst stake = room.stake();
  if (!stake.isNull() && stake["trip"] != world_.trip()) {
    room.stop();
    announceRoom(room);
    announceHub();
  }
  if (!room.owed().size()) return;
  bool wasSaved = allSaved();
  bool paid = false;
  // A table that isn't saved would play its last step again after a power cut,
  // and owe the same thing a second time, so it is saved before anything is paid.
  int tokens = 0;
  while (room.keep() && room.owed().size() && world_.pay(room.owed()[0])) {
    // Left over from an earlier trip, it is dropped rather than paid.
    if (room.owed()[0]["stake"]["trip"] == world_.trip()) tokens += room.owed()[0]["loot"]["tokens"] | 0;
    room.forget();
    paid = true;
  }
  if (tokens) {
    JsonDocument news;
    news["t"] = "news";
    news["text"] = "You won " + std::to_string(tokens) + (tokens == 1 ? " token" : " tokens") + " for Bobtown.";
    everyone([&](uint32_t id, const Client& client) {
      if (room.seatOf(client.token) != kSpectator) send(id, news);
    });
  }
  if (paid) announceWorld();
  if (allSaved() != wasSaved) announceHub();
}

void Hub::sendTrip(uint32_t id) {
  JsonDocument doc;
  world_.describeTrip(doc.to<JsonObject>());
  send(id, doc);
}

void Hub::newTrip(uint32_t id, const Client& client, JsonObjectConst in) {
  uint32_t before = world_.trip();
  bool wasSaved = world_.saved();
  const char* refused = world_.newTrip(client.name, in);
  if (refused) sendError(id, refused);
  if (world_.trip() != before) {
    timePhones();
    for (auto& room : rooms_) settle(*room);
    announceWorld(client.token);
  }
  if (world_.saved() != wasSaved) announceHub();
  sendTrip(id);
}

void Hub::actInWorld(uint32_t id, const Client& client, JsonObjectConst in) {
  if (client.page.empty()) return sendError(id, "bad_message");
  bool wasSaved = world_.saved();
  JsonDocument reply;
  if (const char* refused = world_.act({client.token, client.name}, in, reply.to<JsonObject>())) {
    // Send the current state too, so a phone that was behind catches up.
    sendError(id, refused);
    sendWorld(id);
    return sendPage(id, client);
  }
  if (reply.size()) send(id, reply);
  announceWorld(client.token);
  if (world_.saved() != wasSaved) announceHub();
}

bool Hub::notesMessage(uint32_t id, const Client& client, const char* type,
                       JsonObjectConst in) {
  if (strcmp(type, "pad") == 0) {
    if (!in["v"].is<uint32_t>() || !in["text"].is<const char*>()) return false;
    if (notes_.writePad(in["v"], in["text"].as<const char*>(), client.name)) {
      everyone([this](uint32_t to, const Client&) { sendPad(to); });
    } else {
      sendError(id, "stale");
      sendPad(id);
    }
    return true;
  }
  if (strcmp(type, "add") == 0) {
    Notes::Added added = notes_.addItem(client.token, client.name, in["text"] | "");
    if (added == Notes::Added::Empty) return false;
    if (added == Notes::Added::Full) {
      sendError(id, "list_full");
      sendChecklist(id, client);
      return true;
    }
  } else if (strcmp(type, "check") == 0) {
    if (!in["id"].is<uint32_t>() || !in["done"].is<bool>()) return false;
    notes_.checkItem(in["id"], in["done"], client.name);
  } else {
    if (!in["ids"].is<JsonArrayConst>()) return false;
    bool removed = false;
    for (JsonVariantConst item : in["ids"].as<JsonArrayConst>()) {
      removed |= notes_.removeDone(item | 0u);
    }
    if (removed) notes_.saveChecklist();
  }
  everyone([this](uint32_t to, const Client& other) { sendChecklist(to, other); });
  return true;
}

bool Hub::roomMessage(uint32_t id, const Client& client, const char* type, JsonObjectConst in) {
  auto is = [type](const char* name) { return strcmp(type, name) == 0; };
  if (!is("sit") && !is("leave") && !is("free") && !is("act") && !is("start") &&
      !is("bot") && !is("close")) {
    return false;
  }

  bool named = !in["game"].isNull();
  Room* room = named ? findRoom(in["game"] | "") : client.room;
  if (!room) {
    sendError(id, named ? "no_such_game" : "no_room");
    return true;
  }

  if (room == dungeon_ && world_.unreadable()) {
    sendError(id, "unreadable");
    return true;
  }

  // Versions start at 1 once anything has happened, so a missing "v" is stale.
  uint32_t version = in["v"] | 0u;
  int seat = in["seat"] | -1;
  Room::Result result;
  if (is("sit")) {
    result = room->sit(seat, client.token, client.name);
  } else if (is("bot")) {
    result = room->addBot(seat, client.token);
  } else if (is("leave")) {
    result = room->leave(client.token);
  } else if (is("free")) {
    result = room->freeSeat(seat, version);
  } else if (is("close")) {
    result = room->close(version);
  } else if (is("act")) {
    result = room->act(client.token, version, in["move"]);
  } else {
    result = room->start(client.token, version);
  }

  if (result == Room::Result::Ok) {
    announceRoom(*room);
    settle(*room);
    if (room == dungeon_) {
      // The page says which hero is in which seat.
      everyone([this](uint32_t to, const Client& other) {
        if (other.page == "dungeon") sendPage(to, other);
      });
    }
    announceHub();
  } else {
    // Send the current state too, so a client that was behind catches up.
    sendError(id, errorCode(result));
    sendRoom(id, client);
    sendHub(id, client);
  }
  return true;
}

void Hub::send(uint32_t id, const JsonDocument& doc) {
  std::string out;
  serializeJson(doc, out);
  host_.send(id, out);
}

void Hub::sendError(uint32_t id, const char* code) {
  host_.send(id, std::string("{\"t\":\"error\",\"code\":\"") + code + "\"}");
}

void Hub::sendHub(uint32_t id, const Client& client) {
  JsonDocument doc;
  doc["t"] = "hub";
  JsonArray games = doc["games"].to<JsonArray>();
  for (const auto& room : rooms_) {
    room->summarize(
        client.token, [this](const std::string& token) { return online(token); },
        games.add<JsonObject>());
  }
  // One entry per player, however many connections they have. The newest
  // connection has the current address.
  std::map<std::string, const Client*> players;
  for (const auto& entry : clients_) {
    if (!entry.second.token.empty()) players[entry.second.token] = &entry.second;
  }
  JsonArray people = doc["people"].to<JsonArray>();
  for (const auto& player : players) {
    JsonObject person = people.add<JsonObject>();
    person["name"] = player.second->name;
    person["address"] = player.second->address;
    person["you"] = player.first == client.token;
  }
  settings_.describe(doc["settings"].to<JsonObject>());
  doc["saved"] = allSaved();
  send(id, doc);
}

void Hub::sendPad(uint32_t id) {
  JsonDocument doc;
  notes_.describePad(doc.to<JsonObject>());
  send(id, doc);
}

void Hub::sendChecklist(uint32_t id, const Client& client) {
  JsonDocument doc;
  notes_.describeChecklist(client.token, doc.to<JsonObject>());
  send(id, doc);
}

void Hub::sendRoom(uint32_t id, const Client& client) {
  if (!client.room) return;
  JsonDocument doc;
  client.room->describe(
      client.token, [this](const std::string& token) { return online(token); },
      doc.to<JsonObject>());
  send(id, doc);
}

void Hub::sendStatus(uint32_t id) {
  BoardStatus status = host_.status();
  JsonDocument doc;
  doc["t"] = "status";
  doc["board"] = status.name;
  doc["uptime"] = host_.nowMs() / 1000;
  if (!status.lastRestart.empty()) doc["lastRestart"] = status.lastRestart;
  auto space = [&doc](const char* key, const BoardStatus::Space& value) {
    if (value.total == 0) return;
    doc[key]["used"] = value.used;
    doc[key]["total"] = value.total;
  };
  space("ram", status.ram);
  space("psram", status.psram);
  space("storage", status.storage);
  if (status.chipCelsius) doc["chipCelsius"] = *status.chipCelsius;
  send(id, doc);
}

void Hub::sendWorld(uint32_t id) {
  JsonDocument doc;
  world_.describe(doc.to<JsonObject>());
  send(id, doc);
}

void Hub::sendPage(uint32_t id, const Client& client) {
  JsonDocument doc;
  if (client.page == "shop") world_.describeShop(client.token, doc.to<JsonObject>());
  if (client.page == "camp") world_.describeCamp(client.token, doc.to<JsonObject>());
  if (client.page == "dungeon") world_.describeDungeon(client.token, dungeon_ ? dungeon_->tokens() : std::vector<std::string>(), doc.to<JsonObject>());
  if (client.page == "journal") world_.describeJournal(client.before, client.past, doc.to<JsonObject>());
  if (!doc.isNull()) send(id, doc);
}

template <typename Send>
void Hub::everyone(Send send) {
  for (const auto& entry : clients_) {
    if (!entry.second.token.empty()) send(entry.first, entry.second);
  }
}

void Hub::announceHub() {
  everyone([this](uint32_t id, const Client& client) { sendHub(id, client); });
}

void Hub::announceRoom(const Room& room) {
  everyone([&](uint32_t id, const Client& client) {
    if (client.room == &room) sendRoom(id, client);
  });
}

void Hub::announceWorld(const std::string& actor) {
  std::vector<std::string> news = world_.takeNews();
  everyone([&](uint32_t id, const Client& client) {
    if (client.page.empty()) return;
    for (const std::string& line : news) {
      if (client.token == actor) break;
      JsonDocument doc;
      doc["t"] = "news";
      doc["text"] = line;
      send(id, doc);
    }
    sendWorld(id);
    sendPage(id, client);
  });
}

void Hub::announcePresence(const std::string& token) {
  for (auto& room : rooms_) {
    if (room->seatOf(token) != kSpectator) announceRoom(*room);
  }
  announceHub();
}
