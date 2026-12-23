#include "world/visitors.h"

#include <algorithm>
#include <cstring>

#include "world/chance.h"

namespace {

constexpr uint32_t kVisitorLuck = 5;  // keeps this apart from other uses of the seed
constexpr int kVisitPercent = 12;     // at each step by day with nobody there: about one in two hours

const char* const kGossips[] = {"A retired angler", "A canoeist", "A birdwatcher", "The mail carrier"};
constexpr int kGossipCount = sizeof kGossips / sizeof *kGossips;

// What a trade gives, or with a minus, takes. Nothing here gives wood or food,
// as the camp's stores have limits.
struct Goods {
  int wood;
  int food;
  int money;
  int fish;
  int materials;
  int tokens;
  int gear;
  int bait;
  int baits;
};
struct Trade {
  const char* who;
  const char* text;
  const char* label;
  Goods goods;
  const char* result;
};
const Trade kTrades[] = {
    {"A whittler", "I carve things nobody has seen the like of. Found anything strange in those woods?", "Trade 3 materials",
     {0, 0, 0, 0, -3, 5, 0, 0, 0}, "The whittler left 5 tokens for 3 materials."},
    {"A traveling smith", "Bring me something odd from the woods and I'll beat it into something useful.", "Trade 6 materials",
     {0, 0, 0, 0, -6, 0, 1, 0, 0}, "The smith made a piece of gear from 6 materials."},
    {"A boat builder", "I'm short of planks, and the mill is a day away.", "Sell 15 wood",
     {-15, 0, 20, 0, 0, 0, 0, 0, 0}, "The boat builder paid $20 for 15 wood."},
    {"A scout leader", "Twelve hungry kids and one box of crackers. Can you help?", "Sell 10 food",
     {0, -10, 16, 0, 0, 0, 0, 0, 0}, "The scout leader paid $16 for 10 food."},
    {"A boy with a jar", "I'll trade my fireflies for some fish. Mom says I can't keep them all.", "Trade 2 fish",
     {0, 0, 0, -2, 0, 0, 0, kFirefly, 6}, "The boy left 6 fireflies for 2 fish."},
    {"A carnival worker", "The fair has closed for the year, and I've a pocket full of tokens.", "Buy 4 tokens",
     {0, 0, -15, 0, 0, 4, 0, 0, 0}, "The carnival worker sold 4 tokens for $15."},
};
constexpr int kTradeCount = sizeof kTrades / sizeof *kTrades;

struct Quest {
  const char* who;
  const char* text;
  const char* task;  // for the page, once it is taken on
  Deed deed;
  int count;
  bool kitchen;  // only once there is one
  int tokens;
  int money;
  int gear;
};
const Quest kQuests[] = {
    {"A schoolteacher", "My class has never seen a fish up close. Could you land four while they watch?", "Land 4 fish", kLanded, 4, false, 4, 0, 0},
    {"A night owl", "They say the lake wakes up after dark. Land two at night and prove it.", "Land 2 fish at night", kLandedAtNight, 2, false, 4, 0, 0},
    {"A cafe owner", "I'm thinking of buying from your shop. Fill two orders, so I can see how you work.", "Fill 2 orders at the shop", kFilled, 2, false, 3, 12, 0},
    {"A lost family", "Our stove broke, and we've all day to walk. Would you cook two meals? You can keep them, we only want to learn how.", "Cook 2 meals", kCooked, 2, true, 5, 0, 0},
    {"A trail keeper", "I need to know these woods can spare it. Bring in 24 wood and I'll sign you off.", "Bring in 24 wood", kWoodIn, 24, false, 4, 0, 0},
    {"A botanist", "I'm mapping what's good to eat here. Forage 12 food and tell me where it grew.", "Bring in 12 food", kFoodIn, 12, false, 4, 0, 0},
    {"A collector", "Bring 4 materials out of the haunted woods. I only want to look at them.", "Bring back 4 materials from the woods", kMaterialsIn, 4, false, 5, 0, 0},
    {"An old hunter", "The Hollow Bear took my hat in '61. Beat it for me.", "Beat the Hollow Bear", kBearsBeaten, 1, false, 8, 0, 1},
};
constexpr int kQuestCount = sizeof kQuests / sizeof *kQuests;

bool affordable(const Goods& goods, const Stores& stores) {
  int fish = 0;
  for (int count : stores.fish) fish += count;
  return stores.wood + goods.wood >= 0 && stores.food + goods.food >= 0 && stores.money + goods.money >= 0 &&
         fish + goods.fish >= 0 && stores.materials + goods.materials >= 0;
}

// "4 tokens, $12 and a piece of gear"
std::string rewardOf(const Quest& quest) {
  std::string out = std::to_string(quest.tokens) + " tokens";
  if (quest.money) out += " and $" + std::to_string(quest.money);
  if (quest.gear) out += " and a piece of gear";
  return out;
}

}  // namespace

