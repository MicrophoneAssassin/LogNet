import { forget, loadJson, saveJson } from "../store.js";
import { ask, button, el, panel } from "../ui.js";

export const uses = ["checklist", "pad"];

// Same limits as core/notes.h.
const MAX_PAD = 4000;
const MAX_ITEM = 80;
const MAX_ITEMS = 50;

let app, state;
export function create(root, theApp) {
  app = theApp;
  root.append(createChecklist(), createPad());
}

export function render(theState) {
  state = theState;
  if (state.checklist) renderChecklist();
  if (state.pad) renderPad();
}

// --- Checklist ---

let list, input, addButton, removeButton;
// While a new item is on its way: the newest id before it was sent. The text
// stays in the box until the server lists it, so a dropped connection can't
// lose it.
let sentAfter = null;

const newestId = () => state.checklist.list.at(-1)?.id ?? 0;

function createChecklist() {
  list = el("ul", { id: "checklist", className: "plain well" });
  input = el("input", { maxLength: MAX_ITEM, autocomplete: "off", placeholder: "Add an item" });
  input.setAttribute("aria-label", "New item");
  addButton = el("button", {}, "Add");
  const composer = el("form", { className: "composer" }, input, addButton);
  composer.onsubmit = (event) => {
    event.preventDefault();
    const text = input.value.trim();
    if (!text || addButton.disabled || !state?.checklist) return;
    if (app.send({ t: "add", text })) {
      sentAfter = newestId();
      renderChecklist();
    }
  };
  removeButton = button("Remove ticked", async () => {
    const ids = state.checklist.list.filter((item) => item.done).map((item) => item.id);
    const what = ids.length === 1 ? "the ticked item" : `${ids.length} ticked items`;
    if (await ask(`Remove ${what} for everyone?`, "Remove")) app.send({ t: "remove", ids });
  });
  return panel("CHECKLIST", list, composer, el("div", { className: "buttons" }, removeButton));
}

function itemRow({ id, name, text, done, doneBy }) {
  const box = el("input", { type: "checkbox", id: `item-${id}`, checked: done, disabled: !state.connected });
  box.onchange = () => {
    // The server's reply redraws the list. Without one, undo the tick.
    if (!app.send({ t: "check", id, done: box.checked })) box.checked = done;
  };
  return el(
    "li",
    { className: done ? "done" : "" },
    el(
      "label",
      {},
      box,
      el("span", {}, el("span", { className: "item" }, text), el("small", {}, done ? `Done by ${doneBy}` : `Added by ${name}`)),
    ),
  );
}

function renderChecklist() {
  const items = state.checklist.list;
  const full = items.length >= MAX_ITEMS;
  const arrived = sentAfter !== null && items.some((item) => item.mine && item.id > sentAfter);
  if (arrived) input.value = "";
  // If it may not have arrived, let them send it again.
  if (arrived || full || !state.connected) sentAfter = null;

  const focused = list.contains(document.activeElement) ? document.activeElement.id : null;
  const scroll = list.scrollTop;
  list.replaceChildren(...(items.length ? items.map(itemRow) : [el("li", {}, "Nothing to do. Go sit by the fire.")]));
  list.scrollTop = arrived ? list.scrollHeight : scroll;
  if (focused) document.getElementById(focused)?.focus({ preventScroll: true });

  input.readOnly = sentAfter !== null;
  input.placeholder = full ? "The list is full" : "Add an item";
  addButton.disabled = !state.connected || full || sentAfter !== null;
  removeButton.disabled = !state.connected || !items.some((item) => item.done);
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
