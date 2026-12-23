// Task Manager: the games in progress, and how the board is doing.

import { ask, button, el, panel, playerName } from "../ui.js";
import { tableOf } from "../games/catalog.js";

export const uses = ["hub", "status"];

const ASK_MS = 3000;

const STATES = { waiting: "Waiting", playing: "Playing", paused: "Paused", over: "Finished" };

let app, state, page, list, board;
let shownGames = "";
let askedAt = -Infinity;

export function create(root, theApp) {
  app = theApp;
  page = root;
  list = el("ul", { className: "plain" });
  board = el("div");
  root.append(
    panel("GAMES RUNNING", list, el("p", { className: "small" }, "Ending a game clears the table for everyone.")),
    panel("BOARD STATUS", board),
  );
  setInterval(askStatus, ASK_MS / 2);
}

// The board only measures itself while someone is looking.
function askStatus() {
  if (page.hidden || document.hidden || performance.now() - askedAt < ASK_MS) return;
  if (state.connected && app.send({ t: "status" })) askedAt = performance.now();
}

async function endGame(id) {
  const find = () => state.hub.games.find((game) => game.id === id);
  const players = () => find().seats.map((seat) => seat?.name ?? "").join("\n");
  const before = players();
  const { title, state: progress } = find();
  const loss = progress === "over" ? "The final scores are cleared." : "The game is lost.";
  if (!(await ask(`End ${title} for everyone? ${loss}`, "End game"))) return;
  // Bots may have moved meanwhile, but don't end a game between other people.
  if (players() === before) app.send({ t: "close", game: id, v: find().v });
}

function gameRow({ id, title, state: progress, seats }, connected) {
  const names = seats.filter(Boolean).map(playerName).join(", ");
  const end = button("End", () => endGame(id), { disabled: !connected });
  end.setAttribute("aria-label", `End ${title}`);
  return el(
    "li",
    { className: "row running" },
    el("span", {}, el("a", { href: tableOf(id).href }, title), el("br"), el("span", { className: "small" }, `${STATES[progress]}: ${names}`)),
    end,
  );
}

function renderGames({ hub, connected }) {
  const running = hub.games
    .filter((game) => tableOf(game.id) && game.seats.some(Boolean))
    .map(({ id, title, state, seats }) => ({ id, title, state, seats }));
  const key = JSON.stringify([running, connected]);
  if (key === shownGames) return; // redrawing could swallow a tap
  shownGames = key;
  const rows = running.map((game) => gameRow(game, connected));
  list.replaceChildren(...(rows.length ? rows : [el("li", {}, "No games are running.")]));
}

function duration(seconds) {
  const minutes = Math.floor(seconds / 60);
  const hours = Math.floor(minutes / 60);
  const days = Math.floor(hours / 24);
  if (days) return `${days} d ${hours % 24} h`;
  if (hours) return `${hours} h ${minutes % 60} min`;
  return minutes ? `${minutes} min` : `${seconds} s`;
}

const size = (bytes) =>
  bytes < 1024 * 1024 ? `${Math.round(bytes / 1024)} KB` : `${(bytes / 1024 / 1024).toFixed(1)} MB`;

const row = (label, value) =>
  el("div", { className: "row" }, el("span", {}, label), el("span", { className: "mono" }, value ?? "Not measured"));

function usage(label, space) {
  if (!space) return row(label);
  const fill = el("i");
  fill.style.width = `${Math.min(100, (100 * space.used) / space.total)}%`;
  const bar = el("div", { className: "well" }, fill);
  bar.setAttribute("aria-hidden", "true"); // the row above says the same
  return el("div", { className: "usage" }, row(label, `${size(space.used)} of ${size(space.total)}`), bar);
}

const temperature = (celsius) =>
  celsius === undefined ? undefined : `${celsius} °C / ${Math.round(celsius * 1.8 + 32)} °F`;

function renderBoard({ status, connected }) {
  if (!connected || !status) {
    board.replaceChildren(el("p", {}, connected ? "Loading…" : "No connection to the box."));
    return;
  }
  board.replaceChildren(
    row("Board", status.board),
    row("Running for", duration(status.uptime)),
    row("Last restart", status.lastRestart),
    usage("Memory", status.ram),
    usage("Extra memory (PSRAM)", status.psram),
    usage("Saves storage", status.storage),
    row("Chip temperature", temperature(status.chipCelsius)),
  );
}

export function render(theState) {
  state = theState;
  if (state.hub) renderGames(state);
  renderBoard(state);
  askStatus();
}
