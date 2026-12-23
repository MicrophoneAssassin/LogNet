# Bobtown

Part of the [roadmap](../PLAN.md). Three larger games that share one world for the length of a trip: a tackle shop, a camp that runs while everyone is away, and a dungeon. All three are built. Numbers are starting guesses to tune by playing.

## A day in Bobtown

What it should feel like, and the test for any new idea: does it make one of these moments better?

- **Morning, two minutes.** Over coffee, Ann opens Camp. "While you were away" says the wood is in, the shop sold nine perch, and a raccoon got two trout. She collects, sends her camper foraging and puts the phone away.
- **Afternoon, ten minutes.** Ben fishes the deep water for an order due by nightfall, and lands a pike that knocks Ann off the record board. The money buys a better rod.
- **Evening, half an hour.** They cook a meal and take a party into the woods. The scout sees the trap and has to say so out loud. They bank their loot at a campfire, argue about going on, and go on.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Worlds | One shared world per trip, with "archive and start new trip" in Config | Simpler than save slots, and everyone at camp plays in the same one |
| In the hub | Its own `Bobtown` folder in the main Start menu, not in Arcade | It is one place with several parts, and two of them have no table |
| Links between games | Bonuses only | Each game must be fun alone, never a chore for another |
| Trip length | Tuned for a weekend | The usual trip. A longer one keeps going, but most things are built by Sunday |
| One person | Everything can be done alone, with bots in the dungeon | Someone is always asleep or out on the lake |
| Shop | One shared shop | Playing together; the record board supplies the rivalry |
| Dungeon | A party RPG with dice, not cards | The game queue already has plenty of cards |
| Dungeon length | 30-minute delves with characters that last all trip | Fits one sitting and still builds up |
| Co-op expedition | Folded into the dungeon | They had become nearly the same game |
| Day and night | A short cycle of its own, not the real time of day | A long evening sees both, and it needs nothing from the phones |
| Between trips | Only a trophy shelf, old journals and records carry over | Some history, without an advantage in the next trip |
| Time away | Worked out in fixed steps of trip time | Covers power cuts too, and gives the same result however it is caught up |
| Trust | Check that actions are possible, not that players are honest | Everyone is a friend at the same table, and cheat-proofing costs a lot |

## How it fits together

Every link is a bonus, so each game has its own way to do everything:

| Game | Gives | Bonus from the others | Without them |
|---|---|---|---|
| Tackle shop | Fish, money | Camp wood makes upgrades cheaper; foraged bait attracts rarer fish | Upgrades cost only money, and the shop sells itself basic bait |
| Camp | Wood, foraged food, meals | Fish make better meals; money hurries a job; rare materials add trim to a building | Buildings need only wood, and simple meals only foraged food |
| Dungeon | Rare materials, gear | A meal strengthens the next delve | Delves are balanced for a party with no meal |
| Other LogNet games | A few arcade tokens | None | They don't know Bobtown exists |

## Pacing

Designed for a weekend, Friday evening to Sunday midday: about 40 hours of trip time and two nights away. One or two people play an hour or two a day.

- **First ten minutes:** a catch, a sale and a first job that finishes within ten minutes. No tutorial, just one hint at a time on the page.
- **Friday night:** the first upgrade, the first building and a won delve. The kitchen comes early, so its meals matter for the rest of the trip.
- **Saturday:** most of the upgrades and buildings, and a second and third delve.
- **Sunday morning:** the last building and one more delve. Upgrades come in small steps, so a lighter weekend still ends with something finished.
- **A longer trip** carries on with records, bigger orders, and paint and signs for show, so money is never useless.

A test, `test_pacing_of_a_weekend` in `test/test_shop`, plays scripted trips of light, normal and heavy play in under a second and prints when each upgrade arrives. Tune prices against that instead of by feel. To see the table: `.pio/tests/shop/test/program.exe`, after running the suite.

`test_pacing_of_a_weekend` in `test/test_camp` does the same for buildings, with one or two people. Two finish the last on Saturday evening; one person alone gets the woodshed, kitchen and smokehouse, and needs more playing or money for the workshop.

## Shared world

Built first, because all three games stand on it.

