# LogNet game list

Part of the [roadmap](../PLAN.md). A ranked list of candidate games, built from a brainstorm that started with the game list at wifi-games.com. Titles marked "-style" are our own versions of a commercial game's mechanic, under a new name.

Scores run from 1 (low) to 5 (high):

- **Effort** covers rules, phone UI and bot together.
- **Fun** is for two players at a camp table.

Ranking is roughly fun per effort, with a nudge for games that prove something new for the core.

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

## Ranked

| # | | Game | Seats | Effort | Fun | Bot | Notes |
|--:|---|---|---|:-:|:-:|---|---|
| 1 | ☐ | Cribbage | 2 (3-4 later) | 3 | 5 | heuristic | Natural companion to 45s |
| 2 | ☐ | Nine Men's Morris | 2 | 2 | 4 | search | |
| 3 | ☐ | Gin Rummy | 2 | 2 | 4 | heuristic | |
| 4 | ☐ | Love Letter-style | 2-4 | 2 | 4 | heuristic | Tiny hidden-information game |
| 5 | ☐ | Liar's Dice | 2-4 ⚑ | 2 | 5 | odds | Best with 3 or more |
| 6 | ☐ | Euchre | 4, partners ⚑ | 3 | 5 | heuristic | Two humans plus two bots on teams |
| 7 | ☐ | Hanabi-style (co-op) | 2-5 | 3 | 5 | heuristic | Bots fill empty seats as teammates |
| 8 | ☐ | Hex | 2 | 2 | 4 | search | |
| 9 | ☐ | Cheat / BS | 3-5 ⚑ | 2 | 4 | odds | Bluffing with hidden cards |
| 10 | ☐ | Hearts | 4 ⚑ | 3 | 4 | heuristic | |
| 11 | ☐ | Spades | 4, partners ⚑ | 3 | 4 | heuristic | |
| 12 | ☐ | Oh Hell (Contract Whist) | 3-4 ⚑ | 3 | 4 | heuristic | |
| 13 | ☐ | Mancala (Kalah) | 2 | 1 | 3 | search | |
| 14 | ☐ | Shut the Box | 1-2 | 1 | 3 | odds | |
| 15 | ☐ | Mastermind / Bulls and Cows | 1-2 | 1 | 3 | search | Bot can set the code or break it |
| 16 | ☐ | Dots and Boxes | 2 | 2 | 3 | search | |
| 17 | ☐ | Ludo / Pachisi | 2-4 | 2 | 3 | heuristic | |
| 18 | ☐ | Coup-style | 2-6 ⚑ | 3 | 4 | heuristic | Hidden roles and bluffing |
| 19 | ☐ | Texas Hold'em | 2-4 | 4 | 4 | odds | Play chips only. Side pots are the hard part |
| 20 | ☐ | Reversi | 2 | 2 | 3 | search | |
| 21 | ☐ | Checkers | 2 | 3 | 3 | search | Mandatory captures, flying kings |
| 22 | ☐ | Backgammon | 2 | 4 | 4 | heuristic | Needs a good phone board |
| 23 | ☐ | Skull-style | 3-4 ⚑ | 3 | 4 | odds | |
| 24 | ☐ | Golf (cards) | 2-4 | 2 | 3 | heuristic | |
| 25 | ☐ | Crazy Eights | 2-4 | 1 | 3 | heuristic | |
| 26 | ☐ | Casino (Cassino) | 2-4 | 3 | 3 | heuristic | |
| 27 | ☐ | Gomoku | 2 | 1 | 3 | search | |
| 28 | ☐ | Fox and Geese | 2 | 2 | 3 | search | Asymmetric sides |
| 29 | ☐ | Sixty-six | 2 | 3 | 3 | heuristic | |
| 30 | ☐ | Durak | 2-4 | 3 | 3 | heuristic | |
| 31 | ☐ | President | 3-4 ⚑ | 2 | 3 | heuristic | |
| 32 | ☐ | No Thanks-style | 3-5 ⚑ | 1 | 3 | odds | |
| 33 | ☐ | Chinese Checkers | 2-4 | 3 | 3 | search | |
| 34 | ☐ | Chess | 2 | 4 | 4 | none | A real engine is out of scope |
| 35 | ☐ | Ghost (word game) | 2-4 | 2 | 3 | heuristic | Needs a word list |
| 36 | ☐ | Wordle duel | 2 | 2 | 3 | search | Needs a word list |
| 37 | ☐ | Blackjack | 1-4 | 1 | 2 | odds | Play chips only |
| 38 | ☐ | Memory | 1-4 | 1 | 2 | odds | |
| 39 | ☐ | Pig / Left Right Center | 2-4 | 1 | 2 | odds | |
| 40 | ☐ | Go Fish | 2-4 | 1 | 2 | heuristic | |
| 41 | ☐ | Old Maid | 2-4 | 1 | 1 | heuristic | |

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

## Dropped

- Battleship, dropped earlier when the plan was split.
