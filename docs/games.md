# LogNet game list

Part of the [roadmap](../PLAN.md). A sorted list of candidate games, built from a brainstorm that started with the game list at wifi-games.com. Titles marked "-style" are our own versions of a commercial game's mechanic, under a new name.

Scores run from 1 (low) to 5 (high):

- **Effort** covers rules, phone UI and bot together.
- **Fun** is for two players at a camp table.

The ranked list is sorted by effort, lowest first, then by fun, highest first. Games that would build shared code for others are kept apart, under "Engine games".

- **⚑** in the Seats column means the game needs 3 or more seats filled, by people or bots.
- **Bot** is how a computer seat would play: *search* (minimax), *heuristic* (hand-written rules), or *odds* (probability).
- The core has supported bots and 2 to 4 seats since phase 3b.
- ☐ means not built yet, ☑ means built.

## Done

| | Game | Phase |
|---|---|---|
| ☑ | Tic-Tac-Toe | 1 |
| ☑ | 45s | 3 |
| ☑ | Four in a Row | 3c |
| ☑ | Yacht | 3c |
| ☑ | Farkle | 3c |
| ☑ | Cribbage | 3c |

## Engine games

Built first where possible, because each one leaves behind shared code that later games reuse. At most two games per engine: together they cover what the rest of the family needs. Same sort as the ranked list.

| | Game | Engine | Seats | Effort | Fun | Bot | Notes |
|---|---|---|---|:-:|:-:|---|---|
| ☐ | Mancala (Kalah) | Board search | 2 | 1 | 3 | search | |
| ☐ | Crazy Eights | Draw and discard | 2-4 | 1 | 3 | heuristic | |
| ☐ | Liar's Dice | Bluffing | 2-4 ⚑ | 2 | 5 | odds | Best with 3 or more |
| ☐ | Nine Men's Morris | Board search | 2 | 2 | 4 | search | |
| ☐ | Gin Rummy | Draw and discard | 2 | 2 | 4 | heuristic | |
| ☐ | Love Letter-style | Bluffing | 2-4 | 2 | 4 | heuristic | Tiny hidden-information game |
| ☐ | Euchre | Trick-taking | 4, partners ⚑ | 3 | 5 | heuristic | Two humans plus two bots on teams |
| ☐ | Oh Hell (Contract Whist) | Trick-taking | 3-4 ⚑ | 3 | 4 | heuristic | |

What each engine should leave behind, and which games reuse it:

- **Board search:** the alpha-beta search now private to Four in a Row, made general. Mancala's extra turns mean it can't assume the players alternate. Nine Men's Morris adds moving pieces between points and turns with two choices. *Reused by* Gomoku, Reversi, Dots and Boxes, Fox and Geese, and Checkers.
- **Trick-taking:** following suit, who takes a trick, bidding, and a table for 3 or 4 hands. Oh Hell covers plain tricks, changing trumps and exact bids. Euchre adds partners and a reordered trump suit. The 45s rules are too particular to share as they are. *Reused by* Spades, Hearts and Sixty-six.
- **Bluffing:** making a claim, challenging it, revealing, and knocking players out. Liar's Dice covers claims and challenges, on the existing dice. Love Letter-style adds secret roles and choosing a target. *Reused by* Cheat / BS, Skull-style and Coup-style.
- **Draw and discard:** a draw pile, a discard pile, and picking cards from a hand. Crazy Eights covers the piles and 2 to 4 hands. Gin Rummy adds finding sets and runs. *Reused by* Golf, President, Durak, Go Fish and Old Maid.

## Ranked