- **Where it lives:** its own part of `core/`, saved apart from any table, as Notes and Settings are. A table clears when the last person leaves, so nothing lasting may be kept there.
- **Contents:** the trip clock, shared stores (money, wood, food, fish, materials, tokens), and each game's lasting state.
- **Who can act:** anyone connected. The shop and camp have no seats or turns, so they are pages of the world and not tables. The dungeon uses a normal table of 2 to 4 seats, and bots can fill it.
- **Two people at once:** the server checks each action against the current stores. If the last plank is gone, the second tap gets a plain message and changes nothing. There is no version check as at a table, since any change by anyone would reject everyone else's taps.
- **Double taps:** an action names the result it wants, such as "rod to level 2" rather than "upgrade the rod", so a repeat does nothing. Buttons for things that can be bought twice wait for the reply.
- **Shared spending:** anyone can spend, and anything above a small price is confirmed first and goes in the journal with a name.
- **Messages:** every phone on a Bobtown page gets the small shared part (time, weather, stores). The rest goes only to phones with that page open, as rooms do now.
- **New trip:** confirmed first, since it affects everyone. Old journals (the last 3 trips) and records are kept to read, and one trophy joins the shelf; the rest starts over. It also ends any delve in progress, and says so.

### Saving

Every save rewrites its whole file, and writing flash can hold up the board, so what changes often must stay small. Aim for these, and time them on a board in phase 4:

| File | Holds | Written | Limit |
|---|---|---|---|
| `world` | Clock, stores, shop, camp, characters: anything that must change together | After each action | 12 KB |
| `journal_0` to `journal_3` | 50 entries each, oldest file reused | When an entry is added | 6 KB each |
| `shelf`, `past_0` to `past_2` | The trophy shelf, and each old trip's journal and records | On a new trip | 80 KB in all |

- A cast is not saved until it is over. A power cut loses the bite but not the bait.
- A power cut between two files may lose a journal line, never goods or money. A new trip changes several files, so it saves what it is up to in `world` first and finishes after a restart.
- Each save carries its own format number, and an older format must still load. An update halfway through a trip can't cost anyone their camp.
- Saves hold places in lists, such as fish 3 or quest 5. So never reorder or remove an entry of a list in `core/world`, or a dungeon class: only add at the end. `test/test_saves` checks this, and that real saves in `test/saves` still load. Add a folder there for each release that people play: copy one simulator or board trip's files, with made-up tokens and names.
- A `world` that can't be read, such as one from newer firmware, is left alone. Bobtown stays shut until firmware that can read it is back, or someone chooses "Set aside" in Config, which copies it to `world_bad` and starts a new trip. Any other save that can't be read is copied to `<name>_bad` before it is written over.

### Catching up

Customers, jobs, weather and events advance in steps of 10 minutes of trip time, whether anyone is watching or not. After 12 hours away, the board runs 72 steps at once.

- Each step's luck comes from the trip's saved seed and the step's number. One long catch-up then matches many short ones, which a test can check, and pulling the plug can't reroll a raccoon.
- Routine results are added up into one line, such as "sold 9 perch", so a night away doesn't fill the journal.
- Each phone has its own "While you were away", from the trip time it was last seen.

### Rewards from tables

A table and the world are saved separately, so a power cut can land between the two:

1. The game reports a reward. The room gives it a random id and saves it with the table. Nothing is paid until that save works.
2. The world pays it and saves the id along with the new totals.
3. The room forgets the reward. After a restart, the room offers any it still holds, and the world ignores ids it has already paid.

If an update makes the table's game unreadable, the table still keeps its seats and pays what it owes.

The world keeps the last 32 ids. Each reward also names its trip, so one left over from the last trip is dropped.

## Day and night

A Bobtown day lasts 100 minutes of trip time: 65 of day, then 35 of night. It is worked out from the trip clock, so there is nothing more to save, and it moves on while everyone is away. Because 100 minutes doesn't divide evenly into 24 hours, people who play at the same time each evening don't always get the same part of it: it shifts by 40 minutes a day.

- **Everywhere:** the pages look different at night, and show how long until it changes. Night Mode is separate and still covers everything, so night is also marked with a word and a moon.
- **Weather:** one kind per Bobtown day, from the trip's seed, with tomorrow's shown as a forecast. Planning around it is part of the fun.
- **Shop:** some fish only bite at night, and customers mostly come by day.
- **Camp:** jobs run at the same speed around the clock, but events differ. Raccoons come at night.
- **Dungeon:** a delve is day or night from start to finish, set when it begins. Night is harder and pays better.

