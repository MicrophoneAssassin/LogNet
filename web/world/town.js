// What every page of Bobtown shares: the signs that lead around town, the sky
// with the time and weather, and "While you were away".

import { loadJson, saveJson } from "../store.js";
import { button, el } from "../ui.js";
import { picture, SIGNS, sky as skyDrawing } from "./art.js";

const MINUTE = 60000;
// How long each part of a Bobtown day lasts, as in core/world/weather.h.
const DAY = 65 * MINUTE;
const NIGHT = 35 * MINUTE;

// The places that exist so far. The first three are parts of one page.
const PLACES = [["lake", "#shop", "Lake"], ["shop", "#shop/counter", "Shop"], ["book", "#shop/book", "Book"], ["camp", "#camp", "Camp"], ["dungeon", "#dungeon", "Woods"], ["journal", "#journal", "Journal"]];

// Adds a page's styles, and waits so that it is never seen without them.
export function style(file) {
  const link = el("link", { rel: "stylesheet", href: new URL(file, import.meta.url) });
  return new Promise((done) => {
    link.onload = link.onerror = done;
    document.head.append(link);
  });
}
await style("town.css");

const length = (minutes) => {
  const hours = Math.floor(minutes / 60);
  return hours ? `${hours} h${minutes % 60 ? ` ${minutes % 60} min` : ""}` : `${minutes} min`;
};
export { length as duration };

// "2026-12-23", as a trip's end is saved, the way this phone writes dates.
export const tripDate = (date) => new Date(`${date}T12:00`).toLocaleDateString([], { day: "numeric", month: "short", year: "numeric" });

// --- What this phone saw last, for "While you were away" ---------------------

const seen = () => loadJson("bobtown");

function remember({ trip, ms }) {
  if (document.visibilityState === "visible") saveJson("bobtown", { trip, minute: Math.floor(ms / MINUTE) });
}

// The message that asks for a page.
export const follow = (page, more) => ({ t: "follow", page, since: seen(), ...more });

// --- Times ---------------------------------------------------------------------

// Trip time now, counted on from the last message.
let world = null;
let arrived = 0;
export const tripMinute = () => (world.ms + performance.now() - arrived) / MINUTE;

// When something happened, on this phone's own clock.
export function clockTime(minute) {
  const date = new Date(Date.now() - (tripMinute() - minute) * MINUTE);
  return date.toLocaleString([], { weekday: "short", hour: "numeric", minute: "2-digit" });
}

// --- Journal lines ----------------------------------------------------------------

export const sales = ({ fish, money }) => `The shop sold ${fish} fish for $${money}.`;

// Adds up the sales, as a night away can hold many.
function awayLines(list) {
  const sold = list.filter((entry) => entry.fish);
  const lines = list.filter((entry) => entry.text).map((entry) => entry.text);
  if (sold.length) {
    const sum = (key) => sold.reduce((total, entry) => total + entry[key], 0);
    lines.unshift(sales({ fish: sum("fish"), money: sum("money") }));
  }
  return lines;
}

// --- The top of the page -------------------------------------------------------------

// Builds the top of a page and returns a function that updates it.
export function townTop(root) {
  const sky = el("div", { className: "bob-sky" });
  sky.innerHTML = `<i class="bob-dusk"></i>${skyDrawing()}`;
  const orb = sky.querySelector(".bob-orb");
  const when = el("strong");
  const next = el("span");
  const weather = el("strong");
  const later = el("span");
  const money = el("strong", { className: "bob-money" });
  sky.append(el("div", { className: "bob-board" }, el("p", {}, when, next), el("p", {}, weather, later), money));

  const signs = PLACES.map(([id, href, label]) => el("a", { href }, picture("bob-icon", "0 0 24 24", SIGNS[id]), el("span", {}, label)));
  // A number on a sign says something is waiting there.
  const badge = (id, label) => {
    const index = PLACES.findIndex(([place]) => place === id);
    const mark = el("small", { hidden: true });
    signs[index].append(mark);
    return (count) => {
      mark.hidden = !count;
      mark.textContent = count;
      signs[index].setAttribute("aria-label", count ? `${PLACES[index][2]}, ${label}: ${count}` : PLACES[index][2]);
    };
  };
  const orders = badge("shop", "orders ready");
  const atCamp = badge("camp", "waiting for you");
  const nav = el("nav", { className: "bob-signs" }, ...signs);
  nav.setAttribute("aria-label", "Bobtown");

  const awayList = el("ul");
  const awayTitle = el("p");
  let shownAway = null;
  const awayBox = el("section", { className: "bob-away", hidden: true }, el("h2", {}, "While you were away"), awayTitle, awayList, el("div", { className: "buttons" }, button("OK", () => (awayBox.hidden = true))));
  root.classList.add("bob");
  root.append(nav, sky, awayBox);

  const count = () => {
    if (!world || root.hidden) return;
    const ms = Math.max(0, world.turnMs + arrived - performance.now());
    const text = `${world.night ? "dawn" : "nightfall"} in ${length(Math.ceil(ms / MINUTE))}`;
    if (next.textContent !== text) next.textContent = text;
    // The sun, then the moon, crosses the sky as time passes.
    const along = 1 - Math.min(1, ms / (world.night ? NIGHT : DAY));
    orb.setAttribute("transform", `translate(${24 + along * 312} ${108 - Math.sin(along * Math.PI) * 36})`);
    sky.style.setProperty("--dusk", Math.max(0, 1 - Math.min(along, 1 - along) * 6).toFixed(2));
  };
  setInterval(count, 5000);

  return (state) => {
    for (const sign of signs) {
      if (sign.hash === (location.hash || "#shop")) sign.setAttribute("aria-current", "page");
      else sign.removeAttribute("aria-current");
    }
    orders(state.shop?.orders.filter(({ have, count }) => have >= count).length);
    atCamp(state.camp && state.camp.ready + (state.camp.event ? 1 : 0) + (state.camp.visitor ? 1 : 0));
    if (state.world && state.world !== world) {
      world = state.world;
      arrived = performance.now();
    }
    if (!world) return;
    remember({ trip: world.trip, ms: tripMinute() * MINUTE });
    root.classList.toggle("bob-night", world.night);
    sky.dataset.weather = world.weather;
    when.textContent = `Day ${world.day}, ${world.night ? "\u263e night" : "daytime"}`;
    weather.textContent = world.weather;
    later.textContent = `tomorrow: ${world.tomorrow.toLowerCase()}`;
    money.hidden = world.money === undefined;
    money.textContent = `$${world.money}`;
    count();
    if (state.away && state.away !== shownAway) {
      shownAway = state.away;
      awayTitle.textContent = `You were gone for ${length(shownAway.minutes)}.`;
      awayList.replaceChildren(...awayLines(shownAway.list).map((line) => el("li", {}, line)));
      awayBox.hidden = false;
    }
  };
}
