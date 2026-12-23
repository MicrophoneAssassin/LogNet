#include <unity.h>

#include "../support/fake_host.h"
#include "hub.h"

static const std::string ANN = "ann-token-0123456789";
static const std::string BOB = "bob-token-0123456789";
static const std::string CAT = "cat-token-0123456789";

constexpr int64_t kSecond = 1000;
constexpr int64_t kMinute = 60 * kSecond;
constexpr int64_t kHour = 60 * kMinute;
constexpr int64_t kDay = 24 * kHour;
constexpr int64_t kNoon = 1766400000000;  // some real time, in UTC

void setUp() {}
void tearDown() {}

// --- Trip clock ---------------------------------------------------------------

// A clock on a board, in a world where real time passes whether it runs or not.
struct Board {
  TripClock clock;
  int64_t real = 0;
  uint32_t uptime = 0;

  Board() { clock.start(0); }
  void run(int64_t ms) {
    real += ms;
    uptime += static_cast<uint32_t>(ms);
    clock.advance(uptime);
  }
  // Off for `ms`, having saved just before.
  void unplug(int64_t ms) {
    JsonDocument doc;
    clock.save(doc.to<JsonObject>());
    real += ms;
    uptime = 0;
    clock = TripClock();
    TEST_ASSERT_TRUE(clock.restore(doc.as<JsonObjectConst>(), 0));
  }
  // `wrong` is how far off that phone's clock is.
  void phone(const std::string& token, int64_t wrong = 0) {
    clock.advance(uptime);
    clock.phone(token, kNoon + real + wrong);
  }
  int64_t minutes() const { return clock.ms() / kMinute; }
};

void test_gap_is_credited_once() {
  Board b;
  b.phone(ANN);
  b.phone(BOB);
  b.run(10 * kMinute);
  b.unplug(kHour);
  TEST_ASSERT_EQUAL(10, b.minutes());
  b.phone(ANN);
  TEST_ASSERT_EQUAL(70, b.minutes());
  b.phone(BOB);
  b.phone(ANN);
  TEST_ASSERT_EQUAL(70, b.minutes());
}

void test_wrong_clock_still_measures_the_gap() {
  Board b;
  b.phone(ANN, -3 * kDay);
  b.run(5 * kMinute);
  b.unplug(kHour);
  b.run(2 * kMinute);
  b.phone(ANN, -3 * kDay);
  TEST_ASSERT_EQUAL(67, b.minutes());
}

void test_new_phone_waits_for_a_known_one() {
  Board b;
  b.phone(ANN);
  b.unplug(kHour);
  b.run(5 * kMinute);
  b.phone(BOB);
  TEST_ASSERT_EQUAL(5, b.minutes());
  b.run(5 * kMinute);
  b.phone(ANN);
  TEST_ASSERT_EQUAL(70, b.minutes());
  // Bob's phone was measured before the gap was known. It must still be right.
  b.unplug(kHour);
  b.phone(BOB);
  TEST_ASSERT_EQUAL(130, b.minutes());
}

void test_phones_between_two_gaps() {
  // Bob knows only the second gap. Ann, coming later, covers both.
  Board b;
  b.phone(ANN);
  b.unplug(kHour);
  b.phone(BOB);
  b.unplug(2 * kHour);
  Board other = b;
  b.phone(BOB);
  TEST_ASSERT_EQUAL(120, b.minutes());
  other.phone(ANN);
  TEST_ASSERT_EQUAL(180, other.minutes());
  // Bob's measure is no longer usable, so he counts as new and Ann settles it.
  other.unplug(kHour);
  other.phone(BOB);
  TEST_ASSERT_EQUAL(180, other.minutes());
  other.phone(ANN);
  TEST_ASSERT_EQUAL(240, other.minutes());
}

void test_clock_set_back_or_far_ahead() {
  Board b;
  b.phone(ANN);
  b.unplug(kHour);
  b.phone(ANN, -kDay);
  TEST_ASSERT_EQUAL(0, b.minutes());

  Board c;
  c.phone(ANN);
  c.phone(BOB);
  c.unplug(kHour);
  c.phone(ANN, 365 * kDay);
  TEST_ASSERT_EQUAL(12 * 60, c.minutes());
  c.phone(BOB);
  c.unplug(kHour);
  c.phone(BOB);
  TEST_ASSERT_EQUAL(13 * 60, c.minutes());
}