## Trophy shelf

Starting a new trip lets whoever confirms it pick one trophy from that trip, such as the biggest fish or a boss kill. It goes on a shelf at camp with the trip's date and the names of who earned it. Trophies are for show and give no bonus. The shelf is saved apart from the world, so a new trip can't erase it, and holds the last 20. The date comes from the phone that confirms.

## Start menu

`Bobtown` is a folder in the main Start menu, beside `Arcade`. Tapping it opens a list of `Tackle Shop`, `Camp`, `Dungeon` and `Journal`. Each appears once it is built, and the folder arrives with the first one. The [camp utilities](utilities.md) can use the same folder support.

The dungeon's table stays out of the Arcade list, but still shows in the Task Manager and as "Your turn" on the taskbar.

## Look

Bobtown has its own UI, like every game, and should feel like a place rather than a set of windows. Its pages use no hub panels.

- **Getting around:** one row of signs on a wooden beam, which stays at the top: Lake, Shop, Book, Camp, Woods and Journal. They are listed in `PLACES` in `web/world/town.js`.
- **The sky** is on every page: the sun and moon cross it with the trip clock, it turns orange near dusk and dawn, and it shows the weather. The time, forecast and money hang from the beam.
- **Lake:** cut open like an aquarium. Tapping the water picks the spot and depth together. A fish swims there once both are known, so what people learn shows up where they need it.
- **Reeling** takes over the page. The reel must stay in the same place when the fish bites, and in reach on a short phone.
- **Shop:** orders pinned to a board, fish on ice and upgrades on a pegboard. **Book:** a card for each fish. **Journal:** a diary.
- **Camp:** a clearing on the lake's near shore. Everyone's campers are in it, at the woodshed, by the water, beside the building they work on or around the fire. Yours has a mark over it.
- **Drawings** are in `web/world/art.js`, and the woods' in `beasts.js`. Their colors are at the top of `web/world/town.css`, set for day, night and Night Mode. Depth comes from see-through shade and light laid over flat colors (`c-shade` and `c-light`), so new drawings need no colors of their own. Fades need an id that no other drawing uses. Movement stops for people who ask their phone for less of it.

## Trip clock

The board has no battery clock, so it can't tell how long it was unplugged. Phones can: each sends its own time when it connects.

- **While running:** trip time follows the board's uptime. It is saved with every world change, and at least every 10 minutes.
- **On connecting:** the board stores the difference between that phone's clock and trip time. Only the difference matters, so a phone that is consistently wrong still works. The time sent is UTC, so changing time zones does no harm. It keeps the 16 phones seen most recently.
- **After a restart:** trip time resumes from the last save. The first phone with a difference stored before the restart settles the gap: its time now, minus its stored difference, minus trip time so far. This happens once per restart, and before that phone's difference is replaced.
- **New phones** have no stored difference, so they can't settle the gap. It waits for a phone the board knows, and play carries on meanwhile. When the gap is settled, take the credited time off every difference stored since the restart, or those phones would come up short after the next one.
- **Never backwards:** a negative gap counts as zero.
- **Capped at 12 hours,** in case a phone's clock was changed. When the cap cuts a gap short, forget every stored difference and take new ones from the phones connected now. The part cut off is then never counted later, and one phone with a wrong clock can't upset the others' differences.

Required tests:

- A restart after a one-hour gap credits one hour, and a second phone connecting adds nothing.
- A phone that is always three days wrong gives the right gap.
- A new phone gives no gap, and a known phone connecting later still does, without counting the time since the restart twice.
- That new phone then gives the right gap by itself after a second restart.
- A clock set back gives zero. One set a year ahead gives 12 hours, and a phone with the right time still gives the right gap after the next restart, if it connected in between.
- Two capped gaps in a row are each counted once.
- Trip time keeps going when the board's millisecond counter wraps, at about 49 days.

## Tackle shop

Fish the lake and run the shop together. The catch and the till are both shared.

