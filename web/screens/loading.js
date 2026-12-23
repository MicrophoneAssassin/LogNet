// Stands in for a screen that is still on its way from the box.

import { button, el } from "../ui.js";

export const uses = [];

let text, retry;

export function create(root) {
  text = el("p");
  text.setAttribute("role", "status");
  retry = el("div", { className: "buttons" });
  root.append(el("section", { className: "window" }, text, retry));
}

let pending = () => {};
export const render = () => pending();

export function waiting() {
  pending = () => {
    text.textContent = "Loading…";
    retry.replaceChildren();
  };
  if (text) pending();
}

// The box has a trip it can't read, so Bobtown is shut.
export function shut(again) {
  pending = () => {
    text.textContent = "The box can't read Bobtown's saved trip. It is kept safe, and newer firmware may open it. To begin again without it, go to Config.";
    retry.replaceChildren(button("Try again", again), button("Config", () => (location.hash = "#config")));
  };
  if (text) pending();
}

export function failed(again) {
  pending = () => {
    text.textContent = "This page didn't arrive. Move closer to the box, then try again.";
    retry.replaceChildren(button("Try again", again));
  };
  pending();
}
