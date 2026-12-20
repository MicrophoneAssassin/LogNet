import { ask, button, el, playerName } from "../ui.js";
import { games } from "../games/catalog.js";

export const uses = ["room"];

let app, title, seats, status, board, actions, loading, table, help, rules;
let state, shown;

export function create(root, theApp) {
  app = theApp;
  title = el("h2");
  seats = el("ul", { className: "plain seats" });
  status = el("p", { id: "status", className: "accent" });
  status.setAttribute("role", "status");
  board = el("div");
  actions = el("div", { className: "buttons" });
  loading = el("p", {}, "Loading…");
  table = el("section", { className: "window table" }, title, seats, status, board, actions);
  rules = el("div");
  help = el("details", { className: "window help" }, el("summary", {}, "HELP"), rules);
  root.append(loading, table, help);
}

// Sends an action based on the view on screen. The server rejects it if
// anything has changed since, so double taps are harmless.
function send(message) {
  app.send({ game: state.room.game, v: state.room.v, ...message });
}

async function freeSeat(index, name) {
  if (!(await ask(`Remove ${name} so someone else can sit here? The game is kept.`, "Remove"))) return;
  if (state.room?.seats[index]?.name === name) send({ t: "free", seat: index });
}

const inProgress = ({ state }) => state === "playing" || state === "paused";

function seatRow(seat, index) {
  const { room, connected } = state;
  const label = el("span", {}, `${games[room.game].seatLabels[index]}: `);
  const row = el("li", { className: "row" }, label);
  const add = (text, onclick) => row.append(button(text, onclick, { disabled: !connected }));
  if (!seat) {
    label.append("empty");
    if (inProgress(room) && index >= room.players) return row; // until the next game
    if (room.you === null) add("Sit here", () => send({ t: "sit", seat: index }));
    else if (room.bots) add("Add bot", () => send({ t: "bot", seat: index }));
    return row;
  }
  const mine = room.you === index;
  label.append(`${mine ? `${seat.name} (you)` : playerName(seat)}`);
  if (mine) add("Leave", () => send({ t: "leave" }));
  else if (seat.bot) {
    if (room.you !== null) add("Remove", () => freeSeat(index, seat.name));
  } else if (!seat.online) add("Free seat", () => freeSeat(index, seat.name));
  return row;
}

function statusText(room) {
  if (room.state === "waiting") return room.canStart ? "Ready to start." : "Waiting for more players.";
  if (room.state === "paused") return "Paused until the empty seat is filled.";
  return games[room.game].status(room);
}

export function render(theState) {
  state = theState;
  const { room, connected } = state;
  loading.hidden = room !== null;
  table.hidden = room === null;
  help.hidden = room === null;
  if (!room) return;
  if (shown !== room.game) {
    board.replaceChildren();
    // Each game's rules are our own text, not something a player typed, so
    // they may be HTML.
    rules.innerHTML = games[room.game].help;
    help.open = false;
  }
  shown = room.game;

  title.textContent = room.title.toUpperCase();
  seats.replaceChildren(...room.seats.map(seatRow));
  const text = statusText(room);
  if (status.textContent !== text) status.textContent = text;
  games[room.game].render(board, room, connected, (move) => send({ t: "act", move }));
  actions.replaceChildren();
  if (room.canStart && room.you !== null) {
    const label = room.state === "over" ? "Play again" : "Start";
    actions.append(button(label, () => send({ t: "start" }), { disabled: !connected }));
  }
}
