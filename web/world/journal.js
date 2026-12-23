// The trip's journal: everything worth remembering, newest first.

import { button, el } from "../ui.js";
import { picture, SIGNS } from "./art.js";
import { clockTime, follow as ask, sales, townTop } from "./town.js";

export const uses = ["world", "journal", "away"];

let app, top, list, newer, older;
let before = 0; // the oldest entry on show, when looking further back
let state;

export const follow = () => ask("journal", { before });

function show(id) {
  before = id;
  app.refollow();
}

export function create(root, theApp) {
  app = theApp;
  top = townTop(root);
  list = el("ol", { className: "bob-log" });
  newer = button("Newest", () => show(0));
  older = button("Older", () => show(state.journal.list.at(-1).id));
  root.append(el("section", { className: "bob-diary" }, el("h2", {}, "Trip journal"), list, el("div", { className: "buttons" }, newer, older)));
}

// A small mark in the margin for a sale or a catch.
function entryRow(entry) {
  const sign = entry.fish ? "shop" : / landed a /.test(entry.text) ? "lake" : "journal";
  return el("li", {}, picture("bob-icon", "0 0 24 24", SIGNS[sign]), el("time", {}, clockTime(entry.minute)), entry.fish ? sales(entry) : entry.text);
}

export function render(theState) {
  state = theState;
  top(state);
  const { journal, world, connected } = state;
  if (!journal || !world) return;
  list.replaceChildren(...journal.list.map(entryRow));
  newer.hidden = !journal.newer;
  older.hidden = !journal.older;
  newer.disabled = older.disabled = !connected;
}
