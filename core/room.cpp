#include "room.h"

#include <algorithm>

namespace {
uint32_t hostRandom(void* host) { return static_cast<Host*>(host)->random(); }
constexpr const char* kBotNames[kMaxSeats] = {"Chip", "Pixel", "Turbo", "Dot"};
}  // namespace

Room::Room(std::unique_ptr<Game> game, Host& host, Setup setup, Prize prize)
    : game_(std::move(game)), setup_(std::move(setup)), prize_(std::move(prize)), host_(host), file_(host, std::string("room_") + game_->id()), seats_(game_->maxPlayers()) {}

GameContext Room::context() { return {hostRandom, &host_, host_.nowMs()}; }

int Room::seatOf(const std::string& token) const {
  if (token.empty()) return kSpectator;
  for (size_t i = 0; i < seats_.size(); i++) {
    if (seats_[i].token == token) return static_cast<int>(i);
  }
  return kSpectator;
}

std::vector<std::string> Room::tokens() const {
  std::vector<std::string> tokens;
  for (const Seat& seat : seats_) tokens.push_back(seat.token);
  return tokens;
}

int Room::takenSeats() const {
  return static_cast<int>(
      std::count_if(seats_.begin(), seats_.end(), [](const Seat& seat) { return seat.taken(); }));
}

bool Room::playing() const {
  return inProgress() && std::all_of(seats_.begin(), seats_.begin() + players_,
                                     [](const Seat& seat) { return seat.taken(); });
}

const char* Room::state() const {
  if (!started_) return "waiting";
  if (game_->over()) return "over";
  return playing() ? "playing" : "paused";
}

void Room::startGame() {
  // Close any gaps, because a game numbers its players from 0.
  std::stable_partition(seats_.begin(), seats_.end(), [](const Seat& seat) { return seat.taken(); });
  players_ = takenSeats();
  GameContext ctx = context();
  lastStarter_ = static_cast<int>(lastStarter_ < 0 ? ctx.next() % players_
                                                   : (lastStarter_ + 1) % players_);
  collected_ = false;
  if (setup_) {
    std::vector<Who> who;
    for (int i = 0; i < players_; i++) who.push_back({seats_[i].token, seats_[i].name});
    JsonDocument doc;
    setup_(who, doc.to<JsonObject>());
    stake_.set(doc["stake"]);
    if (!doc["cost"].isNull()) owe(stake_, doc["cost"]);
    game_->prepare(doc.as<JsonObjectConst>());
  }
  game_->start(players_, lastStarter_, ctx);
  started_ = true;
}

Room::Result Room::sit(int seat, const std::string& token, const std::string& name) {
  if (!validSeat(seat)) return Result::Illegal;
  int current = seatOf(token);
  if (current == seat) return Result::Ok;
  if (current != kSpectator) return Result::AlreadySeated;
  return fill(seat, {token, name});
}

Room::Result Room::addBot(int seat, const std::string& token) {
  if (!validSeat(seat) || !game_->bot()) return Result::Illegal;
  if (seatOf(token) == kSpectator) return Result::NotSeated;
  return fill(seat, {"", botName(), true});
}

Room::Result Room::fill(int seat, const Seat& who) {
  if (seats_[seat].taken()) return Result::Taken;
  if (inProgress() && seat >= players_) return Result::InProgress;
  seats_[seat] = who;
  if (inProgress()) {
    GameContext ctx = context();
    game_->takeOver(seat, who.bot, ctx);
  } else if (game_->startsWhenFull() && takenSeats() == static_cast<int>(seats_.size())) startGame();
  commit();
  return Result::Ok;
}

// The first name nobody at the table has. There are as many as seats.
std::string Room::botName() const {
  for (const char* name : kBotNames) {
    if (std::none_of(seats_.begin(), seats_.end(),
                     [name](const Seat& seat) { return seat.name == name; })) {
      return name;
    }
  }
  return kBotNames[0];
}

void Room::owe(JsonVariantConst stake, JsonVariantConst loot) {
  JsonObject reward = owed_.add<JsonObject>();
  // Two rewards never share a version, even from a source that isn't random.
  reward["id"] = host_.random() ^ (version_ * 2654435761u);
  reward["stake"] = stake;
  reward["loot"] = loot;
}

