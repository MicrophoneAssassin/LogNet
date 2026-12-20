// Connection to the hub. Reconnects by itself and whenever the page is shown
// again, because phones sleep during the other player's turn.

// For the simulator: ?player=2 gives a second tab its own identity, since tabs
// on the same address share local storage.
const suffix = new URLSearchParams(location.search).get("player") ?? "";
const TOKEN_KEY = `lognet.token${suffix}`;
const NAME_KEY = `lognet.name${suffix}`;

const PONG_WAIT_MS = 2000;
const RETRY_MS = [250, 500, 1000, 2000, 4000];

function loadToken() {
  let token = localStorage.getItem(TOKEN_KEY);
  if (!token) {
    // crypto.randomUUID needs HTTPS; getRandomValues does not.
    const bytes = crypto.getRandomValues(new Uint8Array(16));
    token = Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
    localStorage.setItem(TOKEN_KEY, token);
  }
  return token;
}

export const savedName = () => localStorage.getItem(NAME_KEY);
export const saveName = (name) => localStorage.setItem(NAME_KEY, name);

export class Connection {
  #socket = null;
  #attempt = 0;
  #retryTimer = 0;
  #pongTimer = 0;

  // onMessage(message) gets every server message except pongs.
  // onState(connected) is called when the connection comes or goes.
  constructor(game, onMessage, onState) {
    this.game = game;
    this.onMessage = onMessage;
    this.onState = onState;
    const wake = () => document.visibilityState === "visible" && this.#check();
    document.addEventListener("visibilitychange", wake);
    addEventListener("pageshow", wake);
    addEventListener("online", wake);
    this.#connect();
  }

  send(message) {
    if (this.#socket?.readyState !== WebSocket.OPEN) return false;
    this.#socket.send(JSON.stringify(message));
    return true;
  }

  #connect() {
    clearTimeout(this.#retryTimer);
    const socket = new WebSocket(`ws://${location.host}/ws`);
    this.#socket = socket;
    socket.onopen = () => {
      this.send({ t: "hello", token: loadToken(), name: savedName() });
      this.send({ t: "open", game: this.game });
    };
    socket.onmessage = (event) => {
      if (socket !== this.#socket) return;
      this.#attempt = 0;
      clearTimeout(this.#pongTimer);
      const message = JSON.parse(event.data);
      if (message.t === "welcome") this.onState(true);
      if (message.t !== "pong") this.onMessage(message);
    };
    socket.onclose = () => this.#lost(socket);
  }

  #lost(socket) {
    if (socket !== this.#socket) return; // already replaced
    this.#socket = null;
    clearTimeout(this.#pongTimer);
    this.onState(false);
    const delay = RETRY_MS[Math.min(this.#attempt++, RETRY_MS.length - 1)];
    this.#retryTimer = setTimeout(() => this.#connect(), delay);
  }

  // After sleep a socket can look open but be dead, so ask for proof.
  #check() {
    const socket = this.#socket;
    if (!socket) {
      this.#attempt = 0;
      this.#connect();
    } else if (this.send({ t: "ping" })) {
      clearTimeout(this.#pongTimer);
      this.#pongTimer = setTimeout(() => {
        this.#lost(socket);
        socket.close();
      }, PONG_WAIT_MS);
    }
  }
}