void test_capped_gaps_count_once_each() {
  Board b;
  b.phone(ANN);
  b.phone(BOB);
  for (int round = 1; round <= 2; round++) {
    b.unplug(20 * kHour);
    b.phone(ANN);
    b.phone(BOB);
    TEST_ASSERT_EQUAL(round * 12 * 60, b.minutes());
  }
}

void test_uptime_wraps() {
  TripClock clock;
  clock.start(0xffffff00u);
  clock.advance(0x00000100u);
  TEST_ASSERT_EQUAL(0x200, clock.ms());
}

void test_only_recent_phones_are_kept() {
  Board b;
  for (int i = 0; i < 17; i++) b.phone("token-" + std::to_string(i));
  b.unplug(kHour);
  b.phone("token-0");
  TEST_ASSERT_EQUAL(0, b.minutes());
  b.phone("token-2");  // token-1 made way for token-0
  TEST_ASSERT_EQUAL(60, b.minutes());
}

// --- Calendar -------------------------------------------------------------------

void test_days_and_nights() {
  TEST_ASSERT_FALSE(isNight(0));
  TEST_ASSERT_FALSE(isNight(64));
  TEST_ASSERT_TRUE(isNight(65));
  TEST_ASSERT_TRUE(isNight(99));
  TEST_ASSERT_FALSE(isNight(100));
  TEST_ASSERT_EQUAL(65, nextTurn(0));
  TEST_ASSERT_EQUAL(100, nextTurn(65));
  TEST_ASSERT_EQUAL(165, nextTurn(100));
}

void test_weather_is_fixed_and_varied() {
  int days[kWeathers] = {};
  for (uint32_t day = 0; day < 1000; day++) {
    TEST_ASSERT_TRUE(weatherOn(7, day) == weatherOn(7, day));
    days[static_cast<int>(weatherOn(7, day))]++;
  }
  for (int count : days) TEST_ASSERT_GREATER_THAN(50, count);
  TEST_ASSERT_TRUE(weatherOn(7, 0) == Weather::Clear);
}

// --- Journal ----------------------------------------------------------------------

void test_journal_keeps_the_newest() {
  FakeHost host;
  Journal journal(host);
  journal.start(5);
  for (int i = 1; i <= 260; i++) {
    journal.add(i, "Line " + std::to_string(i));
    journal.save();
  }
  for (int round = 0; round < 2; round++) {
    JsonDocument doc;
    journal.describe(0, doc.to<JsonObject>());
    TEST_ASSERT_EQUAL(50, doc["list"].size());
    TEST_ASSERT_EQUAL_STRING("Line 260", doc["list"][0]["text"]);
    TEST_ASSERT_TRUE(doc["older"].as<bool>());
    TEST_ASSERT_FALSE(doc["newer"].as<bool>());
    // The oldest file was reused at 200 and again at 250.
    journal.describe(120, doc.to<JsonObject>());
    TEST_ASSERT_EQUAL(20, doc["list"].size());
    TEST_ASSERT_EQUAL_STRING("Line 100", doc["list"][19]["text"]);
    TEST_ASSERT_FALSE(doc["older"].as<bool>());
    TEST_ASSERT_TRUE(doc["newer"].as<bool>());
    journal.load(5);
  }
  journal.load(6);  // another trip
  JsonDocument doc;
  journal.describe(0, doc.to<JsonObject>());
  TEST_ASSERT_EQUAL(0, doc["list"].size());
}

void test_journal_files_stay_small() {
  FakeHost host;
  Journal journal(host);
  journal.start(0xffffffff);
  std::string line(80, 'x');
  for (int i = 0; i < 400; i++) journal.add(99999, line);
  journal.save();
  for (const auto& file : host.files) TEST_ASSERT_LESS_THAN(6 * 1024, file.second.size());
}

// --- The world in the hub --------------------------------------------------------

struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;
  int64_t real = kNoon;

  Fixture() {
    host.nextRandom = 12344;
    hub = std::make_unique<Hub>(host);
  }
  void pass(int64_t ms) {
    real += ms;
    host.now += static_cast<uint32_t>(ms);
  }
  void unplug(int64_t ms) {
    host.sent.clear();
    real += ms;
    host.now = 0;
    hub = std::make_unique<Hub>(host);
  }
  void tell(uint32_t client, const std::string& text) { hub->message(client, text); }
  void join(uint32_t client, const std::string& token, const std::string& name) {
    hub->connected(client);
    tell(client, "{\"t\":\"hello\",\"token\":\"" + token + "\",\"name\":\"" + name +
                     "\",\"time\":" + std::to_string(real) + "}");
  }
  void follow(uint32_t client, const std::string& page, const std::string& more = "") {
    tell(client, "{\"t\":\"follow\",\"page\":\"" + page + "\"" + more + "}");
  }
  int minute(uint32_t client) {
    return static_cast<int>(host.last(client, "world")["ms"].as<int64_t>() / kMinute);
  }
};

void test_nothing_runs_until_someone_visits() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.pass(kHour);
  f.hub->tick();
  TEST_ASSERT_EQUAL(0, f.host.files.count("world"));
  TEST_ASSERT_TRUE(f.host.last(1, "world").isNull());
  f.follow(1, "journal");
  TEST_ASSERT_EQUAL(0, f.minute(1));
  TEST_ASSERT_EQUAL_STRING("The trip began.", f.host.last(1, "journal")["list"][0]["text"]);
  TEST_ASSERT_EQUAL(1, f.host.files.count("world"));
}

void test_only_followers_are_told() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.join(2, BOB, "Bob");
  f.follow(1, "journal");
  f.host.sent.clear();
  f.pass(5 * kMinute);
  f.hub->tick();
  TEST_ASSERT_EQUAL(0, f.host.sent[1].size());  // nothing new yet
  f.pass(5 * kMinute);
  f.hub->tick();
  TEST_ASSERT_EQUAL(10, f.minute(1));
  TEST_ASSERT_EQUAL(0, f.host.sent[2].size());
  // Nightfall comes between two steps.
  f.pass(55 * kMinute);
  f.hub->tick();
  TEST_ASSERT_TRUE(f.host.last(1, "world")["night"].as<bool>());
  TEST_ASSERT_EQUAL(35 * kMinute, f.host.last(1, "world")["turnMs"].as<int64_t>());
  f.follow(1, "");
  f.host.sent.clear();
  f.pass(kHour);
  f.hub->tick();
  TEST_ASSERT_EQUAL(0, f.host.sent[1].size());
}

void test_time_off_is_credited_in_the_hub() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  f.pass(20 * kMinute);
  f.hub->tick();
  f.unplug(3 * kHour);
  f.join(2, BOB, "Bob");
  f.follow(2, "journal");
  TEST_ASSERT_EQUAL(20, f.minute(2));
  f.join(1, ANN, "Ann");
  TEST_ASSERT_EQUAL(200, f.minute(2));  // told without asking
}

void test_away_only_after_a_while() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  std::string trip = f.host.last(1, "world")["trip"].as<std::string>();
  f.pass(kHour);
  f.hub->tick();
  auto away = [&](const std::string& since) {
    f.host.sent.clear();
    f.follow(1, "journal", ",\"since\":" + since);
    return !f.host.last(1, "away").isNull();
  };
  TEST_ASSERT_FALSE(away("{\"trip\":" + trip + ",\"minute\":50}"));
  TEST_ASSERT_FALSE(away("{\"trip\":" + trip + ",\"minute\":5}"));  // nothing happened
  TEST_ASSERT_FALSE(away("{\"trip\":1,\"minute\":0}"));
  TEST_ASSERT_FALSE(away("null"));
}

void test_bad_follow_messages() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.follow(1, "nowhere");
  TEST_ASSERT_EQUAL_STRING("bad_message", f.host.last(1, "error")["code"]);
  TEST_ASSERT_EQUAL(0, f.host.files.size());
}

void test_failed_save_is_reported() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  f.host.failSaves = true;
  f.pass(10 * kMinute);
  f.hub->tick();
  TEST_ASSERT_FALSE(f.host.last(1, "hub")["saved"].as<bool>());
  f.host.failSaves = false;
  f.pass(10 * kMinute);
  f.hub->tick();
  TEST_ASSERT_TRUE(f.host.last(1, "hub")["saved"].as<bool>());
}

