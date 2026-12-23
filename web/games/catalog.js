// Every game's page module by id. Loaded up front, so opening a game never
// waits on the Wi-Fi. Each exports:
//   file         title bar text
//   seatLabels   what each seat is called
//   status(room) one line saying whose turn it is or who won
//   render(root, room, connected, play)   draws the game; play(move) sends a move
//   help         the rules, as HTML, shown under the table in a HELP box

import * as cribbage from "./cribbage/cribbage.js";
import * as farkle from "./farkle/farkle.js";
import * as forty_fives from "./forty_fives/forty_fives.js";
import * as four_in_a_row from "./four_in_a_row/four_in_a_row.js";
import * as mancala from "./mancala/mancala.js";
import * as tictactoe from "./tictactoe/tictactoe.js";
import * as yacht from "./yacht/yacht.js";

export const games = { cribbage, farkle, forty_fives, four_in_a_row, mancala, tictactoe, yacht };
