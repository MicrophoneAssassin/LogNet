// The shell: joining, what the taskbar shows, and passing server messages to
// the screen on show. Each screen exports:
//   uses             kinds of server message it shows
//   create(root, app)  builds it once, the first time it is opened
//   render(state)    called when it opens and when anything it uses changes
// Those of Bobtown are only fetched when first opened, and also export:
//   follow()         the message that asks the server for the page
//   refused(code)    optional: called with every error

import { Connection } from "./net.js";
import { forget, load, save } from "./store.js";
import { createTaskbar, showTasks } from "./taskbar.js";
import { setTheme, tintBrowser } from "./themes.js";
import { $, el, isNight, toast } from "./ui.js";
import { games, tableOf } from "./games/catalog.js";
import * as loading from "./screens/loading.js";
import * as arcade from "./screens/arcade.js";
import * as config from "./screens/config.js";
import * as notes from "./screens/notes.js";
import * as ref from "./screens/ref.js";
import * as table from "./screens/table.js";
import * as tasks from "./screens/tasks.js";

const SCREENS = {
  arcade: { screen: arcade, label: "Arcade", title: "LOGNET.EXE" },
  notes: { screen: notes, label: "Notes", title: "NOTES.TXT" },
  ref: { screen: ref, label: "Ref", title: "REF.HTM" },
  config: { screen: config, label: "Config", title: "CONFIG.SYS" },
  tasks: { screen: tasks, label: "Task Manager", title: "TASKS.EXE" },
  game: { screen: table }, // #game/tictactoe
  // `again` is new for each try, as browsers remember a file that failed.
  shop: { load: (again) => import(`./world/shop.js${again}`), label: "Tackle Shop", title: "TACKLE.EXE", folder: "Bobtown" },
  camp: { load: (again) => import(`./world/camp.js${again}`), label: "Camp", title: "CAMP.EXE", folder: "Bobtown" },
  // `table` is the game whose table the page shows.
  dungeon: { load: (again) => import(`./world/dungeon.js${again}`), label: "Dungeon", title: "DUNGEON.EXE", folder: "Bobtown", table: "dungeon" },
  journal: { load: (again) => import(`./world/journal.js${again}`), label: "Journal", title: "JOURNAL.LOG", folder: "Bobtown" },
};

const ERRORS = {
  seat_taken: "Someone else just took that seat.",
  already_seated: "You already have a seat here. Leave it first.",
  in_progress: "That game has already started.",
  illegal: "That move isn't allowed.",
  list_full: "The checklist is full. Remove some ticked items first.",
  no_money: "There isn't enough money in the till.",
  no_bait: "That bait has run out.",
  no_fish: "There aren't enough of those fish.",
  order_gone: "That order is gone. Someone may have just filled it.",
  enough: "The bait box is full.",
  no_wood: "There isn't enough wood.",
  no_food: "There isn't enough food.",
  busy: "Your camper is already on a job.",
  built: "That is already built.",
  camp_full: "Every camper's spot is taken.",
  meals_full: "There's no room for more of that meal.",
  storage_full: "The food store is full.",
  no_tokens: "There aren't enough tokens.",
  no_materials: "There aren't enough materials.",
  visitor_gone: "That visitor has moved on.",
  event_gone: "Too late, that has passed.",
  cannot_afford: "There isn't enough for that.",
  no_gear: "Someone else just took that gear.",
  no_meal: "That meal has been eaten.",
  heroes_full: "There's no room for more heroes on this trip.",
  not_saved: "That could not be saved, so nothing changed.",
};

// The latest message of each kind, plus whether we are connected.
const state = { connected: false, hub: null, pad: null, checklist: null, room: null, status: null, world: null, journal: null, away: null, shop: null, camp: null, dungeon: null, trip: null, cast: null, catch: null };
const roots = new Map();
let connection = null;
let webVersion = null; // of the box's web files when this page first connected
let current = null;
let tries = 0;
let shut = false; // Bobtown can't be opened, and the loading screen says why
let currentTask = null; // the taskbar button of the window on show