bool Visitors::handles(const char* what) { return strcmp(what, "visit") == 0; }

const char* Visitors::act(const Shop::Player& player, JsonObjectConst in, uint32_t minute, Stores& stores,
                          Shop& shop, Report& report) {
  int choice = in["choice"].is<int>() ? in["choice"].as<int>() : -1;
  if (!in["visitor"].is<uint32_t>() || choice < 0 || choice > 1) return "bad_message";
  if (kind_ == kNobody || in["visitor"].as<uint32_t>() != id_) return "visitor_gone";
  int kind = kind_;
  if (choice == 0 && kind == kTrade) {
    const Trade& trade = kTrades[which_];
    const Goods& goods = trade.goods;
    if (!affordable(goods, stores)) return "cannot_afford";
    stores.wood += goods.wood;
    stores.food += goods.food;
    stores.money += goods.money;
    stores.materials += goods.materials;
    stores.tokens += goods.tokens;
    stores.gear += goods.gear;
    for (int i = goods.fish; i < 0; i++) stores.fish[cheapestFish(stores.fish, 0)]--;
    shop.addBait(goods.bait, goods.baits);
    report.journal.push_back(player.name + ": " + trade.result);
    report.news.push_back(report.journal.back());
  }
  if (choice == 0 && kind == kRumor) {
    report.journal.push_back(std::string(kGossips[which_]) + " told " + player.name + ": \"" + shop.tell(fish_, fact_) + "\"");
    report.news.push_back(report.journal.back());
  }
  if (choice == 0 && kind == kQuest) {
    quest_ = which_;
    done_ = 0;
    due_ = (minute + kQuestMinutes + 9) / 10 * 10;  // when a step ends
    report.journal.push_back(player.name + " took on a quest: " + kQuests[quest_].task + ".");
    report.news.push_back(report.journal.back());
  }
  kind_ = kNobody;
  return nullptr;
}

void Visitors::did(Report& report, Stores& stores) {
  if (quest_ < 0) return;
  const Quest& quest = kQuests[quest_];
  done_ += report.deeds[quest.deed];
  if (done_ < quest.count) return;
  quest_ = -1;
  stores.tokens += quest.tokens;
  stores.money += quest.money;
  stores.gear += quest.gear;
  report.journal.push_back(std::string("Quest done! ") + quest.who + " left " + rewardOf(quest) + ".");
  report.news.push_back(report.journal.back());
}

void Visitors::step(uint32_t seed, uint32_t number, const Moment& now, bool kitchen, const Shop& shop,
                    Report& report) {
  uint32_t end = now.minute + 10;
  if (quest_ >= 0 && end >= due_) quest_ = -1;
  if (kind_ != kNobody) {
    if (end >= leaves_) kind_ = kNobody;
    return;
  }
  Chance chance(seed, number, kVisitorLuck);
  if (now.night || chance.below(100) >= kVisitPercent) return;

  int roll = chance.below(100);
  // One quest at a time, and a rumor needs something still to learn.
  if (roll < 40 && quest_ < 0) {
    do {
      which_ = chance.below(kQuestCount);
    } while (which_ == lastQuest_ || (kQuests[which_].kitchen && !kitchen));
    lastQuest_ = which_;
    kind_ = kQuest;
  } else if (roll >= 70 && shop.unknown(chance, fish_, fact_)) {
    which_ = chance.below(kGossipCount);
    kind_ = kRumor;
  } else {
    do {
      which_ = chance.below(kTradeCount);
    } while (which_ == lastTrade_);
    lastTrade_ = which_;
    kind_ = kTrade;
  }
  id_++;
  leaves_ = end + kStayMinutes;
  const char* who = kind_ == kQuest ? kQuests[which_].who : kind_ == kTrade ? kTrades[which_].who : kGossips[which_];
  report.news.push_back(std::string(who) + " has stopped by the camp.");
}