| # | | Game | Seats | Effort | Fun | Bot | Notes |
|--:|---|---|---|:-:|:-:|---|---|
| 1 | ☐ | Shut the Box | 1-2 | 1 | 3 | odds | |
| 2 | ☐ | Mastermind / Bulls and Cows | 1-2 | 1 | 3 | search | Bot can set the code or break it |
| 3 | ☐ | Gomoku | 2 | 1 | 3 | search | |
| 4 | ☐ | No Thanks-style | 3-5 ⚑ | 1 | 3 | odds | |
| 5 | ☐ | Blackjack | 1-4 | 1 | 2 | odds | Play chips only |
| 6 | ☐ | Memory | 1-4 | 1 | 2 | odds | |
| 7 | ☐ | Pig / Left Right Center | 2-4 | 1 | 2 | odds | |
| 8 | ☐ | Go Fish | 2-4 | 1 | 2 | heuristic | |
| 9 | ☐ | Old Maid | 2-4 | 1 | 1 | heuristic | |
| 10 | ☐ | Hex | 2 | 2 | 4 | search | |
| 11 | ☐ | Cheat / BS | 3-5 ⚑ | 2 | 4 | odds | Bluffing with hidden cards |
| 12 | ☐ | Dots and Boxes | 2 | 2 | 3 | search | |
| 13 | ☐ | Ludo / Pachisi | 2-4 | 2 | 3 | heuristic | |
| 14 | ☐ | Reversi | 2 | 2 | 3 | search | |
| 15 | ☐ | Golf (cards) | 2-4 | 2 | 3 | heuristic | |
| 16 | ☐ | Fox and Geese | 2 | 2 | 3 | search | Asymmetric sides |
| 17 | ☐ | President | 3-4 ⚑ | 2 | 3 | heuristic | |
| 18 | ☐ | Ghost (word game) | 2-4 | 2 | 3 | heuristic | Needs a word list |
| 19 | ☐ | Wordle duel | 2 | 2 | 3 | search | Needs a word list |
| 20 | ☐ | Hanabi-style (co-op) | 2-5 | 3 | 5 | heuristic | Bots fill empty seats as teammates |
| 21 | ☐ | Hearts | 4 ⚑ | 3 | 4 | heuristic | |
| 22 | ☐ | Spades | 4, partners ⚑ | 3 | 4 | heuristic | |
| 23 | ☐ | Coup-style | 2-6 ⚑ | 3 | 4 | heuristic | Hidden roles and bluffing |
| 24 | ☐ | Skull-style | 3-4 ⚑ | 3 | 4 | odds | |
| 25 | ☐ | Checkers | 2 | 3 | 3 | search | Mandatory captures, flying kings |
| 26 | ☐ | Casino (Cassino) | 2-4 | 3 | 3 | heuristic | |
| 27 | ☐ | Sixty-six | 2 | 3 | 3 | heuristic | |
| 28 | ☐ | Durak | 2-4 | 3 | 3 | heuristic | |
| 29 | ☐ | Chinese Checkers | 2-4 | 3 | 3 | search | |
| 30 | ☐ | Texas Hold'em | 2-4 | 4 | 4 | odds | Play chips only. Side pots are the hard part |
| 31 | ☐ | Backgammon | 2 | 4 | 4 | heuristic | Needs a good phone board |
| 32 | ☐ | Chess | 2 | 4 | 4 | none | A real engine is out of scope |

## Humans only

Bots can't play these well, and they need three or more phones.

| | Game | Seats | Effort | Fun | Notes |
|---|---|---|:-:|:-:|---|
| ☐ | Spy (Spyfall-style) | 3-8 ⚑ | 2 | 4 | |
| ☐ | Draw & Guess | 3-8 ⚑ | 3 | 4 | A drawing canvas that streams strokes |

## Solo, browser only

No server involved. They run entirely on the phone for waiting around.

| | Game | Effort | Fun |
|---|---|:-:|:-:|
| ☐ | Sudoku | 2 | 3 |
| ☐ | Minesweeper | 1 | 3 |
| ☐ | Solitaire (Klondike) | 2 | 3 |
| ☐ | 2048 | 1 | 2 |

## Parked: real-time games

These need a tick-based mode that the core doesn't have yet: a server loop at about 15-30 Hz, an input stream with no version check, no per-move saves, and a pause when someone drops. Revisit after the turn-based games.

| | Game | Seats | Notes |
|---|---|---|---|
| ☐ | Ping-Pong | 2 | The best first real-time game |
| ☐ | Tanks | 2-4 | |
| ☐ | Snake | 2-10 | Best at a bigger table |
| ☐ | Cell Eater | Many | Heavy on state |
| ☐ | Maze (3D co-op) | Many | Heavy on the client |

## Bigger ideas

Not scheduled yet. Scores are rough guesses, and effort goes past 5 because these are larger than anything above. All would need an exception to the 32 KB limit per game.

| | Game | Seats | Effort | Fun | Notes |
|---|---|---|:-:|:-:|---|
| ☐ | Tackle shop | 1+ | 6 | 4 | Part of Bobtown. Fish the lake and run one shared shop |
| ☐ | Camp | 1+ | 6 | 4 | Part of Bobtown. A builder that carries on while everyone is away |
| ☐ | Dungeon | 2-4 | 8 | 5 | Part of Bobtown. A co-op party RPG with dice and lasting characters. Replaces the co-op expedition |
| ☐ | Campfire whodunit | 2-4 | 5 | 4 | A generated mystery. Each phone gets different clues and witnesses, so players solve it by talking |
| ☐ | Real-world quests | 1+ | 5 | 4 | Go outside, find or do things around camp, and come back to report them |

Bobtown is a suite of three games sharing one world for the length of a trip. Its design and build order are in [bobtown.md](bobtown.md). The whodunit and the real-world quests are separate and not designed yet.

Real-world quests is the Pokémon Go idea, fitted to what the hub can do. Browsers only give location and live camera access to secure pages, and the hub serves plain HTTP, so there can be no GPS map. Phones also lose the hub's Wi-Fi once they walk out of range. So a quest is picked up at camp, done away from it, and reported on return: "see a heron", "skip a stone five times", or a creature that turns up only for people who found a certain kind of place. Another player confirms it, since the hub can't check.

## Dropped

- Battleship, dropped earlier when the plan was split.