**The loop:** check the orders and forecast, choose where and how to fish, land it, then decide: fill an order, put it on the shelf, or keep it for the kitchen. Spend the money on reaching better fish.

- **Casting:** pick a spot, depth and bait. Each fish has a few likes, such as "deep, at night, hates rain", and the page fills in what the players have learned. Working out the last few fish is the long game.
- **Reeling:** hold to reel, let go when the fish runs, and keep the line out of the red for 10 to 20 seconds. Bigger fish run more. The line's strain shows as length and a word, not only a color.
- **Fair on any phone:** the server picks the fish and its size at the cast, and the phone runs the reeling and reports "landed" or "got away". Wi-Fi delay then doesn't matter. Each cast pays once. If the phone sleeps, the fish gets away. An "easy reel" setting on each phone has no penalty.
- **Shop:** set each price to low, fair or high, which trades speed for profit. Customers keep buying while everyone is away, until the stock runs out.
- **Orders:** three on the board at a time, such as "three perch by nightfall", paying well above the shelf price. A missed one just goes away. An order due sooner than 8 hours is only posted while someone is there.
- **Upgrades:** better rods, a bigger stockroom, a boat that reaches deeper water.
- **Record board:** the biggest of each fish and who caught it. Beating someone's record tells everyone in Bobtown.
- **First version:** one lake with 4 spots, 12 fish, 5 baits, orders, and the record board.

## Camp

Numbers are in `core/world/camp.cpp`. Three choices made while building it:

- **Meals** are cooked and kept until someone picks one for a delve, on the dungeon's page.
- **Trim** is for show: materials from the dungeon decorate a finished building, once each, for 4, 6, 8 and 10. Bots bring home about 10 a delve, so three delves pay for all four.
- **The workshop** is how camp wood makes shop upgrades cheaper: once it is built, wood pays up to a quarter of each.

Two minutes at a time: collect, queue jobs, leave, and come back to find something has happened.

**The loop:** read what happened, collect, and pick the next job to suit how long you will be gone.

- **Jobs:** each player has one camper, who does one job at a time: chopping, foraging or building. Each comes in a short, medium or overnight length (about 10 minutes, 2 hours and 8 hours). Short ones pay more per hour, so checking in is worth it, but sleeping costs little.
- **Storage** has a limit, which is what ends the gains from a long absence. It should hold about one night's work. Anyone can collect for everyone.
- **Buildings:** woodshed, smokehouse, kitchen, workshop. Each does something new, and changes the picture of the camp. The largest go faster with two campers, but one person can finish any of them.
- **Kitchen:** a building, not a separate game. It turns fish and foraged food into meals, each with a different bonus for the next delve.
- **Events** mostly offer a choice, such as "a raccoon is at the smokehouse: chase it, or leave out a perch?" If nobody answers, a mild default happens.
- **Setbacks are mild:** a raccoon takes some fish or rain slows a job. Nothing built is ever lost, and nobody is punished for sleeping.
- **First version:** four buildings, three jobs, six meals and about 15 events.

## Dungeon

A party RPG for 2 to 4, set in the haunted woods past the edge of camp.

**The loop:** pick a path, get through the room, and at each campfire choose: bank the loot and go home, or go deeper with what's left.

### A delve

About 8 rooms and a boss, with a campfire after every third room:

| Part | How many | Time |
|---|---|---|
| Fights | 4, of 3 or 4 rounds | 12 min |
| Traps, locked doors, events | 4 | 6 min |
| Campfires and choosing paths | 2 fires | 5 min |
| Boss | 1 | 5 min |

- **Combat:** in rounds, with a front and a back row instead of a grid. Enemies show what they are about to do, everyone picks an action at once, then the round plays out. Picks are shown to the party and can be changed until the last one is in, so people can plan together.
- **Dice:** attacks and skill checks are visible rolls, using `web/games/dice.js`. The core does the rolling. Each hero has one reroll per fight, so bad luck is also a decision.
- **Exploring:** a random map, one room at a time, with traps, locked doors and events. Each path shows a hint of what's there. Everyone picks one; if the party is split, the two sides roll for it, since two players would tie half the time. Bots don't vote.
- **Private finds:** only the scout is shown a trap, and only the mage can read the runes, so people have to talk. A bot scout or mage says what it sees. With none in the party, there is a harder roll instead, never a dead end.
- **Going down:** a hero with no health is out until the fight ends, then gets up with a little. The delve is lost when everyone is down.
- **Losing** ends the delve and its unbanked loot. Characters, levels and gear stay.
- **Leaving early:** campfires are where loot is banked. If the table empties, the delve is over and only what was banked is kept. If everyone just puts their phones away, the table waits, as every LogNet game does.

