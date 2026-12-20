// Small helpers for building pages. Text always goes in as text, never as HTML,
// so nothing a player types can run as code.

export const $ = (id) => document.getElementById(id);

// el("p", { className: "small" }, "Hello ", el("b", {}, "you"))
export function el(tag, properties = {}, ...children) {
  const element = Object.assign(document.createElement(tag), properties);
  element.append(...children);
  return element;
}

export function button(label, onclick, properties = {}) {
  return el("button", { type: "button", onclick, ...properties }, label);
}

export function panel(title, ...children) {
  return el("section", { className: "window" }, el("h2", {}, title), ...children);
}

export const isNight = () => document.body.classList.contains("night-mode");

// A seated player's name, for lists.
export const playerName = ({ name, bot, online }) => `${name}${bot ? " (bot)" : online ? "" : " - offline"}`;

// Asks before something that can't be undone. Resolves to true or false.
export function ask(text, yes) {
  const dialog = $("ask");
  $("ask-text").textContent = text;
  $("ask-yes").textContent = yes;
  dialog.showModal();
  return new Promise((resolve) => {
    // The close event can come late, or not at all in a tab that isn't being
    // drawn, so the answer is taken from the button. Esc and Back only close.
    dialog.firstElementChild.onsubmit = (event) => resolve(event.submitter?.value === "yes");
    dialog.onclose = () => resolve(false);
  });
}

let toastTimer = 0;
export function toast(text) {
  $("toast").textContent = text;
  $("toast").hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => ($("toast").hidden = true), 5000);
}
