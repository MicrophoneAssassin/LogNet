# LogNet game list

Part of the [roadmap](../PLAN.md). A ranked checklist of candidate games, built from a brainstorm that started with the game list at wifi-games.com. Titles marked "-style" are our own versions of a commercial game's mechanic, under a new name.

Scores are 1 (low) to 5 (high):

- **E** is effort: rules, phone UI and bot together.
- **F** is fun for two players at a camp table.

Ranking is roughly fun per effort, with a nudge for games that prove something new for the core. Marks:

- **⚑** needs the 3-4 seat rework (see "Later" in the roadmap).
- **Bot** is how a computer seat would play, assuming bot seats exist: *search* (minimax), *heuristic* (hand-written rules), *odds* (probability).

Plan: bot seats arrive with the 3-4 seat rework. Until then these are two-player, human-vs-human games, except where noted.

## Done

- [x] Tic-Tac-Toe (phase 1)
- [x] 45s (phase 3)

## Ranked

1. [ ] **Four in a Row.** 2 players, E1 F3, bot: search. A warm-up that proves the add-a-game path.
2. [ ] **Yacht.** 1-4 players, E1 F4, bot: odds. Introduces server-side dice and a score sheet.
3. [ ] **Farkle.** 2-4 players, E1 F4, bot: odds. Push-your-luck dice.
4. [ ] **Cribbage.** 2 players (3-4 later), E3 F5, bot: heuristic. The natural companion to 45s.
5. [ ] **Nine Men's Morris.** 2 players, E2 F4, bot: search.
6. [ ] **Gin Rummy.** 2 players, E2 F4, bot: heuristic.
7. [ ] **Love Letter-style.** 2-4 players, E2 F4, bot: heuristic. A tiny hidden-information game.
8. [ ] **Liar's Dice.** 2-4 players ⚑, E2 F5, bot: odds. Best with 3 or more.
9. [ ] **Euchre.** 4 players in partnerships ⚑, E3 F5, bot: heuristic. Two humans plus two bots on teams.
10. [ ] **Hanabi-style (co-op).** 2-5 players, E3 F5, bot: heuristic. Bots fill empty seats as teammates.
11. [ ] **Hex.** 2 players, E2 F4, bot: search.
12. [ ] **Cheat / BS.** 3-5 players ⚑, E2 F4, bot: odds. Bluffing with hidden cards.
13. [ ] **Hearts.** 4 players ⚑, E3 F4, bot: heuristic.
14. [ ] **Spades.** 4 players in partnerships ⚑, E3 F4, bot: heuristic.
15. [ ] **Oh Hell (Contract Whist).** 3-4 players ⚑, E3 F4, bot: heuristic.
16. [ ] **Mancala (Kalah).** 2 players, E1 F3, bot: search.
17. [ ] **Shut the Box.** 1-2 players, E1 F3, bot: odds.
18. [ ] **Mastermind / Bulls and Cows.** 1-2 players, E1 F3, bot: search. The bot can set the code or break it.
19. [ ] **Dots and Boxes.** 2 players, E2 F3, bot: search.
20. [ ] **Ludo / Pachisi.** 2-4 players, E2 F3, bot: heuristic.
21. [ ] **Coup-style.** 2-6 players ⚑, E3 F4, bot: heuristic. Hidden roles and bluffing.
22. [ ] **Texas Hold'em.** 2-4 players, E4 F4, bot: odds. Play chips only. Side pots are the hard part.
23. [ ] **Reversi.** 2 players, E2 F3, bot: search.
24. [ ] **Checkers.** 2 players, E3 F3, bot: search. Mandatory captures and flying kings.
25. [ ] **Backgammon.** 2 players, E4 F4, bot: heuristic. Needs a good phone board.
26. [ ] **Skull-style.** 3-4 players ⚑, E3 F4, bot: odds.
27. [ ] **Golf (cards).** 2-4 players, E2 F3, bot: heuristic.
28. [ ] **Crazy Eights.** 2-4 players, E1 F3, bot: heuristic.
29. [ ] **Casino (Cassino).** 2-4 players, E3 F3, bot: heuristic.
30. [ ] **Gomoku.** 2 players, E1 F3, bot: search.
31. [ ] **Fox and Geese.** 2 players, E2 F3, bot: search. Asymmetric sides.
32. [ ] **Sixty-six.** 2 players, E3 F3, bot: heuristic.
33. [ ] **Durak.** 2-4 players, E3 F3, bot: heuristic.
34. [ ] **President.** 3-4 players ⚑, E2 F3, bot: heuristic.
35. [ ] **No Thanks-style.** 3-5 players ⚑, E1 F3, bot: odds.
36. [ ] **Chinese Checkers.** 2-4 players, E3 F3, bot: search.
37. [ ] **Chess.** 2 players, E4 F4, no bot planned. A real engine is out of scope.
38. [ ] **Ghost (word game).** 2-4 players, E2 F3, bot: heuristic. Needs a word list.
39. [ ] **Wordle duel.** 2 players, E2 F3, bot: search. Needs a word list.
40. [ ] **Blackjack.** 1-4 players, E1 F2, bot: odds. Play chips only.
41. [ ] **Memory.** 1-4 players, E1 F2, bot: odds.
42. [ ] **Pig / Left Right Center.** 2-4 players, E1 F2, bot: odds.
43. [ ] **Go Fish.** 2-4 players, E1 F2, bot: heuristic.
44. [ ] **Old Maid.** 2-4 players, E1 F1, bot: heuristic.

## Humans only

Bots can't play these well, and they need three or more phones.

- [ ] **Spy (Spyfall-style).** 3-8 players ⚑, E2 F4.
- [ ] **Draw & Guess.** 3-8 players ⚑, E3 F4. A drawing canvas that streams strokes.

## Solo, browser only

No server involved. They run entirely on the phone for waiting around.

- [ ] **Sudoku.** E2 F3.
- [ ] **Minesweeper.** E1 F3.
- [ ] **Solitaire (Klondike).** E2 F3.
- [ ] **2048.** E1 F2.

## Parked: real-time games

These need a tick-based mode that the core doesn't have yet: a server loop at about 15-30 Hz, an input stream with no version check, no per-move saves, and a pause when someone drops. Revisit after the turn-based games.

- [ ] **Ping-Pong.** 2 players. The best first real-time game.
- [ ] **Tanks.** 2-4 players.
- [ ] **Snake.** 2-10 players. Best at a bigger table.
- [ ] **Cell Eater.** Many players. Heavy on state.
- [ ] **Maze (3D co-op).** Many players. Heavy on the client.

## Dropped

- Battleship, dropped earlier when the plan was split.
