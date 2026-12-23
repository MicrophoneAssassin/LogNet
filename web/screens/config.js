import { load } from "../store.js";
import { currentTheme, themes } from "../themes.js";
import { ask, button, el, isNight, panel, playerName, toast } from "../ui.js";
import { games } from "../games/catalog.js";

export const uses = ["hub", "trip"];

let app, state;
let nameButton, night, themeButtons, themeNote, led, tx, seats, people, saved;
let tripButton, tripNote, trophyList;
// The trip that "New trip" was pressed for, while its trophy is being picked.
let asked = null;
let picking = 0;

const pressed = (element, on) => element.setAttribute("aria-pressed", String(on));

function nameForm() {
  const input = el("input", { maxLength: 16, autocomplete: "off", required: true, value: load("name") ?? "" });
  input.setAttribute("aria-label", "Your name");
  nameButton = el("button", {}, "Rename");
  const form = el("form", { className: "composer" }, input, nameButton);
  form.onsubmit = (event) => {
    event.preventDefault();
    const name = input.value.trim();
    if (!name || !state.connected) return;
    app.rename(name);
    toast(`You are now ${name}.`);
  };
  return form;
}

function screenRow() {
  if (document.fullscreenEnabled) {
    const toggle = button("Full screen", () =>
      document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen(),
    );
    return el("div", { className: "row" }, el("span", {}, "Hide the browser bars"), toggle);
  }
  if (navigator.standalone) return "";
  return el("p", { className: "small" }, "To hide the browser bars on iPhone: Share, then Add to Home Screen.");
}

function themeButton({ id, name }) {
  const preview = el("span", { className: "swatch" }, el("span", {}, el("i"), "Aa ", el("b", {}, "Aa")));
  preview.dataset.theme = id;
  preview.setAttribute("aria-hidden", "true");
  return el("button", { type: "button", value: id, onclick: () => app.pickTheme(id) }, preview, name);
}

function openTrophies() {
  asked = { trip: state.trip };
  app.send({ t: "trip" });
}

async function newTrip(trip, trophy, title) {
  if (!(await ask(`Start a new trip for everyone? The shop, camp and heroes begin again, and any delve ends. "${title}" goes on the shelf.`, "Start over"))) return;
  const now = new Date();
  const two = (n) => String(n).padStart(2, "0");
  const date = `${now.getFullYear()}-${two(now.getMonth() + 1)}-${two(now.getDate())}`;
  if (app.send({ t: "newtrip", trip, trophy, date })) picking = trip;
}

async function setAside() {
  if (!(await ask("Start a new trip for everyone, without the one that can't be read? A copy of it stays on the box, but only someone with a cable can get it back.", "Start over"))) return;
  app.send({ t: "newtrip", aside: true });
  picking = -1;
}

// Shows the trophies to choose from, once the server has said what there are.
function drawTrip() {
  const { trip, connected } = state;
  tripButton.disabled = !connected;
  if (!asked || trip === asked.trip || !trip) return;
  if (trip.unreadable) {
    picking = 0;
    tripNote.textContent = "The box can't read this trip's save. It is kept safe, and newer firmware may open it.";
    trophyList.replaceChildren(el("li", { className: "row" }, el("span", {}, "Begin again without it"), button("Set aside", setAside, { disabled: !connected })));
    return;
  }
  if (picking && trip.trip !== picking) {
    picking = 0;
    asked = null;
    trophyList.replaceChildren();
    tripNote.textContent = "A new trip has started.";
    return;
  }
  if (!trip.trip) {
    tripNote.textContent = "Nobody has been to Bobtown yet.";
    return;
  }
  tripNote.textContent = `Day ${trip.day}. Pick one trophy to keep from this trip:`;
  trophyList.replaceChildren(
    ...trip.trophies.map(({ title, names }, i) =>
      el("li", { className: "row" }, el("span", {}, names ? `${title}, ${names}` : title), button("Keep", () => newTrip(trip.trip, i, title), { disabled: !connected })),
    ),
  );
}

