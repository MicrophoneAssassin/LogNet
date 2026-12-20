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
    join(1, ANN, "Ann", 1790000000);
    join(2, BOB, "Bob", 1790000500);
  }
  void join(uint32_t client, const std::string& token, const std::string& name, uint32_t time) {
    hub->connected(client);
    hub->message(client, "{\"t\":\"hello\",\"token\":\"" + token + "\",\"name\":\"" + name +
                             "\",\"time\":" + std::to_string(time) + "}");
  }
  void write(uint32_t client, uint32_t v, const std::string& text) {
    JsonDocument doc;
    doc["t"] = "pad";
    doc["v"] = v;
    doc["text"] = text;
    tell(client, doc);
  }
  void say(uint32_t client, const std::string& text) {
    JsonDocument doc;
    doc["t"] = "say";
    doc["text"] = text;
    tell(client, doc);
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
  JsonDocument messages(uint32_t client) { return host.last(client, "messages"); }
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

void test_messages() {
  Fixture f;
  f.say(1, "  Fire's\n lit  ");
  f.host.now += 90000;
  f.say(2, "Coming");
  for (int round = 0; round < 2; round++) {
    JsonDocument doc = f.messages(2);
    JsonArray list = doc["list"];
    TEST_ASSERT_EQUAL(2, list.size());
    TEST_ASSERT_EQUAL_STRING("Fire's lit", list[0]["text"]);
    TEST_ASSERT_EQUAL_STRING("Ann", list[0]["name"]);
    TEST_ASSERT_FALSE(list[0]["mine"].as<bool>());
    TEST_ASSERT_TRUE(list[1]["mine"].as<bool>());
    // The first phone to connect set the clock.
    TEST_ASSERT_EQUAL(1790000000, list[0]["at"].as<uint32_t>());
    TEST_ASSERT_EQUAL(1790000090, list[1]["at"].as<uint32_t>());
    f.restart();
  }
  f.say(1, "   ");
  TEST_ASSERT_EQUAL_STRING("bad_message", f.error(1).c_str());
  TEST_ASSERT_EQUAL(2, f.messages(1)["list"].size());
}

void test_clear_keeps_unseen_messages() {
  Fixture f;
  f.say(1, "one");
  f.say(1, "two");
  f.hub->message(2, "{\"t\":\"clear\",\"upto\":1}");
  TEST_ASSERT_EQUAL(1, f.messages(1)["list"].size());
  f.hub->message(2, "{\"t\":\"clear\",\"upto\":2}");
  TEST_ASSERT_EQUAL(0, f.messages(1)["list"].size());
  f.restart();
  f.say(1, "three");
  TEST_ASSERT_EQUAL(3, f.messages(1)["list"][0]["id"].as<int>());  // ids are not reused
}

void test_messages_are_capped() {
  Fixture f;
  for (int i = 0; i < 60; i++) f.say(1, std::to_string(i));
  JsonDocument doc = f.messages(2);
  TEST_ASSERT_EQUAL(Notes::kMaxMessages, doc["list"].size());
  TEST_ASSERT_EQUAL_STRING("59", doc["list"][49]["text"]);

  std::string euros;
  for (int i = 0; i < 300; i++) euros += "\xe2\x82\xac";
  for (int i = 0; i < 60; i++) f.say(1, euros);
  doc = f.messages(2);
  size_t bytes = 0;
  for (JsonObject item : doc["list"].as<JsonArray>()) {
    std::string text = item["text"];
    TEST_ASSERT_EQUAL(Notes::kMaxMessageChars * 3, text.size());
    bytes += text.size();
  }
  TEST_ASSERT_TRUE(bytes > 0 && bytes <= Notes::kMaxMessageBytes);
}

void test_clock_survives_wrapping() {
  Fixture f;
  f.host.now = 0xfffffc18;  // one second before nowMs() wraps
  f.say(1, "before");
  f.host.now = 1000;
  f.say(1, "after");
  JsonDocument doc = f.messages(1);
  uint32_t gap = doc["list"][1]["at"].as<uint32_t>() - doc["list"][0]["at"].as<uint32_t>();
  TEST_ASSERT_TRUE(gap >= 1 && gap <= 3);
}

void test_damaged_saves_are_ignored() {
  for (const char* data : {"", "[]", "{\"format\":1}", "{\"format\":1,\"v\":1,\"text\":5}"}) {
    Fixture f;
    for (const char* key : {"pad", "messages", "settings"}) f.host.files[key] = data;
    f.restart();
    TEST_ASSERT_EQUAL(3, f.host.logs.size());
    f.write(1, 0, "ok");
    f.say(1, "ok");
    TEST_ASSERT_EQUAL_STRING("ok", f.padText(2).c_str());
    TEST_ASSERT_EQUAL(1, f.messages(2)["list"].size());
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pad_is_shared_and_survives_restart);
  RUN_TEST(test_pad_rejects_writing_over_unseen_changes);
  RUN_TEST(test_largest_pad_fits_in_a_message);
  RUN_TEST(test_messages);
  RUN_TEST(test_clear_keeps_unseen_messages);
  RUN_TEST(test_messages_are_capped);
  RUN_TEST(test_clock_survives_wrapping);
  RUN_TEST(test_damaged_saves_are_ignored);
  return UNITY_END();
}