const app = {
  // Returns false if it could not be sent because the connection is down.
  send: (message) => connection.send(message),
  // Asks for the page again, when what it wants to see has changed.
  refollow: () => connection.follow(current.follow),
  rename(name) {
    save("name", name);
    connection.hello();
  },
  toggleNight() {
    localStorage.setItem("lognet.night", isNight() ? "0" : "1");
    document.body.classList.toggle("night-mode");
    tintBrowser();
    changed("connected");
  },
  pickTheme(id) {
    setTheme(id);
    changed("connected");
  },
};

function renderChrome() {
  const status = $("connection");
  const saving = state.hub?.saved ?? true;
  const text = !state.connected ? "Reconnecting…" : saving ? "Online" : "Not saving!";
  if (status.textContent !== text) status.textContent = text; // screen readers announce each change
  status.classList.toggle("bad", !state.connected || !saving);

  // The window on show, plus every game this player is sitting in.
  const seated = (state.hub?.games ?? [])
    .filter((game) => tableOf(game.id) && game.you !== null)
    .map(({ id, yourTurn }) => ({ ...tableOf(id), yourTurn }));
  if (currentTask) {
    const tasks = seated.filter((task) => task.href !== currentTask.href);
    showTasks([{ ...currentTask, current: true }, ...tasks]);
  }
}

function changed(kind) {
  renderChrome();
  if (kind === "connected" || current?.uses.includes(kind)) current?.render(state);
}

// Fetches a page of Bobtown while the loading screen is on show.
function fetchScreen(entry) {
  if (entry.fetching) return;
  entry.fetching = true;
  loading.waiting();
  entry
    .load(tries ? `?try=${tries}` : "")
    .then((screen) => (entry.screen = screen))
    .catch(() => {
      tries++;
      loading.failed(() => fetchScreen(entry));
    })
    .finally(() => {
      entry.fetching = false;
      if (current === loading && entry.screen) route();
    });
}

function route() {
  let [name, game] = location.hash.slice(1).split("/");
  if (!SCREENS[name] || (name === "game" && !games[game])) name = "arcade";
  const { screen = loading, title = games[game]?.file } = SCREENS[name];

  const tableId = name === "game" ? game : SCREENS[name].table;
  if (tableId) {
    if (state.room?.game !== tableId) state.room = null;
    connection.open(tableId);
  }
  connection.follow(screen.follow);
  if (screen === loading) fetchScreen(SCREENS[name]);
  $("title").textContent = `[${title}]`;
  currentTask = { href: name === "game" ? `#game/${game}` : `#${name}`, file: title };
  shut = false;
  show(screen);
}

function show(screen) {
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
    else if (message.code === "unreadable") {
      if (!current?.follow) return;
      shut = true;
      loading.shut(route);
      show(loading);
    } else if (ERRORS[message.code]) toast(ERRORS[message.code]);
    current?.refused?.(message.code);
  } else if (message.t === "welcome") {
    // The box was updated while this page was open, so its code is out of date.
    if (webVersion && message.web && message.web !== webVersion) location.reload();
    webVersion = message.web;
  } else if (message.t === "news") {
    toast(message.text);
  } else if (message.t in state) {
    // What was known of the last trip's places no longer holds.
    if (message.t === "world" && state.world && message.trip !== state.world.trip) state.shop = state.camp = state.dungeon = null;
    // A late view of a table we have already left for another.
    if (message.t === "room" && state.room && message.game !== state.room.game) return;
    state[message.t] = message;
    if (message.t === "world" && shut) return route();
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
    const entries = Object.entries(SCREENS).filter(([, { label }]) => label);
    createTaskbar(entries.map(([name, { label, title, folder }]) => ({ href: `#${name}`, label, file: title, folder })), app.toggleNight);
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
