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

// A game with its own screen, outside the Arcade. Bobtown's dungeon is only
// fetched when first opened.
const elsewhere = { dungeon: { file: "DUNGEON.EXE", href: "#dungeon" } };

// Where a table's page is and what it is called, or undefined if it has none.
export const tableOf = (id) => elsewhere[id] ?? (games[id] && { file: games[id].file, href: `#game/${id}` });

export const games = { cribbage, farkle, forty_fives, four_in_a_row, mancala, tictactoe, yacht };
