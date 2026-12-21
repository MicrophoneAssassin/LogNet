# Bobtown

Part of the [roadmap](../PLAN.md). Three larger games that share one world for the length of a trip: a tackle shop, a camp that runs while everyone is away, and a dungeon. This is a design, and nothing is built or scheduled yet. Numbers are starting guesses to tune by playing.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Worlds | One shared world per trip, with "archive and start new trip" in Config | Simpler than save slots, and everyone at camp plays in the same one |
| In the hub | Its own `Bobtown` folder in the main Start menu, not in Arcade | It is one place with several parts, and two of them have no table |
| Links between games | Bonuses only | Each game must be fun alone, never a chore for another |
| Shop | One shared shop | Playing together; the record board supplies the rivalry |
| Dungeon | A party RPG with dice, not cards | The game queue already has plenty of cards |
| Dungeon length | 30-minute delves with characters that last all trip | Fits one sitting and still builds up |
| Co-op expedition | Folded into the dungeon | They had become nearly the same game |
| Day and night | A short cycle of its own, not the real time of day | Everyone sees both in one evening, and it needs nothing from the phones |
| Between trips | Only a trophy shelf, the old journal and records carry over | Some history, without an advantage in the next trip |
| Time away | Worked out when someone returns | No constant simulation, and it covers power cuts too |

## How it fits together

| Game | Gives | Uses |
|---|---|---|
| Tackle shop | Fish, money | Wood for repairs, bait foraged at camp |
| Camp | Wood, foraged food, meals | Fish, money, rare materials |
| Dungeon | Rare materials, gear | Meals, for a bonus on the next delve |
| Any other LogNet game | A few arcade tokens | Nothing |

## Shared world

Built first, because all three games stand on it.

- **Where it lives:** its own part of `core/`, saved apart from any table, as Notes and Settings are. A table clears when the last person leaves, so nothing lasting may be kept there.
- **Contents:** the trip clock, shared stores (money, wood, food, fish, materials, tokens), and each game's lasting state.
- **Who can act:** anyone connected. The shop and camp have no seats or turns, so they are pages of the world and not tables. The dungeon uses a normal table of 2 to 4 seats, and bots can fill it.
- **Two people at once:** the server checks each action against the current stores. If the last plank is gone, the second tap gets a plain message and changes nothing.
- **Rewards from tables:** a table and the world are saved separately, so a power cut can land between the two. Each reward carries an id, and the world remembers recent ones and pays each only once.
- **New trip:** confirmed first, since it affects everyone. The old journal and records are kept to read, and one trophy joins the shelf; the rest starts over.
- **Size:** the saves partition is 1 MB for everything. Aim for under 32 KB for the world, and cap the journal.

## Day and night

A Bobtown day lasts 100 minutes of trip time: 65 of day, then 35 of night. It is worked out from the trip clock, so there is nothing more to save, and it moves on while everyone is away. Because 100 minutes doesn't divide evenly into 24 hours, people who play at the same time each evening don't always get the same part of it.

- **Everywhere:** the pages look different at night, and show how long until it changes. Night Mode is separate and still covers everything.
- **Shop:** some fish only bite at night, and customers mostly come by day.
- **Camp:** jobs run at the same speed around the clock, but events differ. Raccoons come at night.
- **Dungeon:** a delve is day or night from start to finish, set when it begins. Night is harder and pays better.

## Trophy shelf

Starting a new trip lets whoever confirms it pick one trophy from that trip, such as the biggest fish or a boss kill. It goes on a shelf at camp with the trip's date and the names of who earned it. Trophies are for show and give no bonus. The shelf is saved apart from the world, so a new trip can't erase it, and holds the last 20. The date comes from the phone that confirms.

## Start menu

`Bobtown` is a folder in the main Start menu, beside `Arcade`. Tapping it opens a list of `Tackle Shop`, `Camp`, `Dungeon` and `Journal`. Each appears once it is built, and the folder arrives with the first one. The Start menu has no folders today, so this adds them.

## Trip clock

The board has no battery clock, so it can't tell how long it was unplugged. Phones can: each sends its own time when it connects.

- **While running:** trip time follows the board's uptime. It is saved with every world change, and at least every 10 minutes.
- **On connecting:** the board stores the difference between that phone's clock and trip time. Only the difference matters, so a phone that is consistently wrong still works. The time sent is UTC, so changing time zones does no harm.
- **After a restart:** trip time resumes from the last save. The first phone with a stored difference settles the gap: its time now, minus its stored difference, minus trip time so far. This happens once per restart.
- **New phones** have no stored difference, so they can't settle the gap. It waits for a phone the board knows, and play carries on meanwhile.
- **Never backwards:** a negative gap counts as zero.
- **Capped at 12 hours,** in case a phone's clock was changed. When the cap cuts a gap short, move every stored difference by the amount cut, or the next restart would count it again.

Required tests:

- A restart after a one-hour gap credits one hour, and a second phone connecting adds nothing.
- A phone that is always three days wrong gives the right gap.
- A new phone gives no gap, and a known phone connecting later still does, without counting the time since the restart twice.
- A clock set back gives zero. One set a year ahead gives 12 hours.
- Two capped gaps in a row are each counted once.
- Trip time keeps going when the board's millisecond counter wraps, at about 49 days.

