# LogNet handheld game list

Part of the [roadmap](../PLAN.md). Candidate games for two handhelds (the Anbernic RG405M and RG40XXH) playing each other over the LogNet Wi-Fi with RetroArch netplay. This is the retro counterpart to [games.md](games.md). LogNet doesn't run or serve any of these: it only provides the network, and the netplay card in the hub explains the steps.

Bring your own ROMs, dumped from cartridges you own. None go in this repo.

Scores run from 1 (low) to 5 (high):

- **Fun** is for two players at a camp table.
- **Lag** is how forgiving the game is of netplay delay. 5 means turn-based or slow, so it feels the same as local play. 1 means frame-perfect timing, where a late input is noticeable.

Ranking is roughly fun, then lag. Within each system the list is a suggested order for testing in phase 5.

- ☐ means untested on the handhelds, ☑ means tested and working.
- **Players** is how many people play at once on one console. Netplay with two handhelds means 2, so 3-4 player games only count here for their 2 player mode.
- Titles marked **(alt)** have 2 player turns that alternate rather than playing together, so one person waits.

## How netplay works here

RetroArch netplay runs the same game on both handhelds and passes only the button presses between them. This has some consequences:

- Both handhelds need the **same core, same core version and the same ROM file**. A different dump of the same game fails to sync.
- A game works if it has a real second controller on one console: NES and SNES do. A single GBA has only one set of buttons, so a second player in a GBA game comes from the link cable instead. See the GBA section.
- The core must support save states, since netplay uses them to catch up and roll back. Cores for NES and SNES do. Games with extra chips (SuperFX, SA-1) are heavier and more likely to stutter.
- Wi-Fi quality matters more than the game. Handheld-to-handheld traffic crosses the ESP32, so it shares the 2.4 GHz channel with phones. The overnight and range tests in phase 5 should include a netplay session.
- The host is whichever handheld starts the session. Its address is its own, not `192.168.4.1`.

## Suggested cores

Check these on the handhelds in phase 5. The menu names differ between the Android and MuOS builds of RetroArch.

| System | Core | Notes |
|---|---|---|
| NES | FCEUmm | Light, deterministic, fine on both handhelds |
| SNES | Snes9x | Current version, not the old 2002/2005 cores |
| GBA | gpSP | Emulates the Wireless Adapter, which works with supported games only. See below |
| GBA (fallback) | mGBA | Accurate and well supported, but check how it handles link play over netplay |

## NES

All of these suit FCEUmm. The console is simple, so lag is rarely a problem.

| # | | Game | Players | Fun | Lag | Notes |
|--:|---|---|---|:-:|:-:|---|
| 1 | ☐ | Super C | 2 co-op | 5 | 3 | Contra's sequel, same gameplay |
| 2 | ☐ | Contra | 2 co-op | 5 | 3 | Needs good timing, but forgiving to lag |
| 3 | ☐ | Teenage Mutant Ninja Turtles II: The Arcade Game | 2 co-op | 5 | 4 | |
| 4 | ☐ | Dr. Mario | 2 versus | 4 | 5 | Block-dropping puzzle, hardly cares about lag |
| 5 | ☐ | Tetris (NES) | 2 versus | 4 | 5 | |
| 6 | ☐ | Double Dragon II: The Revenge | 2 co-op | 4 | 4 | |
| 7 | ☐ | River City Ransom | 2 co-op | 4 | 4 | Long, saves progress with passwords |
| 8 | ☐ | Tecmo Bowl | 2 versus | 4 | 4 | |
| 9 | ☐ | Bubble Bobble | 2 co-op | 4 | 4 | |
| 10 | ☐ | Super Mario Bros. 3 | 2 (alt) | 4 | 5 | Also has a Mario Bros. battle mode that is simultaneous |
| 11 | ☐ | Super Mario Bros. + Duck Hunt | 2 (alt) | 3 | 5 | Fine fallback if nobody has SMB3 |
| 12 | ☐ | Kirby's Adventure | 2 co-op | 3 | 4 | |
| 13 | ☐ | Ice Hockey | 2 versus | 3 | 3 | |
| 14 | ☐ | Battletoads | 2 co-op | 3 | 2 | Very hard, and the speed sections are lag-sensitive |

## SNES

All of these suit Snes9x. The best versus games are here.

