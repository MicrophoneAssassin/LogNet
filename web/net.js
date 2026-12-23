// Connection to the hub. Reconnects by itself and whenever the page is shown
// again, because phones sleep during the other player's turn.

import { load, save } from "./store.js";

const CONNECT_WAIT_MS = 5000;
const PONG_WAIT_MS = 2000;
const HEARTBEAT_MS = 10000;
const RETRY_MS = [250, 500, 1000, 2000, 4000];

function loadToken() {
  let token = load("token");
  if (!token) {
    // crypto.randomUUID needs HTTPS; getRandomValues does not.
    const bytes = crypto.getRandomValues(new Uint8Array(16));
    token = Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
    save("token", token);
  }
  return token;
}

export class Connection {
  #socket = null;
  #game = null;
  #page = null;
  #attempt = 0;
  #retryTimer = 0;
  #deadline = 0; // the socket is given up if nothing arrives before this fires

  // onMessage(message) gets every server message except pongs.
  // onState(connected) is called when the connection comes or goes.
  constructor(onMessage, onState) {
    this.onMessage = onMessage;
    this.onState = onState;
    const wake = () => document.visibilityState === "visible" && this.#check();
    document.addEventListener("visibilitychange", wake);
    addEventListener("pageshow", wake);
    addEventListener("online", wake);
    // Notices when someone walks out of range while nothing is happening.
    setInterval(wake, HEARTBEAT_MS);
    this.#connect();
  }

  send(message) {
    if (this.#socket?.readyState !== WebSocket.OPEN) return false;
    this.#socket.send(JSON.stringify(message));
    return true;
  }

  // Follows a game's table, again after every reconnect.
  open(game) {
    this.#game = game;
    this.send({ t: "open", game });
  }

  // Follows a page of Bobtown, again after every reconnect. `request` returns the
  // message to send, as what to ask for changes meanwhile. Null stops.
  follow(request) {
    if (!request && !this.#page) return;
    this.#page = request;
    this.send(request?.() ?? { t: "follow", page: "" });
  }

  // Introduces this player. Also used to change the name.
  hello() {
    this.send({ t: "hello", token: loadToken(), name: load("name"), time: Date.now() });
  }

  #connect() {
    clearTimeout(this.#retryTimer);
    const socket = new WebSocket(`ws://${location.host}/ws`);
    this.#socket = socket;
    this.#expectReply(CONNECT_WAIT_MS);
    socket.onopen = () => {
      if (socket !== this.#socket) return;
      this.hello();
      if (this.#game) this.open(this.#game);
      if (this.#page) this.follow(this.#page);
    };
    socket.onmessage = (event) => {
      if (socket !== this.#socket) return;
      this.#attempt = 0;
      clearTimeout(this.#deadline);
      const message = JSON.parse(event.data);
      if (message.t === "welcome") this.onState(true);
      if (message.t !== "pong") this.onMessage(message);
    };
    socket.onclose = () => this.#lost(socket);
  }

  #expectReply(wait) {
    const socket = this.#socket;
    clearTimeout(this.#deadline);
    this.#deadline = setTimeout(() => {
      this.#lost(socket);
      socket.close();
    }, wait);
  }

  #lost(socket) {
    if (socket !== this.#socket) return; // already replaced
    this.#socket = null;
    clearTimeout(this.#deadline);
    this.onState(false);
    const delay = RETRY_MS[Math.min(this.#attempt++, RETRY_MS.length - 1)];
    this.#retryTimer = setTimeout(() => this.#connect(), delay);
  }

  // After sleep a socket can look open but be dead, so ask for proof.
  #check() {
    if (!this.#socket) {
      this.#attempt = 0;
      this.#connect();
    } else if (this.send({ t: "ping" })) {
      this.#expectReply(PONG_WAIT_MS);
    }
  }
}
