// The shell: joining, the taskbar, and passing server messages to the screen on
// show. Each screen exports:
//   uses             kinds of server message it shows
//   create(root, app)  builds it once, the first time it is opened
//   render(state)    called when it opens and when anything it uses changes

import { Connection } from "./net.js";
import { forget, load, save } from "./store.js";
import { $, el, toast } from "./ui.js";
import { games } from "./games/catalog.js";
import * as arcade from "./screens/arcade.js";
import * as config from "./screens/config.js";
import * as notes from "./screens/notes.js";
import * as ref from "./screens/ref.js";
import * as table from "./screens/table.js";

const SCREENS = {
  arcade: { screen: arcade, title: "LOGNET.EXE" },
  notes: { screen: notes, title: "NOTES.TXT" },
  ref: { screen: ref, title: "REF.HTM" },
  config: { screen: config, title: "CONFIG.SYS" },
  game: { screen: table, tab: "arcade" }, // #game/tictactoe
};

const ERRORS = {
  seat_taken: "Someone else just took that seat.",
  already_seated: "You already have a seat here. Leave it first.",
  in_progress: "That game has already started.",
  illegal: "That move isn't allowed.",
};

// The latest message of each kind, plus whether we are connected.
const state = { connected: false, hub: null, pad: null, messages: null, room: null };
const roots = new Map();
let connection = null;
let current = null;

const app = {
  // Returns false if it could not be sent because the connection is down.
  send: (message) => connection.send(message),
  rename(name) {
    save("name", name);
    connection.hello();
  },
};

function renderChrome() {
  const status = $("connection");
  const saving = state.hub?.saved ?? true;
  const text = !state.connected ? "Reconnecting…" : saving ? "Online" : "Not saving!";
  if (status.textContent !== text) status.textContent = text; // screen readers announce each change
  status.classList.toggle("bad", !state.connected || !saving);

  // Marks Notes when there are messages this phone hasn't shown yet.
  const newest = state.messages?.list.at(-1)?.id ?? 0;
  if (current === notes && document.visibilityState === "visible" && newest) save("seen", newest);
  const unread = state.messages?.list.some((m) => !m.mine && m.id > Number(load("seen")));
  document.querySelector('#taskbar a[href="#notes"]').classList.toggle("unread", unread ?? false);
}

function changed(kind) {
  renderChrome();
  if (kind === "connected" || current?.uses.includes(kind)) current?.render(state);
}

function route() {
  let [name, game] = location.hash.slice(1).split("/");
  if (!SCREENS[name] || (name === "game" && !games[game])) name = "arcade";
  const { screen, title, tab } = SCREENS[name];

  if (name === "game") {
    if (state.room?.game !== game) state.room = null;
    connection.open(game);
  }
  $("title").textContent = `[${title ?? games[game].file}]`;
  for (const link of document.querySelectorAll("#taskbar a")) {
    const active = link.hash === `#${tab ?? name}`;
    active ? link.setAttribute("aria-current", "page") : link.removeAttribute("aria-current");
  }

  current = screen;
  if (!roots.has(screen)) {
    const root = el("div");
    $("main").append(root);
    roots.set(screen, root);
    screen.create(root, app);
  }
  for (const [other, root] of roots) root.hidden = other !== screen;
  $("main").scrollTop = 0;
  changed("connected");
}

function onMessage(message) {
  if (message.t === "error") {
    if (message.code === "bad_hello") askName();
    else if (ERRORS[message.code]) toast(ERRORS[message.code]);
  } else if (message.t in state) {
    // A late view of a table we have already left for another.
    if (message.t === "room" && state.room && message.game !== state.room.game) return;
    state[message.t] = message;
    changed(message.t);
  }
}

function onState(connected) {
  state.connected = connected;
  changed("connected");
}

function start() {
  $("join").hidden = true;
  $("taskbar").hidden = false;
  if (connection) {
    connection.hello();
  } else {
    connection = new Connection(onMessage, onState);
    addEventListener("hashchange", route);
    document.addEventListener("visibilitychange", renderChrome);
  }
  route();
}

function askName() {
  forget("name");
  current = null;
  for (const root of roots.values()) root.hidden = true;
  $("taskbar").hidden = true;
  $("join").hidden = false;
}

$("join").onsubmit = (event) => {
  event.preventDefault();
  const name = $("join-name").value.trim();
  if (!name) return;
  save("name", name);
  start();
};

if (load("name")) start();
else askName();
