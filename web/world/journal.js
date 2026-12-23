// The trip's journal: everything worth remembering, newest first.

import { button, el } from "../ui.js";
import { picture, SIGNS } from "./art.js";
import { clockTime, follow as ask, sales, townTop, tripDate } from "./town.js";

export const uses = ["world", "journal", "away"];

let app, top, list, newer, older, trips, records, title;
let before = 0; // the oldest entry on show, when looking further back
let past = 0; // 1 + the earlier trip on show, or 0 for this one
let state;

export const follow = () => ask("journal", { before, past });

function show(id, trip = past) {
  before = id;
  past = trip;
  app.refollow();
}

export function create(root, theApp) {
  app = theApp;
  top = townTop(root);
  list = el("ol", { className: "bob-log" });
  newer = button("Newest", () => show(0));
  older = button("Older", () => show(state.journal.list.at(-1).id));
  title = el("h2");
  records = el("ul");
  trips = el("div", { className: "buttons bob-trips" });
  root.append(el("section", { className: "bob-diary" }, title, records, list, el("div", { className: "buttons" }, newer, older), trips));
}

// A small mark in the margin for a sale or a catch.
function entryRow(entry) {
  const sign = entry.fish ? "shop" : /Hollow Bear|the woods|hero/.test(entry.text) ? "dungeon" : / landed a /.test(entry.text) ? "lake" : /camper|is built|started on the|arcade tokens|[Qq]uest/.test(entry.text) ? "camp" : "journal";
  // An earlier trip has only its own days to go by.
  const when = state.journal.past === undefined ? clockTime(entry.minute) : `Day ${Math.floor(entry.minute / 100) + 1}`;
  return el("li", {}, picture("bob-icon", "0 0 24 24", SIGNS[sign]), el("time", {}, when), entry.fish ? sales(entry) : entry.text);
}

export function render(theState) {
  state = theState;
  top(state);
  const { journal, world, connected } = state;
  if (!journal || !world) return;
  const old = journal.past !== undefined;
  const ended = journal.trips.find(({ n }) => n === journal.past);
  title.textContent = old && ended ? `Trip that ended ${tripDate(ended.date)}` : "Trip journal";
  records.hidden = !old || !journal.records.length;
  records.replaceChildren(...(old ? journal.records.map((one) => el("li", {}, `Record: ${one.title}, ${one.names}`)) : []));
  // This trip's entries come newest first, and an earlier trip's as they were put away.
  list.replaceChildren(...(old ? [...journal.list].reverse() : journal.list).map(entryRow));
  newer.hidden = !journal.newer;
  older.hidden = !journal.older;
  const pick = (label, trip, here) => {
    const made = button(label, () => show(0, trip), { disabled: !connected });
    made.setAttribute("aria-pressed", String(here));
    return made;
  };
  trips.hidden = !journal.trips.length;
  trips.replaceChildren(pick("This trip", 0, !old), ...journal.trips.map(({ n, date }) => pick(tripDate(date), n + 1, n === journal.past)));
  newer.disabled = older.disabled = !connected;
}
