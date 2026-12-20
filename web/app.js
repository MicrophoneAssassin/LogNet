import { Connection, saveName, savedName } from "./net.js";
import * as tictactoe from "./games/tictactoe/tictactoe.js";

const game = tictactoe; // phase 2 adds the Arcade, which picks the game
const $ = (id) => document.getElementById(id);

let connection = null;
let connected = false;
let room = null;

const ERRORS = {
  seat_taken: "Someone else just took that seat.",
  illegal: "That move isn't allowed.",
};

function button(label, onClick) {
  const element = document.createElement("button");
  element.type = "button";
  element.textContent = label;
  element.disabled = !connected;
  element.onclick = onClick;
  return element;
}

// Sends an action based on the view on screen. The server rejects it if
// anything has changed since, so double taps are harmless.
function send(message) {
  connection.send({ v: room.v, ...message });
}

function seatRow(seat, index) {
  const row = document.createElement("li");
  const label = document.createElement("span");
  const mark = game.seatLabels[index];
  row.append(label);
  if (!seat) {
    label.textContent = `${mark}: empty`;
    if (room.you === null) row.append(button("Sit here", () => send({ t: "sit", seat: index })));
    return row;
  }
  const mine = room.you === index;
  label.textContent = `${mark}: ${seat.name}${mine ? " (you)" : ""}${seat.online ? "" : " - offline"}`;
  if (mine) {
    row.append(button("Leave", () => send({ t: "leave" })));
  } else if (!seat.online) {
    row.append(
      button("Free seat", () => {
        if (confirm(`Remove ${seat.name} so someone else can sit here?`)) {
          send({ t: "free", seat: index });
        }
      }),
    );
  }
  return row;
}

function statusText() {
  if (room.state === "waiting") return "Waiting for two players.";
  if (room.state === "paused") return "Paused until both seats are filled.";
  return game.status(room);
}

function render() {
  $("connection").textContent = connected ? "Connected" : "Reconnecting…";
  if (!room) return;
  $("table").hidden = false;
  $("title").textContent = room.title;
  $("seats").replaceChildren(...room.seats.map(seatRow));
  $("status").textContent = statusText();
  game.render($("game"), room, connected, (move) => send({ t: "act", move }));
  $("actions").replaceChildren();
  if (room.state === "over" && room.you !== null && room.seats.every(Boolean)) {
    $("actions").append(button("Play again", () => send({ t: "again" })));
  }
}

function start() {
  $("join").hidden = true;
  connection = new Connection(
    game.id,
    (message) => {
      if (message.t === "room") {
        room = message;
        render();
      } else if (message.t === "error" && ERRORS[message.code]) {
        alert(ERRORS[message.code]);
      }
    },
    (state) => {
      connected = state;
      render();
    },
  );
}

$("join").onsubmit = (event) => {
  event.preventDefault();
  const name = $("name").value.trim();
  if (!name) return;
  saveName(name);
  start();
};

if (savedName()) {
  start();
} else {
  $("connection").textContent = "";
  $("join").hidden = false;
}