## Tackle shop

Fish the lake and run the shop together. The catch and the till are both shared.

- **Fishing:** pick a spot, depth and bait, cast, then play a short timing game when something bites. The server picks the fish; the timing game runs on the phone, so Wi-Fi delay doesn't matter. Weather and Bobtown's time of day change what bites.
- **Shop:** set prices, stock bait and gear, and fill orders such as "three perch by nightfall". Customers keep buying while everyone is away, until the stock runs out.
- **Upgrades:** better rods, a bigger stockroom, a boat that reaches deeper water.
- **Record board:** the biggest of each fish and who caught it.
- **First version:** one lake, 12 fish, 5 baits, orders, and the record board.

## Camp

Two minutes at a time: collect, queue jobs, leave, and come back to find something has happened.

- **Jobs:** chopping, foraging and building take hours of trip time. Storage has a limit, which is what ends the gains from a long absence.
- **Buildings:** woodshed, smokehouse, kitchen, workshop. The largest need work from two people.
- **Kitchen:** a building, not a separate game. It turns fish and foraged food into meals, each with a bonus for the next delve.
- **Setbacks are mild:** a raccoon takes some fish or rain slows a job. Nothing built is ever lost, and nobody is punished for sleeping.
- **First version:** four buildings, three jobs, six meals and about 15 events.

## Dungeon

A party RPG for 2 to 4, set in the haunted woods past the edge of camp.

- **Characters:** each player picks a class, then gains levels, skills and gear that last all trip.
- **Combat:** in rounds, with a front and a back row instead of a grid. Enemies show what they are about to do, everyone picks an action at once, then the round plays out.
- **Dice:** attacks and skill checks are visible rolls, using `web/games/dice.js`. The core does the rolling.
- **Exploring:** a random map, one room at a time, with traps, locked doors and events. The party votes on the way.
- **Private finds:** only the scout is shown a trap, and only the mage can read the runes, so people have to talk.
- **Losing** ends the delve and its unbanked loot. Characters, levels and gear stay.
- **Leaving early:** campfires in the dungeon are where loot is banked. If the table empties, the delve ends there.
- **First version:** three classes, one dungeon, 10 enemies and one boss. Bot parties playing thousands of delves in the tests help with balance.

## Linking extras

- **Trip journal:** records catches, boss kills and buildings by itself. "While you were away" is its front page. At the end of a trip it is a keepsake.
- **Arcade tokens:** finishing any other LogNet game earns a few for the camp. Limit how many a day, or bot games become a way to farm them.
- **Visitors:** travelers bring a rumor, a trade or a quest that points at one of the games.

That is all of Bobtown. New ideas go into one of these before becoming a fourth game.

## After the first versions

Agreed, but none of these hold up a first version. Add each once its game has been played.

- **Shop:** a rival shop across the lake that competes on prices, junk catches that turn out to be dungeon keys, and a mystery fish that whoever lands it first gets to name.
- **Camp:** a dog that finds things and likes being petted, and a campfire where each player adds a line to a story kept in the journal.
- **Dungeon:** the ghosts of the last party that lost, and a giant raccoon boss, the same one that steals the camp's fish.

Keys follow the bonuses-only rule: they open extra rooms, never the way forward. Fish names and story lines are typed by players, so limit their length and always show them as plain text, as Notes does.

## Build order

Each step is playable or testable by itself. Times are rough guesses at Claude's working time, 3 to 4 hours in all, and leave out playtesting.

- [ ] 1. Shared world (20-30 min): save, trip clock and its tests, day and night, stores, journal, new trip in Config with the trophy shelf, and the Start menu folder
- [ ] 2. Tackle shop (35-50 min): fish and customer rules, timing game, orders, upgrades, record board
- [ ] 3. Camp and kitchen (30-45 min): timed jobs, buildings, meals, events
- [ ] 4. Dungeon (75-100 min): classes, combat, random maps, votes, private finds, a bot, balance runs
- [ ] 5. Arcade tokens and visitors (15-25 min): rewards from other games, daily limit, visitor quests
- [ ] 6. The additions above, not estimated yet

Build steps 1 and 2 together, then stop and play. The shop is fun alone, and it tries out the shared world before the camp and dungeon rely on it. The dungeon is the biggest risk, so it waits until the rest has proved itself. None of this needs the boards.

## Changes to existing code

`Saved` already handles safe saving, Notes is a working example of shared state without a table, and tables, bots, private views and dice are ready for the dungeon. These need to change:

- **Clock (step 1):** phones don't send their time, so `hello` needs it.
- **Rewards (step 4):** a table can't tell the hub that something was earned. The dungeon and the arcade tokens both need that.
- **Picking at once (step 4):** `Room::act` rejects any move based on an older version, and every accepted move raises the version. Two people choosing together would clash, so combat picks need a looser check, such as the round number.

## Still open

- [ ] Page size: these won't fit the 32 KB limit per game, which `tools/try_games.py` enforces. 64 KB each is a first guess; the web partition has about 9 MB.
- [ ] Page checks: `tools/try_games.py` plays a table to its end, but the shop and camp never end, so they need their own check.
- [ ] Testing slow jobs: the simulator needs a way to speed up trip time.
- [ ] On real phones, once the boards arrive: the timing game, and the trip clock after a power cut.