export function create(root, theApp) {
  app = theApp;
  night = button("", () => app.toggleNight());
  night.setAttribute("aria-label", "Night Mode");
  themeButtons = themes.map(themeButton);
  themeNote = el("p", { className: "small" }, "Night Mode is on, so you'll see the theme once you turn it off.");
  const themeGroup = el("div", { className: "themes" }, ...themeButtons);
  themeGroup.setAttribute("role", "group");
  themeGroup.setAttribute("aria-label", "Theme");
  led = button("", () => app.send({ t: "set", led: !state.hub.settings.led }));
  led.setAttribute("aria-label", "LED");
  tx = ["low", "medium", "high"].map((level) =>
    button(level[0].toUpperCase() + level.slice(1), () => app.send({ t: "set", tx: level }), { value: level }),
  );
  seats = el("ul", { className: "plain" });
  people = el("ul", { className: "plain" });
  saved = el("p");
  tripButton = button("New trip\u2026", openTrophies);
  tripNote = el("p", { className: "small" });
  trophyList = el("ul", { className: "plain" });
  const txGroup = el("div", { className: "buttons" }, ...tx);
  txGroup.setAttribute("role", "group");
  txGroup.setAttribute("aria-label", "Wi-Fi range");

  root.append(
    panel(
      "THIS PHONE",
      nameForm(),
      el("div", { className: "row" }, el("span", {}, "Night Mode"), night),
      el("p", { className: "small" }, "Turn your screen brightness down too. It matters more than the color."),
      screenRow(),
    ),
    panel("THEME", el("p", { className: "small" }, "Only changes this phone."), themeGroup, themeNote),
    panel(
      "LOGNET BOX",
      el("div", { className: "row" }, el("span", {}, "LED (off again after a restart)"), led),
      el("h3", {}, "Wi-Fi range"),
      txGroup,
      el("p", { className: "small" }, "Everyone shares these. If Low cuts you off, move closer to the box to change it back."),
    ),
    panel("SEATS", el("p", { className: "small" }, "Free a seat to remove a bot, or if a phone was lost or replaced. The game is kept."), seats),
    panel("CONNECTED", people),
    panel("BOBTOWN", el("p", { className: "small" }, "Puts this trip away and starts the next, for everyone."), tripButton, tripNote, trophyList),
    panel("SAVES", saved),
  );
}

async function freeSeat(id, index, name) {
  if (!(await ask(`Remove ${name} from this seat? The game is kept.`, "Remove"))) return;
  const game = state.hub.games.find((g) => g.id === id);
  if (game?.seats[index]?.name === name) app.send({ t: "free", game: id, seat: index, v: game.v });
}

function seatRows(game) {
  return game.seats.flatMap((seat, index) => {
    if (!seat) return [];
    const label = games[game.id]?.seatLabels[index] ?? `Place ${index + 1}`;
    return el(
      "li",
      { className: "row" },
      el("span", {}, `${game.title}, ${label}: ${playerName(seat)}`),
      button("Free", () => freeSeat(game.id, index, seat.name), { disabled: !state.connected }),
    );
  });
}

export function render(theState) {
  state = theState;
  const { hub, connected } = state;
  nameButton.disabled = !connected;
  night.textContent = isNight() ? "On" : "Off";
  pressed(night, isNight());
  for (const option of themeButtons) pressed(option, option.value === currentTheme());
  themeNote.hidden = !isNight();
  drawTrip();
  for (const control of [led, ...tx]) control.disabled = !connected || !hub;
  if (!hub) return;

  led.textContent = hub.settings.led ? "On" : "Off";
  pressed(led, hub.settings.led);
  for (const option of tx) pressed(option, option.value === hub.settings.tx);

  const rows = hub.games.flatMap(seatRows);
  seats.replaceChildren(...(rows.length ? rows : [el("li", {}, "All seats are empty.")]));
  people.replaceChildren(
    ...hub.people.map((p) =>
      el(
        "li",
        { className: "row" },
        el("span", {}, p.you ? `${p.name} (you)` : p.name),
        el("span", { className: "mono" }, p.address),
      ),
    ),
  );
  saved.textContent = hub.saved
    ? "Everything is saved. Games and notes survive a power cut."
    : "The last save failed. Keep the power on, or recent changes may be lost.";
  saved.className = hub.saved ? "" : "accent";
}
