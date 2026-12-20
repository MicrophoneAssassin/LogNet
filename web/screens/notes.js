import { forget, loadJson, saveJson } from "../store.js";
import { ask, button, el, panel } from "../ui.js";

export const uses = ["messages", "pad"];

// Same limits as core/notes.h.
const MAX_PAD = 4000;
const MAX_MESSAGE = 240;

let app, state;
export function create(root, theApp) {
  app = theApp;
  root.append(createMessages(), createPad());
}

export function render(theState) {
  state = theState;
  if (state.messages) renderMessages();
  if (state.pad) renderPad();
}

// --- Messages ---

let list, input, sendButton, clearButton;
let shownId = 0;
// While a message is on its way: the newest id before it was sent. The text
// stays in the box until the server lists it, so a dropped connection can't
// lose it.
let sentAfter = null;

const newestId = () => state.messages.list.at(-1)?.id ?? 0;

function createMessages() {
  list = el("ul", { id: "message-list", className: "plain well" });
  input = el("input", { maxLength: MAX_MESSAGE, autocomplete: "off", placeholder: "Say something" });
  input.setAttribute("aria-label", "Message");
  sendButton = el("button", {}, "Send");
  const composer = el("form", { className: "composer" }, input, sendButton);
  composer.onsubmit = (event) => {
    event.preventDefault();
    const text = input.value.trim();
    if (!text || !state?.connected || !state.messages || sentAfter !== null) return;
    if (app.send({ t: "say", text })) {
      sentAfter = newestId();
      renderMessages();
    }
  };
  clearButton = button("Clear messages", async () => {
    const upto = newestId();
    if (await ask("Clear all messages for everyone?", "Clear")) app.send({ t: "clear", upto });
  });
  return panel("MESSAGES", list, composer, el("div", { className: "buttons" }, clearButton));
}

function messageRow({ at, name, text, mine }) {
  const when = new Date(at * 1000).toLocaleString([], { weekday: "short", hour: "numeric", minute: "2-digit" });
  return el(
    "li",
    {},
    el("div", { className: "byline" }, `${mine ? `${name} (you)` : name}${at ? `, ${when}` : ""}`),
    text,
  );
}

function renderMessages() {
  const messages = state.messages.list;
  if (sentAfter !== null) {
    if (messages.some((m) => m.mine && m.id > sentAfter)) {
      input.value = "";
      sentAfter = null;
    } else if (!state.connected) {
      sentAfter = null; // it may not have arrived, so let them send it again
    }
  }
  const wasAtEnd = list.scrollHeight - list.scrollTop - list.clientHeight < 40;
  list.replaceChildren(
    ...(messages.length ? messages.map(messageRow) : [el("li", {}, "No messages yet.")]),
  );
  if (wasAtEnd || shownId === 0) list.scrollTop = list.scrollHeight;
  shownId = newestId();
  input.readOnly = sentAfter !== null;
  sendButton.disabled = !state.connected || sentAfter !== null;
  clearButton.disabled = !state.connected || !messages.length;
}

// --- Scratchpad ---
//
// `base` is the server's version that the text in the box started from. The
// box follows the server until someone types in it. If the pad changes on the
// server after that, the player picks which text to keep.

let pad, padStatus, saveButton, undoButton, clearPadButton, conflictBox, theirs;
let base = null;
let saving = null; // text sent but not confirmed

// The server drops these characters too, so the texts stay comparable.
const clean = (text) =>
  text.replace(/[\x00-\x08\x0b-\x1f\x7f]/g, "").replace(/[\ud800-\udfff]/gu, "");
const isDirty = () => clean(pad.value) !== base.text;

function createPad() {
  pad = el("textarea", { maxLength: MAX_PAD, spellcheck: false });
  pad.setAttribute("aria-label", "Shared scratchpad");
  pad.oninput = () => {
    if (!base) return;
    keepDraft();
    renderPad();
  };
  padStatus = el("p", { className: "small" });
  padStatus.setAttribute("role", "status");
  saveButton = button("Save", savePad);
  undoButton = button("Undo", async () => {
    if (await ask("Throw away what you typed?", "Throw away")) follow();
  });
  clearPadButton = button("Clear", async () => {
    if (!(await ask("Clear the scratchpad for everyone?", "Clear"))) return;
    pad.value = "";
    keepDraft();
    savePad();
  });
  theirs = el("div", { className: "theirs well" });
  conflictBox = el(
    "div",
    { className: "conflict" },
    el("p", { className: "accent" }, "Someone else saved the pad while you were writing. Their text:"),
    theirs,
    el(
      "div",
      { className: "buttons" },
      button("Use theirs", follow),
      button("Keep mine", () => {
        base = state.pad;
        keepDraft();
        savePad();
      }),
    ),
  );
  return panel(
    "SCRATCHPAD",
    conflictBox,
    pad,
    el("div", { className: "buttons" }, saveButton, undoButton, clearPadButton),
    padStatus,
  );
}

// A draft is kept on the phone, because phones reload pages after sleeping.
function keepDraft() {
  if (isDirty()) saveJson("draft", { v: base.v, base: base.text, text: pad.value });
  else forget("draft");
}

// Shows the server's text, dropping any draft.
function follow() {
  base = state.pad;
  if (pad.value !== base.text) pad.value = base.text;
  keepDraft();
  renderPad();
}

function savePad() {
  const text = clean(pad.value);
  if (app.send({ t: "pad", v: base.v, text })) saving = text;
  renderPad();
}

function renderPad() {
  const server = state.pad;
  if (!base) {
    const draft = loadJson("draft");
    base = draft ? { v: draft.v, text: draft.base } : server;
    pad.value = draft ? draft.text : server.text;
  }
  const moved = server.v !== base.v || server.text !== base.text;
  if (moved && (!isDirty() || clean(pad.value) === server.text)) {
    saving = null;
    return follow();
  }
  if (moved && saving === server.text) {
    // Our own save came back, but more has been typed since.
    base = server;
    keepDraft();
  }
  if (!moved && !isDirty()) saving = null;

  const conflict = server.v !== base.v || server.text !== base.text;
  const dirty = isDirty();
  conflictBox.hidden = !conflict;
  theirs.textContent = server.text || "(empty)";
  saveButton.disabled = !state.connected || !dirty || conflict;
  undoButton.disabled = !dirty || conflict;
  clearPadButton.disabled = !state.connected || conflict || !server.text;
  const count = `${pad.value.length} of ${MAX_PAD} characters.`;
  padStatus.textContent = dirty
    ? `Not saved yet. ${count}`
    : server.by
      ? `Saved by ${server.by}. ${count}`
      : "Anyone can write here. Tap Save to share it.";
}