void Visitors::describe(const Stores& stores, JsonObject out) const {
  if (quest_ >= 0) {
    const Quest& quest = kQuests[quest_];
    JsonObject entry = out["quest"].to<JsonObject>();
    entry["who"] = quest.who;
    entry["task"] = quest.task;
    entry["done"] = done_;
    entry["count"] = quest.count;
    entry["reward"] = rewardOf(quest);
    entry["due"] = due_;
  }
  if (kind_ == kNobody) return;
  JsonObject entry = out["visitor"].to<JsonObject>();
  entry["id"] = id_;
  entry["until"] = leaves_;
  entry["ok"] = true;
  if (kind_ == kRumor) {
    entry["who"] = kGossips[which_];
    entry["text"] = "I heard something about the fish in this lake. Want to know?";
    entry["label"] = "Listen";
  } else if (kind_ == kQuest) {
    const Quest& quest = kQuests[which_];
    entry["who"] = quest.who;
    entry["text"] = quest.text;
    entry["label"] = "We'll do it";
    entry["task"] = quest.task;
    entry["reward"] = rewardOf(quest);
  } else {
    const Trade& trade = kTrades[which_];
    const Goods& goods = trade.goods;
    entry["who"] = trade.who;
    entry["text"] = trade.text;
    entry["label"] = trade.label;
    entry["ok"] = affordable(goods, stores);
    // As in the camp's events, so the page can show it the same way.
    JsonObject cost = entry["goods"].to<JsonObject>();
    cost["wood"] = goods.wood;
    cost["food"] = goods.food;
    cost["money"] = goods.money;
    cost["fish"] = goods.fish;
    cost["materials"] = goods.materials;
    cost["tokens"] = goods.tokens;
    cost["gear"] = goods.gear;
    if (goods.baits) {
      cost["bait"] = goods.bait;
      cost["baits"] = goods.baits;
    }
  }
}

void Visitors::save(JsonObject out) const {
  out["kind"] = kind_;
  out["which"] = which_;
  out["id"] = id_;
  out["leaves"] = leaves_;
  out["fish"] = fish_;
  out["fact"] = fact_;
  out["lastTrade"] = lastTrade_;
  out["lastQuest"] = lastQuest_;
  out["quest"] = quest_;
  out["done"] = done_;
  out["due"] = due_;
}

// A trip from before there were visitors has had none. Anything that makes no
// sense is a visitor who has left.
void Visitors::restore(JsonObjectConst in) {
  *this = Visitors();
  id_ = in["id"] | 0u;
  lastTrade_ = in["lastTrade"] | -1;
  lastQuest_ = in["lastQuest"] | -1;
  int quest = in["quest"] | -1;
  if (quest >= 0 && quest < kQuestCount) quest_ = quest;
  done_ = std::max(0, in["done"] | 0);
  due_ = in["due"] | 0u;
  int kind = in["kind"] | 0, which = in["which"] | -1, fish = in["fish"] | -1, fact = in["fact"] | -1;
  int limit = kind == kRumor ? kGossipCount : kind == kTrade ? kTradeCount : kind == kQuest ? kQuestCount : 0;
  if (which < 0 || which >= limit || fish < 0 || fish >= kFish || fact < 0 || fact >= kFacts) return;
  kind_ = kind;
  which_ = which;
  fish_ = fish;
  fact_ = fact;
  leaves_ = in["leaves"] | 0u;
}
