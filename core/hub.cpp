#include "hub.h"

#include <cstring>

namespace {

constexpr size_t kMaxMessage = 2048;
constexpr size_t kMaxNameChars = 16;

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
    case Room::Result::Illegal: return "illegal";
  }
  return "illegal";
}

}  // namespace

std::string cleanName(const std::string& raw) {
  std::string out;
  size_t chars = 0;
  for (char c : raw) {
    unsigned char byte = static_cast<unsigned char>(c);
    if (byte < 0x20 || byte == 0x7f) continue;
    if (out.empty() && c == ' ') continue;
    bool startsChar = (byte & 0xc0) != 0x80;
    if (startsChar && ++chars > kMaxNameChars) break;
    out += c;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

Hub::Hub(Host& host) : host_(host) {}

void Hub::addGame(std::unique_ptr<Game> game) {
  rooms_.push_back(std::make_unique<Room>(std::move(game), host_));
  rooms_.back()->load();
}

bool Hub::online(const std::string& token) const {
  for (const auto& entry : clients_) {
    if (entry.second.token == token) return true;
  }
  return false;
}

void Hub::connected(uint32_t id) { clients_[id] = Client(); }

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
    const char* game = in["game"] | "";
    for (auto& room : rooms_) {
      if (strcmp(room->id(), game) == 0) {
        client.room = room.get();
        return sendRoom(id, client);
      }
    }
    return sendError(id, "no_such_game");
  }

  if (!client.room) return sendError(id, "no_room");
  Room& room = *client.room;
  // Versions start at 1 once anything has happened, so a missing "v" is stale.
  uint32_t version = in["v"] | 0u;
  int seat = in["seat"] | -1;

  Room::Result result;
  if (is("sit")) {
    result = room.sit(seat, client.token, client.name);
  } else if (is("leave")) {
    result = room.leave(client.token);
  } else if (is("free")) {
    result = room.freeSeat(seat, version);
  } else if (is("act")) {
    result = room.act(client.token, version, in["move"]);
  } else if (is("again")) {
    result = room.playAgain(client.token, version);
  } else {
    return sendError(id, "bad_message");
  }

  if (result == Room::Result::Ok) {
    broadcast(room);
  } else {
    // Send the current view too, so a client that was behind catches up.
    sendError(id, errorCode(result));
    sendRoom(id, client);
  }
}

void Hub::hello(uint32_t id, Client& client, JsonObjectConst in) {
  std::string token = in["token"] | "";
  std::string name = cleanName(in["name"] | "");
  if (!validToken(token) || name.empty()) return sendError(id, "bad_hello");
  // One connection is one player. Switching would leave the old one "online".
  if (!client.token.empty() && client.token != token) return sendError(id, "bad_hello");

  bool wasOnline = online(token);
  client.token = token;
  client.name = name;

  JsonDocument doc;
  doc["t"] = "welcome";
  doc["name"] = name;
  std::string out;
  serializeJson(doc, out);
  host_.send(id, out);

  bool renamed = false;
  for (auto& room : rooms_) renamed |= room->rename(token, name);
  if (renamed || !wasOnline) announcePresence(token);
}

void Hub::sendRoom(uint32_t id, const Client& client) {
  if (!client.room) return;
  JsonDocument doc;
  client.room->describe(
      client.token, [this](const std::string& token) { return online(token); },
      doc.to<JsonObject>());
  std::string out;
  serializeJson(doc, out);
  host_.send(id, out);
}

void Hub::broadcast(const Room& room) {
  for (const auto& entry : clients_) {
    if (entry.second.room == &room) sendRoom(entry.first, entry.second);
  }
}

void Hub::announcePresence(const std::string& token) {
  for (auto& room : rooms_) {
    if (room->seatOf(token) != kSpectator) broadcast(*room);
  }
}

void Hub::sendError(uint32_t id, const char* code) {
  host_.send(id, std::string("{\"t\":\"error\",\"code\":\"") + code + "\"}");
}