Choices made while building the rules, in `core/games/dungeon.cpp`. Numbers are in `core/games/dungeon_tables.h`:

- **Dice are rolled first.** Everyone sees their die at the start of a round, then picks an action to suit it or spends the reroll.
- **The fire is a real choice.** Going home keeps all the loot. Going deeper banks half, and the rest is lost if the party falls.
- **Paths come in pairs of the same sort:** two fights, or two other rooms. No choice of path can dodge the fighting.
- **Enemies grow with the party's level,** so a delve stays a contest all trip.
- **Traps and events never knock anyone out.** Only fights do.
- **A cleave or blast hits two enemies,** the weakest in reach. Hitting all of them made mages and fighters stronger the bigger the party.

`test/test_dungeon_balance` plays every mix of classes at every level. To see its tables, run `.pio/tests/dungeon_balance/test/program.exe` after the suite. When it was last tuned, a fight took 3 to 4 rounds and the boss 5 or 6.

Choices made while building the page, in `web/world/dungeon.js`:

- **A full table waits for "Into the woods",** unlike other tables, as there are a class and a meal to pick.
- **The meal is eaten when the delve starts,** even if the party leaves at once.
- **Materials** trim the camp's buildings, and some visitors trade for them.
- **The first party to beat the bear** on a trip goes on the list of trophies.

`test/test_delve` plays delves through the hub and cuts the power at every save of each step that pays anything.

### Characters

Each player picks a class, then gains levels, skills and gear that last all trip. Fighter, scout and mage in the first version, with no healer needed: campfires and meals heal.

- **They live in the world,** under the player's token, with the name shown. The table gets a copy when a delve starts, and what is earned goes back as rewards. Gear can't be changed during a delve.
- **Lost or new phone:** the new phone takes over the character on the dungeon's page, confirmed. If it already had one, the two swap. The token is the only link to its owner, so without this a dead phone would take the character with it.
- **Late joiners** start one level below the highest character, so nobody is left behind.
- **Bots are hired hands:** at the party's average level, in a class it lacks, and earning nothing. Whoever takes over a hired hand's seat plays that hand until the delve ends, and still shares the materials.

**First version:** three classes, 5 levels, about one per won delve, one dungeon, 10 enemies and one boss. Bot parties playing thousands of delves in the tests help with balance. Aim for bots winning about 60% of delves at the expected level, with every class and pair of classes within 10 points of that.

## Linking extras

- **Trip journal:** records catches, boss kills and buildings by itself. "While you were away" is its front page. At the end of a trip it is a keepsake.
- **Arcade tokens:** finishing any other LogNet game earns the camp 2, or 3 with two or more people at the table. At most 8 a Bobtown day, or bot games become a way to farm them. A game that is cleared halfway, or that only bots finish, earns nothing. They buy eight decorations at the camp's prize counter, only for show. Prices are in `core/world/prizes.cpp`.
- **Visitors:** by day, a traveler stops at camp for up to 5 hours, one at a time, with a rumor, a trade or a quest. They are in `core/world/visitors.cpp`.
  - A **rumor** writes one unknown fact in the book, only about fish someone has landed.
  - A **trade** is a single swap. Two of the six take materials from the dungeon.
  - A **quest** asks for something at the lake, shop, camp or dungeon. Once taken on it runs for 12 hours, one at a time, counts what everybody does and pays by itself.
  - Ignoring a visitor or running out of time costs nothing.

That is all of Bobtown. New ideas go into one of these before becoming a fourth game.

## After the first versions

Agreed, but none of these hold up a first version. Add each once its game has been played.

- **Shop:** a rival shop across the lake that competes on prices, junk catches that turn out to be dungeon keys, and a mystery fish that whoever lands it first gets to name.
- **Camp:** a dog that finds things and likes being petted, and a campfire where each player adds a line to a story kept in the journal.
- **Dungeon:** the ghosts of the last party that lost, and a giant raccoon boss, the same one that steals the camp's fish.

