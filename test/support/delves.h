#pragma once

#include <string>
#include <vector>

#include "bots.h"
#include "games/dungeon.h"

// Parties and luck for the dungeon's tests.

inline uint32_t xorshift(void* state) {
  uint32_t& x = *static_cast<uint32_t*>(state);
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

struct Luck {
  uint32_t state;
  GameContext ctx;
  explicit Luck(uint32_t seed) : state(seed * 2654435761u | 1), ctx{xorshift, &state, 0} {}
};

using Party = std::vector<Dungeon::Member>;
constexpr char CLASS_LETTERS[] = "FSM";

inline Party partyOf(const std::string& letters, int level = 1, bool hired = true) {
  Party party;
  for (char letter : letters) {
    Dungeon::Member member;
    member.cls = static_cast<Dungeon::Class>(std::string(CLASS_LETTERS).find(letter));
    member.level = level;
    member.hired = hired;
    party.push_back(member);
  }
  return party;
}

inline void begin(Dungeon& game, const Party& party, Luck& luck, bool night = false,
                  Dungeon::Meal meal = Dungeon::kNoMeal) {
  game.setParty(party);
  game.setDelve(night, meal);
  game.start(static_cast<int>(party.size()), 0, luck.ctx);
}

inline JsonDocument seen(const Dungeon& game, int viewer) {
  JsonDocument doc;
  game.view(viewer, doc.to<JsonObject>());
  return doc;
}

// The next seat still to choose has its bot do so. A person may change a pick, so
// asking seats in turn whether they can move would never get past the first.
inline bool nextMove(Dungeon& game, int players, Luck& luck) {
  JsonDocument view = seen(game, 0);
  for (int seat = 0; seat < players; seat++) {
    JsonObjectConst hero = view["party"][seat];
    if (hero["do"].is<const char*>() || hero["vote"].is<int>()) continue;
    if (botMove(game, seat, luck.ctx)) return true;
  }
  return false;
}

inline void playOut(Dungeon& game, int players, Luck& luck) {
  for (int moves = 0; !game.over(); moves++) {
    TEST_ASSERT_TRUE_MESSAGE(moves < 2000, "a delve did not end");
    TEST_ASSERT_TRUE_MESSAGE(nextMove(game, players, luck), "nobody could move");
  }
}