| # | | Game | Players | Fun | Lag | Notes |
|--:|---|---|---|:-:|:-:|---|
| 1 | ☐ | Super Mario Kart | 2 | 5 | 2 | Split screen, and any lag shows on the track. A good test of the Wi-Fi |
| 2 | ☐ | Contra III: The Alien Wars | 2 co-op | 5 | 3 | |
| 3 | ☐ | Teenage Mutant Ninja Turtles IV: Turtles in Time | 2 co-op | 5 | 4 | |
| 4 | ☐ | Super Puyo Puyo / Tetris Attack | 2 versus | 5 | 5 | Puzzle versus, best on a laggy network |
| 5 | ☐ | Super Bomberman | 2 (up to 4 with a multitap) | 5 | 4 | Only 2 can play over two handhelds, but 2 is fine |
| 6 | ☐ | Zombies Ate My Neighbors | 2 co-op | 5 | 4 | |
| 7 | ☐ | Donkey Kong Country | 2 co-op or contest | 4 | 4 | |
| 8 | ☐ | Kirby Super Star | 2 co-op | 4 | 4 | One player is a helper |
| 9 | ☐ | Super Mario World | 2 (alt) | 4 | 5 | |
| 10 | ☐ | Super Street Fighter II | 2 versus | 4 | 1 | The most lag-sensitive game on this list. Try it last |
| 11 | ☐ | Street Fighter II Turbo | 2 versus | 4 | 1 | |
| 12 | ☐ | NBA Jam: Tournament Edition | 2 co-op or versus | 4 | 3 | |
| 13 | ☐ | Secret of Mana | 2 (3 with a multitap) | 4 | 4 | Long, and saves to the cartridge, so both need the same save |
| 14 | ☐ | Sunset Riders | 2 co-op | 3 | 3 | |
| 15 | ☐ | Killer Instinct | 2 versus | 3 | 1 | |

## GBA

GBA is different. One console has one set of buttons, so a second player has to come from a second console over the **link cable**. RetroArch netplay can't provide that by itself, because it only forwards controller input from a second port that doesn't exist.

gpSP gets around this by emulating the GBA **Wireless Adapter**, so two instances find each other over the network and behave as if linked. Casey has used it and it works, **but only with games that support the Wireless Adapter**. Games that only support the link cable don't see it. That is a small set of the GBA library, so this section is split by whether a game is likely to work.

Each handheld loads its own copy of the ROM, so games that boot a second player from one cartridge (Multi-Pak) are no concern.

Still to check in phase 5:

- Does it work across the LogNet Wi-Fi on both handhelds, or only on one device?
- Which of the games below actually work. Mark them ☑ as they are tested, and move the ones that fail to "Cable only".
- If a cable-only game matters, is mGBA's link emulation usable between two handhelds?

### Adapter games

Games known or likely to support the Wireless Adapter. Fun and Lag are as above, and the Lag score matters less here since the adapter is slow by design.

| # | | Game | Players | Fun | Lag | Notes |
|--:|---|---|---|:-:|:-:|---|
| 1 | ☐ | Pokémon FireRed / LeafGreen | 2+ trade and battle | 4 | 5 | Wireless Adapter is built into the game |
| 2 | ☐ | Pokémon Emerald | 2+ trade and battle | 4 | 5 | Same as FireRed / LeafGreen |
| 3 | ☐ | Mario Golf: Advance Tour | 2 | 4 | 4 | Unverified for the adapter |
| 4 | ☐ | Mario Tennis: Power Tour | 2 | 4 | 3 | Unverified for the adapter |

### Cable only (probably won't work)

Great two player games, but the adapter probably doesn't carry them. Worth a quick test if gpSP's link behavior turns out to be wider than expected.

| # | | Game | Players | Fun | Lag | Notes |
|--:|---|---|---|:-:|:-:|---|
| 1 | ☐ | Mario Kart: Super Circuit | 2-4 link | 5 | 2 | |
| 2 | ☐ | Advance Wars | 2 link | 5 | 5 | |
| 3 | ☐ | Advance Wars 2: Black Hole Rising | 2 link | 5 | 5 | |
| 4 | ☐ | Bomberman Tournament | 2-4 link | 4 | 4 | |
| 5 | ☐ | The Legend of Zelda: A Link to the Past & Four Swords | 2-4 link | 4 | 3 | |
| 6 | ☐ | Mega Man Battle Network | 2 link | 3 | 4 | |
| 7 | ☐ | Final Fantasy Tactics Advance | 2 link | 3 | 5 | |

## Not suitable

- Anything that needs real hardware: light guns (Duck Hunt, Super Scope), the Power Pad, Mario Paint with a mouse.
- Games where players share one screen but can't both be seen at once, which are only good on a TV.
- Heavy co-processor games such as Star Fox (SuperFX): single player anyway, and hard on save states.
- 3-4 player modes (Four Score, multitaps), since two handhelds only make 2.
- N64, PlayStation and later systems: cores are too heavy on the handhelds for rollback, and a stutter on one side hurts both.

## Still to check

- [ ] Same RetroArch version on both handhelds, and the core versions match.
- [ ] Rollback or run-ahead settings that work best over the ESP32 (latency frames, input delay).
- [ ] How the two handhelds' RetroArch menus differ, so the netplay card steps are right for both.
- [ ] Which GBA games work with gpSP's wireless adapter on both handhelds.
