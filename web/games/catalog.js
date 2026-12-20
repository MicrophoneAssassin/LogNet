// Every game's page module by id. Loaded up front, so opening a game never
// waits on the Wi-Fi. Each exports:
//   file         title bar text
//   seatLabels   what the two seats are called
//   status(room) one line saying whose turn it is or who won
//   render(root, room, connected, play)   draws the game; play(move) sends a move

import * as forty_fives from "./forty_fives/forty_fives.js";
import * as tictactoe from "./tictactoe/tictactoe.js";

export const games = { forty_fives, tictactoe };
