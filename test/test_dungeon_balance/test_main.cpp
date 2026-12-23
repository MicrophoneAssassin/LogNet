#include <unity.h>

#include <cstdio>

#include "../support/delves.h"

// Bots play thousands of delves. To see the tables, run
// .pio/tests/dungeon_balance/test/program.exe after this suite.

void setUp() {}
void tearDown() {}

static double winRate(const std::string& letters, int level, bool night, int delves) {
  int won = 0;
  for (int i = 0; i < delves; i++) {
    Luck luck(i * 7919 + level * 31 + letters.size());
    Dungeon game;
    begin(game, partyOf(letters, level), luck, night);
    playOut(game, static_cast<int>(letters.size()), luck);
    won += game.outcome() == Dungeon::kWon;
  }
  return 100.0 * won / delves;
}

// Every mix of classes for two, three and four.
static std::vector<std::string> everyParty() {
  std::vector<std::string> all;
  for (int players = 2; players <= 4; players++) {
    for (int f = players; f >= 0; f--) {
      for (int s = players - f; s >= 0; s--) {
        all.push_back(std::string(f, 'F') + std::string(s, 'S') + std::string(players - f - s, 'M'));
      }
    }
  }
  return all;
}

// Bots win about 60%, and no class or pair of classes is left behind.
void test_balance() {
  // Judged at the end, so that a failure still prints the whole table.
  std::string off;
  auto check = [&](const std::string& what, double rate, double within) {
    if (rate < 60 - within || rate > 60 + within) off += " " + what + "=" + std::to_string(static_cast<int>(rate));
  };
  for (int level : {1, 2, 3, 4, 5}) {
    printf("\nLevel %d, percent won by day:\n", level);
    double byClass[3] = {}, all = 0;
    int counted[3] = {}, parties = 0;
    for (const std::string& party : everyParty()) {
      double rate = winRate(party, level, false, party.size() == 2 ? 300 : 60);
      printf("  %-4s %3.0f\n", party.c_str(), rate);
      all += rate;
      parties++;
      for (int c = 0; c < 3; c++) {
        if (party.find(CLASS_LETTERS[c]) == std::string::npos) continue;
        byClass[c] += rate;
        counted[c]++;
      }
      if (party.size() == 2) check("L" + std::to_string(level) + party, rate, 10);
    }
    printf("  all %.0f, with F %.0f, S %.0f, M %.0f\n", all / parties, byClass[0] / counted[0],
           byClass[1] / counted[1], byClass[2] / counted[2]);
    check("L" + std::to_string(level) + "all", all / parties, 5);
    for (int c = 0; c < 3; c++) {
      check("L" + std::to_string(level) + "with" + CLASS_LETTERS[c], byClass[c] / counted[c], 10);
    }
  }
  TEST_ASSERT_EQUAL_STRING("", off.c_str());
}

void test_night_is_harder() {
  double day = 0, night = 0;
  for (const char* party : {"FS", "FSM", "FFSM"}) {
    day += winRate(party, 2, false, 300);
    night += winRate(party, 2, true, 300);
  }
  printf("\nDay %.0f, night %.0f\n", day / 3, night / 3);
  // Harder, but not hopeless.
  TEST_ASSERT_TRUE(night / 3 < day / 3 - 8);
  TEST_ASSERT_TRUE(night / 3 > 30);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_balance);
  RUN_TEST(test_night_is_harder);
  return UNITY_END();
}
