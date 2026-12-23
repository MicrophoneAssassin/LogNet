#include <unity.h>

#include "../support/fake_host.h"
#include "hub.h"

static const std::string ANN = "ann-token-0123456789";
static const std::string BOB = "bob-token-0123456789";

void setUp() {}
void tearDown() {}

struct Fixture {
  FakeHost host;
  std::unique_ptr<Hub> hub;

  Fixture() { restart(); }

  // As if the power was pulled, after which both phones reconnect.
  void restart() {
    host.sent.clear();
    hub = std::make_unique<Hub>(host);
    join(1, ANN, "Ann");
    join(2, BOB, "Bob");
  }
  void join(uint32_t client, const std::string& token, const std::string& name) {
    hub->connected(client);
    hub->message(client, "{\"t\":\"hello\",\"token\":\"" + token + "\",\"name\":\"" + name + "\"}");
  }
  void write(uint32_t client, uint32_t v, const std::string& text) {
    JsonDocument doc;
    doc["t"] = "pad";
    doc["v"] = v;
    doc["text"] = text;
    tell(client, doc);
  }
  void add(uint32_t client, const std::string& text) {
    JsonDocument doc;
    doc["t"] = "add";
    doc["text"] = text;
    tell(client, doc);
  }
  void check(uint32_t client, int id, bool done) {
    hub->message(client, "{\"t\":\"check\",\"id\":" + std::to_string(id) +
                             ",\"done\":" + (done ? "true" : "false") + "}");
  }
  void remove(uint32_t client, const std::string& ids) {
    hub->message(client, "{\"t\":\"remove\",\"ids\":[" + ids + "]}");
  }
  void tell(uint32_t client, const JsonDocument& doc) {
    std::string out;
    serializeJson(doc, out);
    hub->message(client, out);
  }
  JsonDocument pad(uint32_t client) { return host.last(client, "pad"); }
  std::string padText(uint32_t client) {
    JsonDocument doc = pad(client);
    return doc["text"] | "(none)";
  }
  JsonDocument checklist(uint32_t client) { return host.last(client, "checklist"); }
  std::string error(uint32_t client) {
    JsonDocument doc = host.last(client, "error");
    return doc["code"] | "";
  }
};

void test_pad_is_shared_and_survives_restart() {
  Fixture f;
  TEST_ASSERT_EQUAL_STRING("", f.padText(2).c_str());
  f.write(1, 0, "Buy ice\n\t- 2 bags <b>");
  for (int round = 0; round < 2; round++) {
    JsonDocument pad = f.pad(2);
    TEST_ASSERT_EQUAL_STRING("Buy ice\n\t- 2 bags <b>", pad["text"]);
    TEST_ASSERT_EQUAL_STRING("Ann", pad["by"]);
    TEST_ASSERT_EQUAL(1, pad["v"].as<int>());
    f.restart();
  }
}

void test_pad_rejects_writing_over_unseen_changes() {
  Fixture f;
  f.write(1, 0, "Ann's");
  f.host.sent.clear();
  f.write(2, 0, "Bob's");
  TEST_ASSERT_EQUAL_STRING("stale", f.error(2).c_str());
  TEST_ASSERT_EQUAL_STRING("Ann's", f.padText(2).c_str());
  TEST_ASSERT_EQUAL(0, f.host.sent[1].size());
  f.write(2, 1, "Both");
  TEST_ASSERT_EQUAL_STRING("Both", f.padText(1).c_str());
  f.hub->message(1, "{\"t\":\"pad\",\"text\":\"no version\"}");
  TEST_ASSERT_EQUAL_STRING("bad_message", f.error(1).c_str());
}

void test_largest_pad_fits_in_a_message() {
  Fixture f;
  std::string euros;
  for (size_t i = 0; i < Notes::kMaxPadChars; i++) euros += "\xe2\x82\xac";
  f.write(1, 0, euros);
  TEST_ASSERT_TRUE(f.padText(2) == euros);
  f.write(1, 1, std::string(Notes::kMaxPadChars + 9, '"'));
  TEST_ASSERT_EQUAL(Notes::kMaxPadChars, f.padText(2).size());
}

void test_checklist_is_shared_and_survives_restart() {
  Fixture f;
  f.add(1, "  Buy\n ice  ");
  f.add(2, "Firewood");
  f.check(2, 1, true);
  for (int round = 0; round < 2; round++) {
    JsonDocument doc = f.checklist(2);
    JsonArray list = doc["list"];
    TEST_ASSERT_EQUAL(2, list.size());
    TEST_ASSERT_EQUAL_STRING("Buy ice", list[0]["text"]);
    TEST_ASSERT_EQUAL_STRING("Ann", list[0]["name"]);
    TEST_ASSERT_TRUE(list[0]["done"].as<bool>());
    TEST_ASSERT_EQUAL_STRING("Bob", list[0]["doneBy"]);
    TEST_ASSERT_FALSE(list[0]["mine"].as<bool>());
    TEST_ASSERT_FALSE(list[1]["done"].as<bool>());
    TEST_ASSERT_TRUE(list[1]["mine"].as<bool>());
    f.restart();
  }
}