// Nobody may lose a trip because this firmware can't read it.
void test_an_unreadable_world_is_kept_until_set_aside() {
  for (const char* data : {"", "[]", "{\"format\":1}", "{\"format\":2}", "{\"format\":1,\"seed\":0,\"steps\":1}",
                           "{\"format\":1,\"seed\":5,\"steps\":1,\"clock\":{\"ms\":-5}}"}) {
    Fixture f;
    f.host.files["world"] = data;
    f.unplug(0);
    TEST_ASSERT_EQUAL(1, f.host.logs.size());
    f.join(1, ANN, "Ann");
    f.follow(1, "journal");
    TEST_ASSERT_EQUAL_STRING("unreadable", f.host.last(1, "error")["code"]);
    f.tell(1, "{\"t\":\"do\",\"do\":\"cast\",\"spot\":0,\"depth\":0,\"bait\":0}");
    f.pass(kHour);
    f.hub->tick();
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["world"].c_str());

    f.tell(1, "{\"t\":\"trip\"}");
    TEST_ASSERT_TRUE(f.host.last(1, "trip")["unreadable"].as<bool>());
    f.host.failSaves = true;
    f.tell(1, "{\"t\":\"newtrip\",\"aside\":true}");
    TEST_ASSERT_EQUAL_STRING("not_saved", f.host.last(1, "error")["code"]);
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["world"].c_str());
    f.host.failSaves = false;
    f.tell(1, "{\"t\":\"newtrip\",\"aside\":true}");
    TEST_ASSERT_TRUE(f.host.last(1, "trip")["unreadable"].isNull());
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["world_bad"].c_str());
    f.follow(1, "journal");
    TEST_ASSERT_EQUAL(0, f.minute(1));
    // A second tap, or someone else's, must not end the new trip.
    std::string started = f.host.files["world"];
    f.tell(1, "{\"t\":\"newtrip\",\"aside\":true}");
    TEST_ASSERT_EQUAL_STRING(started.c_str(), f.host.files["world"].c_str());
  }
}

void test_a_world_that_fails_to_load_once_comes_back() {
  Fixture f;
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  f.pass(20 * kMinute);
  f.hub->tick();
  std::string before = f.host.files["world"];
  f.host.failLoad = "world";
  f.unplug(0);
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  f.tell(1, "{\"t\":\"newtrip\",\"aside\":true}");  // there is nothing to copy
  TEST_ASSERT_EQUAL_STRING("not_saved", f.host.last(1, "error")["code"]);
  TEST_ASSERT_EQUAL_STRING(before.c_str(), f.host.files["world"].c_str());
  f.host.failLoad = "";
  f.unplug(0);
  f.join(1, ANN, "Ann");
  f.follow(1, "journal");
  TEST_ASSERT_EQUAL(20, f.minute(1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_gap_is_credited_once);
  RUN_TEST(test_wrong_clock_still_measures_the_gap);
  RUN_TEST(test_new_phone_waits_for_a_known_one);
  RUN_TEST(test_phones_between_two_gaps);
  RUN_TEST(test_clock_set_back_or_far_ahead);
  RUN_TEST(test_capped_gaps_count_once_each);
  RUN_TEST(test_uptime_wraps);
  RUN_TEST(test_only_recent_phones_are_kept);
  RUN_TEST(test_days_and_nights);
  RUN_TEST(test_weather_is_fixed_and_varied);
  RUN_TEST(test_journal_keeps_the_newest);
  RUN_TEST(test_journal_files_stay_small);
  RUN_TEST(test_nothing_runs_until_someone_visits);
  RUN_TEST(test_only_followers_are_told);
  RUN_TEST(test_time_off_is_credited_in_the_hub);
  RUN_TEST(test_away_only_after_a_while);
  RUN_TEST(test_bad_follow_messages);
  RUN_TEST(test_failed_save_is_reported);
  RUN_TEST(test_an_unreadable_world_is_kept_until_set_aside);
  RUN_TEST(test_a_world_that_fails_to_load_once_comes_back);
  return UNITY_END();
}