void Room::collect() {
  if (!started_ || collected_) return;
  collected_ = true;
  JsonDocument stake, loot;
  if (game_->reward(loot.to<JsonObject>())) return owe(stake_, loot);
  // A table that was cleared halfway, or that only bots finished, earns nothing.
  if (!prize_ || !game_->over()) return;
  int people = static_cast<int>(std::count_if(seats_.begin(), seats_.begin() + players_, [](const Seat& seat) { return seat.person(); }));
  if (prize_(people, stake.to<JsonObject>(), loot.to<JsonObject>())) owe(stake, loot);
}

void Room::forget() {
  owed_.remove(0);
  save();
}

bool Room::keep() {
  if (!file_.ok()) save();
  return file_.ok();
}

void Room::stop() {
  started_ = false;
  commit();
}

void Room::clearTable() {
  collect();
  for (Seat& seat : seats_) seat = Seat();
  started_ = false;
}

Room::Result Room::close(uint32_t version) {
  if (version != version_) return Result::Stale;
  if (takenSeats() == 0) return Result::NotSeated;
  clearTable();
  commit();
  return Result::Ok;
}

Room::Result Room::leave(const std::string& token) {
  int seat = seatOf(token);
  if (seat == kSpectator) return Result::NotSeated;
  seats_[seat] = Seat();
  if (std::none_of(seats_.begin(), seats_.end(), [](const Seat& s) { return s.person(); })) {
    clearTable();
  }
  commit();
  return Result::Ok;
}

Room::Result Room::freeSeat(int seat, uint32_t version) {
  if (!validSeat(seat)) return Result::Illegal;
  if (version != version_) return Result::Stale;
  if (!seats_[seat].taken()) return Result::NotSeated;
  seats_[seat] = Seat();
  if (takenSeats() == 0) clearTable();
  commit();
  return Result::Ok;
}

Room::Result Room::act(const std::string& token, uint32_t version, JsonVariantConst move) {
  int seat = seatOf(token);
  if (seat == kSpectator) return Result::NotSeated;
  if (version < seats_[seat].choosingSince || version > version_) return Result::Stale;
  if (!playing()) return Result::NotPlaying;
  return play(seat, move) ? Result::Ok : Result::Illegal;
}

bool Room::play(int seat, JsonVariantConst move) {
  std::vector<std::string> before;
  for (int i = 0; i < players_; i++) before.push_back(i == seat ? "" : choices(i));
  GameContext ctx = context();
  if (!game_->apply(seat, move, ctx)) return false;

  std::vector<uint32_t> since;
  for (const Seat& each : seats_) since.push_back(each.choosingSince);
  commit();
  for (int i = 0; i < players_; i++) {
    if (!before[i].empty() && choices(i) == before[i]) seats_[i].choosingSince = since[i];
  }
  return true;
}

std::string Room::choices(int seat) const {
  std::string text;
  if (!seats_[seat].person()) return text;
  JsonDocument legal;
  game_->legalMoves(seat, legal.to<JsonArray>());
  if (legal.size() > 0) serializeJson(legal, text);
  return text;
}

Room::Result Room::start(const std::string& token, uint32_t version) {
  if (seatOf(token) == kSpectator) return Result::NotSeated;
  if (version != version_) return Result::Stale;
  if (inProgress()) return Result::InProgress;
  if (!canStart()) return Result::NotPlaying;
  startGame();
  commit();
  return Result::Ok;
}

bool Room::tick() {
  if (botsIdle_ || !playing() || host_.nowMs() - changedMs_ < game_->botPauseMs()) return false;
  for (int seat = 0; seat < players_; seat++) {
    if (!seats_[seat].bot || !game_->awaits(seat)) continue;
    JsonDocument legal, view;
    game_->legalMoves(seat, legal.to<JsonArray>());
    if (legal.size() == 0) continue;
    game_->view(seat, view.to<JsonObject>());
    GameContext ctx = context();
    size_t choice = game_->bot()(seat, view.as<JsonObjectConst>(), legal.as<JsonArrayConst>(), ctx);
    if (!play(seat, legal[choice].as<JsonVariantConst>())) {
      host_.log(std::string("a bot made an illegal move: ") + game_->id());
      break;
    }
    return true;
  }
  botsIdle_ = true;
  return false;
}

bool Room::rename(const std::string& token, const std::string& name) {
  int seat = seatOf(token);
  if (seat == kSpectator || seats_[seat].name == name) return false;
  seats_[seat].name = name;
  commit();
  return true;
}