void test_ticking() {
  Fixture f;
  f.add(1, "Buy ice");
  f.check(1, 1, true);
  f.check(2, 1, true);  // both tapped at once: the first keeps the credit
  TEST_ASSERT_EQUAL_STRING("Ann", f.checklist(1)["list"][0]["doneBy"]);
  f.check(2, 1, false);
  JsonDocument doc = f.checklist(1);
  TEST_ASSERT_FALSE(doc["list"][0]["done"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("", doc["list"][0]["doneBy"]);
  f.check(1, 99, true);  // already removed by someone else
  TEST_ASSERT_EQUAL_STRING("", f.error(1).c_str());
}

void test_remove_takes_only_ticked_items() {
  Fixture f;
  for (const char* text : {"one", "two", "three"}) f.add(1, text);
  f.check(1, 1, true);
  f.check(1, 3, true);
  f.check(2, 3, false);  // just before Ann's removal arrives
  f.remove(1, "1,3,99");
  JsonDocument doc = f.checklist(2);
  TEST_ASSERT_EQUAL(2, doc["list"].size());
  TEST_ASSERT_EQUAL_STRING("two", doc["list"][0]["text"]);
  TEST_ASSERT_EQUAL_STRING("three", doc["list"][1]["text"]);
  f.check(1, 3, true);
  f.remove(1, "3");
  f.restart();
  f.add(1, "four");
  doc = f.checklist(1);
  TEST_ASSERT_EQUAL(2, doc["list"].size());
  TEST_ASSERT_EQUAL(4, doc["list"][1]["id"].as<int>());  // ids are not reused
}

void test_full_checklist_refuses_more() {
  Fixture f;
  std::string euros;
  for (int i = 0; i < 100; i++) euros += "\xe2\x82\xac";
  for (size_t i = 0; i < Notes::kMaxItems; i++) f.add(1, euros);
  TEST_ASSERT_EQUAL_STRING("", f.error(1).c_str());
  f.add(1, "one more");
  TEST_ASSERT_EQUAL_STRING("list_full", f.error(1).c_str());
  JsonDocument doc = f.checklist(2);
  TEST_ASSERT_EQUAL(Notes::kMaxItems, doc["list"].size());
  std::string text = doc["list"][49]["text"];
  TEST_ASSERT_EQUAL(Notes::kMaxItemChars * 3, text.size());
}

void test_bad_checklist_messages() {
  for (const char* text : {"{\"t\":\"add\",\"text\":\"  \"}", "{\"t\":\"add\"}",
                           "{\"t\":\"check\",\"id\":1}", "{\"t\":\"check\",\"done\":true}",
                           "{\"t\":\"remove\"}"}) {
    Fixture f;
    f.add(1, "Buy ice");
    f.hub->message(1, text);
    TEST_ASSERT_EQUAL_STRING("bad_message", f.error(1).c_str());
    TEST_ASSERT_EQUAL(1, f.checklist(1)["list"].size());
  }
}

void test_damaged_saves_are_ignored() {
  for (const char* data : {"", "[]", "{\"format\":1}", "{\"format\":1,\"v\":1,\"text\":5}"}) {
    Fixture f;
    for (const char* key : {"pad", "checklist", "settings"}) f.host.files[key] = data;
    f.restart();
    TEST_ASSERT_EQUAL(3, f.host.logs.size());
    f.write(1, 0, "ok");
    f.add(1, "ok");
    TEST_ASSERT_EQUAL_STRING("ok", f.padText(2).c_str());
    TEST_ASSERT_EQUAL(1, f.checklist(2)["list"].size());
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["pad_bad"].c_str());
    TEST_ASSERT_EQUAL_STRING(data, f.host.files["checklist_bad"].c_str());
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pad_is_shared_and_survives_restart);
  RUN_TEST(test_pad_rejects_writing_over_unseen_changes);
  RUN_TEST(test_largest_pad_fits_in_a_message);
  RUN_TEST(test_checklist_is_shared_and_survives_restart);
  RUN_TEST(test_ticking);
  RUN_TEST(test_remove_takes_only_ticked_items);
  RUN_TEST(test_full_checklist_refuses_more);
  RUN_TEST(test_bad_checklist_messages);
  RUN_TEST(test_damaged_saves_are_ignored);
  return UNITY_END();
}
