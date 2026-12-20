#include "room.h"

namespace {
constexpr int kSaveFormat = 1;
uint32_t hostRandom(void* host) { return static_cast<Host*>(host)->random(); }
bool validSeat(int seat) { return seat == 0 || seat == 1; }
}  // namespace

Room::Room(std::unique_ptr<Game> game, Host& host)
    : game_(std::move(game)), host_(host) {}

GameContext Room::context() { return {hostRandom, &host_, host_.nowMs()}; }

int Room::seatOf(const std::string& token) const {
  if (token.empty()) return kSpectator;
  for (int i = 0; i < 2; i++) {
    if (seats_[i].token == token) return i;
  }
  return kSpectator;
}

const char* Room::state() const {
  if (!started_) return "waiting";
  if (game_->over()) return "over";
  return full() ? "playing" : "paused";
}

void Room::startGame() {
  GameContext ctx = context();
  lastStarter_ = lastStarter_ < 0 ? static_cast<int>(ctx.next() & 1) : 1 - lastStarter_;
  game_->start(lastStarter_, ctx);
  started_ = true;
}

Room::Result Room::sit(int seat, const std::string& token, const std::string& name) {
  if (!validSeat(seat)) return Result::Illegal;
  int current = seatOf(token);
  if (current == seat) return Result::Ok;
  if (current != kSpectator) return Result::AlreadySeated;
  if (seats_[seat].taken()) return Result::Taken;
  seats_[seat] = {token, name};
  if (full() && (!started_ || game_->over())) startGame();
  commit();
  return Result::Ok;
}

void Room::clearSeat(int seat) {
  seats_[seat] = Seat();
  if (!seats_[0].taken() && !seats_[1].taken()) started_ = false;
  commit();
}

Room::Result Room::leave(const std::string& token) {
  int seat = seatOf(token);
  if (seat == kSpectator) return Result::NotSeated;
  clearSeat(seat);
  return Result::Ok;
}

Room::Result Room::freeSeat(int seat, uint32_t version) {
  if (!validSeat(seat)) return Result::Illegal;
  if (version != version_) return Result::Stale;
  if (!seats_[seat].taken()) return Result::NotSeated;
  clearSeat(seat);
  return Result::Ok;
}

Room::Result Room::act(const std::string& token, uint32_t version, JsonVariantConst move) {
  int seat = seatOf(token);
  if (seat == kSpectator) return Result::NotSeated;
  if (version != version_) return Result::Stale;
  if (!playing()) return Result::NotPlaying;
  GameContext ctx = context();
  if (!game_->apply(seat, move, ctx)) return Result::Illegal;
  commit();
  return Result::Ok;
}

Room::Result Room::playAgain(const std::string& token, uint32_t version) {
  if (seatOf(token) == kSpectator) return Result::NotSeated;
  if (version != version_) return Result::Stale;
  if (!started_ || !full() || !game_->over()) return Result::NotPlaying;
  startGame();
  commit();
  return Result::Ok;
}

bool Room::rename(const std::string& token, const std::string& name) {
  int seat = seatOf(token);
  if (seat == kSpectator || seats_[seat].name == name) return false;
  seats_[seat].name = name;
  commit();
  return true;
}

void Room::describe(const std::string& token, const IsOnline& online, JsonObject out) const {
  int you = seatOf(token);
  out["t"] = "room";
  out["game"] = game_->id();
  out["title"] = game_->title();
  out["v"] = version_;
  out["state"] = state();
  if (you == kSpectator) {
    out["you"] = nullptr;
  } else {
    out["you"] = you;
  }
  // Tokens identify a player, so they must never appear here.
  JsonArray seats = out["seats"].to<JsonArray>();
  for (const Seat& seat : seats_) {
    if (seat.taken()) {
      JsonObject info = seats.add<JsonObject>();
      info["name"] = seat.name;
      info["online"] = online(seat.token);
    } else {
      seats.add(nullptr);
    }
  }
  JsonArray legal = out["legal"].to<JsonArray>();
  if (playing() && you != kSpectator) game_->legalMoves(you, legal);
  if (started_) {
    game_->view(you, out["view"].to<JsonObject>());
  } else {
    out["view"] = nullptr;
  }
}

void Room::commit() {
  version_++;
  JsonDocument doc;
  doc["format"] = kSaveFormat;
  doc["version"] = version_;
  doc["started"] = started_;
  doc["lastStarter"] = lastStarter_;
  JsonArray seats = doc["seats"].to<JsonArray>();
  for (const Seat& seat : seats_) {
    JsonObject info = seats.add<JsonObject>();
    info["token"] = seat.token;
    info["name"] = seat.name;
  }
  if (started_) game_->save(doc["state"].to<JsonObject>());

  std::string data;
  serializeJson(doc, data);
  if (!host_.save(storageKey(), data)) {
    host_.log("could not save " + storageKey());
  }
}

void Room::load() {
  std::string data;
  if (!host_.load(storageKey(), data)) return;
  if (!restore(data)) host_.log("ignored an unreadable save: " + storageKey());
}

bool Room::restore(const std::string& data) {
  JsonDocument doc;
  if (deserializeJson(doc, data)) return false;
  if (doc["format"] != kSaveFormat || !doc["version"].is<uint32_t>() ||
      !doc["started"].is<bool>() || !doc["lastStarter"].is<int>()) {
    return false;
  }
  int lastStarter = doc["lastStarter"];
  if (lastStarter < -1 || lastStarter > 1) return false;
  bool started = doc["started"];
  if (started && !game_->restore(doc["state"])) return false;

  for (int i = 0; i < 2; i++) {
    seats_[i].token = doc["seats"][i]["token"] | "";
    seats_[i].name = doc["seats"][i]["name"] | "";
  }
  version_ = doc["version"];
  started_ = started;
  lastStarter_ = lastStarter;
  return true;
}