void Room::describeCommon(const std::string& token, const IsOnline& online,
                          JsonObject out) const {
  int you = seatOf(token);
  out["title"] = game_->title();
  out["v"] = version_;
  out["state"] = state();
  if (you == kSpectator) {
    out["you"] = nullptr;
  } else {
    out["you"] = you;
  }
  out["players"] = started_ ? players_ : 0;
  out["canStart"] = canStart();
  out["bots"] = game_->bot() != nullptr;
  // Tokens identify a player, so they must never appear here.
  JsonArray seats = out["seats"].to<JsonArray>();
  for (const Seat& seat : seats_) {
    if (seat.taken()) {
      JsonObject info = seats.add<JsonObject>();
      info["name"] = seat.name;
      info["bot"] = seat.bot;
      info["online"] = seat.bot || online(seat.token);
    } else {
      seats.add(nullptr);
    }
  }
}

void Room::summarize(const std::string& token, const IsOnline& online, JsonObject out) const {
  out["id"] = game_->id();
  describeCommon(token, online, out);
  int you = seatOf(token);
  out["yourTurn"] = playing() && you != kSpectator && game_->awaits(you);
}

void Room::describe(const std::string& token, const IsOnline& online, JsonObject out) const {
  int you = seatOf(token);
  out["t"] = "room";
  out["game"] = game_->id();
  describeCommon(token, online, out);
  JsonArray legal = out["legal"].to<JsonArray>();
  if (playing() && you != kSpectator) game_->legalMoves(you, legal);
  if (started_) {
    game_->view(you, out["view"].to<JsonObject>());
  } else {
    out["view"] = nullptr;
  }
}

void Room::commit() {
  if (started_ && game_->over()) collect();
  version_++;
  for (Seat& seat : seats_) seat.choosingSince = version_;
  changedMs_ = host_.nowMs();
  botsIdle_ = false;
  save();
}

void Room::save() {
  JsonDocument doc;
  doc["version"] = version_;
  doc["started"] = started_;
  doc["players"] = players_;
  doc["lastStarter"] = lastStarter_;
  JsonArray seats = doc["seats"].to<JsonArray>();
  for (const Seat& seat : seats_) {
    JsonObject info = seats.add<JsonObject>();
    info["token"] = seat.token;
    info["name"] = seat.name;
    info["bot"] = seat.bot;
  }
  if (started_) game_->save(doc["state"].to<JsonObject>());
  if (setup_) doc["stake"] = stake_;
  if (setup_ || prize_) {
    doc["owed"] = owed_;
    doc["collected"] = collected_;
  }
  file_.write(doc);
}

void Room::load() {
  changedMs_ = host_.nowMs();
  file_.read([this](JsonObjectConst in) { return restore(in); });
}

bool Room::restore(JsonObjectConst doc) {
  if (!doc["version"].is<uint32_t>() || !doc["started"].is<bool>() ||
      !doc["lastStarter"].is<int>()) {
    return false;
  }
  int lastStarter = doc["lastStarter"];
  if (lastStarter < -1 || lastStarter >= game_->maxPlayers()) return false;
  bool started = doc["started"];
  // Saves from before bots have neither "players" nor "bot".
  int players = doc["players"] | game_->minPlayers();
  if (started && (players < game_->minPlayers() || players > game_->maxPlayers())) return false;
  // An update to a game's rules may refuse its old saves. That must not cost
  // anyone their seat, or what the table has earned and nobody has paid yet.
  bool whole = !started || game_->restore(doc["state"]);
  started = started && whole;

  for (size_t i = 0; i < seats_.size(); i++) {
    seats_[i].token = doc["seats"][i]["token"] | "";
    seats_[i].name = doc["seats"][i]["name"] | "";
    seats_[i].bot = game_->bot() && !seats_[i].person() && (doc["seats"][i]["bot"] | false);
  }
  version_ = doc["version"];
  for (Seat& seat : seats_) seat.choosingSince = version_;
  started_ = started;
  players_ = players;
  lastStarter_ = lastStarter;
  if (setup_) stake_.set(doc["stake"]);
  if (setup_ || prize_) {
    owed_.set(doc["owed"]);
    // A game that ended before games earned anything stays unpaid.
    collected_ = doc["collected"] | (started && game_->over());
  }
  return whole;
}