The raccoon could tie a trip together: tracks at camp, a torn net at the shop, a rumor from a visitor, then the boss, whose den holds everything it stole. Worth planning for when writing the camp's events.

Keys follow the bonuses-only rule: they open extra rooms, never the way forward. Fish names and story lines are typed by players, so limit their length and always show them as plain text, as Notes does.

## Build order

Each step is playable or testable by itself. Times are rough guesses at Claude's working time, about 1.5 to 2 hours in all, and leave out playtesting.

- [x] **1. Shared world (10-15 min).** Save, trip clock, steps, stores, day and night, weather, a plain journal, and the Start menu folder.
  Done when: the clock tests pass, and one 12-hour catch-up gives the same world as 72 single steps.
- [x] **2. Tackle shop (15-25 min).** Fish and customer rules, reeling, orders, upgrades, record board.
  Done when: two tabs fish and sell in one shop, a restart loses nothing but a cast, and the scripted trips reach each upgrade about when "Pacing" says.
- [ ] **Stop and play.** Is landing a fish fun ten times in a row? Fix that before going on, since nothing later will.
- [x] **3. Camp and kitchen (15-20 min).** Jobs, buildings, meals, events, and new trip in Config with the trophy shelf.
  Done when: scripted weekends, and one full week, never get stuck, a player who sleeps 8 hours loses nothing built, and a new trip survives a power cut at every save.
- [x] **4a. Dungeon rules (15-25 min).** Combat, classes, maps and a bot, with no page yet.
  Done when: bot parties hit the balance targets above.
- [x] **4b. Dungeon table (20-30 min).** The page, picking together, private finds, characters and rewards.
  Done when: a delve plays through against bots and in two tabs, and a power cut before every step never loses or doubles a reward.
- [x] **5. Arcade tokens and visitors (10-15 min).** Rewards from other games, daily limit, visitor quests.
  Done when: every existing game pays its tokens once, and its own tests still pass unchanged.
- [ ] **6. The additions above,** not estimated yet.

Build steps 1 and 2 together. The shop is fun alone, and it tries out the shared world before the camp and dungeon rely on it. The dungeon is the biggest risk, so it waits until the rest has proved itself, and its rules are balanced before any time goes into its page. None of this needs the boards, except timing the saves.

If it grows too big, cut in this order: visitors, weather, private finds, a third of the events and enemies. Keep the reeling, "While you were away" and the campfire choice, which are the heart of the three games.

## Changes to existing code

`Saved` already handles safe saving, Notes is a working example of shared state without a table, and tables, bots, private views and dice are ready for the dungeon. Step 1 gave phones a way to send their time, follow a page of the world and load it when first opened. Step 4b taught a table who sits at it (`Game::prepare()`), and to hold a reward until the world has saved it. Step 5 let every other table earn tokens without its game knowing: the hub gives `Room` a `Prize`, which is asked once the game is over, and the reward goes through `World::pay()` like the dungeon's.

## Checking it

- **Slow jobs:** `sim/host.py --speed 20` already runs time faster, but a night still takes 24 minutes. The simulator can jump ahead instead: `curl -X POST "http://localhost:8045/skip?hours=8"`. Phones' clocks don't speed up, so test the trip clock in the native tests instead.
- **Page checks:** `tools/try_games.py` plays a table to its end, but the shop and camp never end. So `uv run python tools/try_games.py shop camp dungeon journal` has two tabs use them at random for a day and a half of trip time, with the same checks, and fails if nobody lands or sells a fish, no camper finishes a job or building, or no delve ends.
- **Page size:** `tools/try_games.py` allows more for all of `web/world` than the 32 KB per game. All of it is allowed 224 KB (128 KB before the dungeon, 160 KB before the drawings got their shading), much of that drawings; the web partition has about 9 MB.

## Still open

- [ ] How many people usually play. "Pacing" assumes one or two.
- [ ] Who Bob is. If he has gone fishing and left the shop to the players, his notes could be the hints.
- [ ] On real phones, once the boards arrive: how reeling feels, how long a `world` save takes, and the trip clock after a power cut.
