// The Start menu, a button for each open window, and the clock.

import { $, el, isNight } from "./ui.js";

const MAX_TASKS = 2; // what fits on a phone

// How rounded each iPhone screen is, as no browser says. Keyed by its size in
// CSS pixels, so phones that share a size share a radius.
const CORNERS = {
  "375x812": 42, "414x896": 41, "390x844": 47, "428x926": 53, "393x852": 55,
  "430x932": 55, "402x874": 62, "420x912": 62, "440x956": 62,
};

// 0 for a screen with square corners. Only the long iPhones have round ones.
export function screenCorner(width, height) {
  return height < width * 2 ? 0 : (CORNERS[`${width}x${height}`] ?? 47);
}

let shownTasks = "";
let nightLabel;

function openMenu(open) {
  $("start-menu").hidden = !open;
  $("start-backdrop").hidden = !open;
  $("start").setAttribute("aria-expanded", String(open));
  if (open) {
    nightLabel.textContent = isNight() ? "On" : "Off";
    $("start-items").firstElementChild.focus({ preventScroll: true });
  }
}

function item(tag, label, detail, properties) {
  const small = el("small", {}, detail);
  return el(tag, { className: "start-item", ...properties }, el("span", {}, label), small);
}

// A folder opens in place, below its own line.
function folderItems(name, entries) {
  const list = el("div", { className: "start-folder", hidden: true }, ...entries);
  const line = item("button", name, "+", { type: "button" });
  line.setAttribute("aria-expanded", "false");
  line.onclick = (event) => {
    event.stopPropagation(); // or the menu would close
    list.hidden = !list.hidden;
    line.setAttribute("aria-expanded", String(!list.hidden));
    line.lastElementChild.textContent = list.hidden ? "+" : "\u2212";
    if (!list.hidden) list.scrollIntoView({ block: "nearest" });
  };
  return [line, list];
}

// `entries` are the screens to list: { href, label, file, folder }. Those with a
// folder come after Arcade.
export function createTaskbar(entries, toggleNight) {
  // Only iPhones and iPads set this, when opened from the Home Screen. Safari's
  // own bar covers the corners otherwise.
  const corner = navigator.standalone ? screenCorner(screen.width, screen.height) : 0;
  $("taskbar").classList.toggle("curved", corner > 0);
  $("taskbar").style.setProperty("--corner", `${corner}px`);

  const night = item("button", "Night Mode", "", { type: "button", onclick: toggleNight });
  nightLabel = night.lastElementChild;
  const links = (list) => list.map(({ href, label, file }) => item("a", label, file, { href }));
  const [arcade, ...rest] = entries.filter(({ folder }) => !folder);
  const names = new Set(entries.flatMap(({ folder }) => folder ?? []));
  $("start-items").append(
    ...links([arcade]),
    ...[...names].flatMap((name) => folderItems(name, links(entries.filter(({ folder }) => folder === name)))),
    ...links(rest),
    el("hr"),
    night,
    item("button", "Shut Down...", "", { type: "button", onclick: () => $("shutdown").showModal() }),
  );
  $("start").onclick = () => openMenu($("start-menu").hidden);
  // The backdrop takes the tap, so closing the menu can't also play a card.
  $("start-backdrop").onclick = () => openMenu(false);
  $("start-items").onclick = (event) => event.target.closest(".start-item") && openMenu(false);
  $("taskbar").onkeydown = (event) => {
    if ($("start-menu").hidden) return;
    if (event.key === "Escape") {
      openMenu(false);
      $("start").focus();
    } else if (event.key === "ArrowDown" || event.key === "ArrowUp") {
      event.preventDefault();
      const items = [...document.querySelectorAll(".start-item")].filter((entry) => entry.offsetParent);
      const step = event.key === "ArrowDown" ? 1 : -1;
      const at = items.indexOf(document.activeElement);
      items.at(at < 0 ? 0 : (at + step) % items.length).focus();
    }
  };
  addEventListener("hashchange", () => openMenu(false));
  $("shutdown").onclick = () => $("shutdown").close();

  const tick = () => {
    const time = new Date().toLocaleTimeString([], { hour: "numeric", minute: "2-digit" });
    if ($("clock").textContent !== time) $("clock").textContent = time;
  };
  tick();
  setInterval(tick, 5000);
  document.addEventListener("visibilitychange", tick);
}

// `tasks` are { href, file, current, yourTurn }. The window on show comes
// first, then games waiting for this player.
export function showTasks(tasks) {
  const rank = (task) => (task.current ? 0 : task.yourTurn ? 1 : 2);
  const shown = [...tasks].sort((a, b) => rank(a) - rank(b)).slice(0, MAX_TASKS);
  const key = JSON.stringify(shown);
  if (key === shownTasks) return; // redrawing could swallow a tap
  shownTasks = key;
  $("tasks").replaceChildren(
    ...shown.map(({ href, file, current, yourTurn }) => {
      const waiting = yourTurn && !current;
      const link = el("a", { href, className: waiting ? "task waiting" : "task" }, el("span", {}, file));
      if (current) link.setAttribute("aria-current", "page");
      if (waiting) link.append(el("small", {}, "Your turn"));
      return link;
    }),
  );
}
