// What every page of Bobtown shares: the sky with the time and weather, the way
// to the other pages, and "While you were away".

import { loadJson, saveJson } from "../store.js";
import { button, el } from "../ui.js";

const MINUTE = 60000;

// The pages that exist so far.
const PAGES = [["#shop", "Tackle Shop"], ["#journal", "Journal"]];

const SKY = `
<svg viewBox="0 0 360 120" preserveAspectRatio="xMidYMax slice" aria-hidden="true">
  <circle class="bob-sun" cx="300" cy="30" r="15"/>
  <path class="bob-moon" d="M306 14a17 17 0 1 0 10 27a14 14 0 0 1-10-27z"/>
  <g class="bob-stars"><path d="M40 20h2v2h-2zM92 38h2v2h-2zM138 14h2v2h-2zM184 34h2v2h-2zM228 12h2v2h-2zM258 44h2v2h-2zM16 48h2v2h-2z"/></g>
  <g class="bob-clouds"><path d="M50 40h70a11 11 0 0 0-8-19a18 18 0 0 0-33-5a14 14 0 0 0-22 7a9 9 0 0 0-7 17z"/><path d="M190 32h54a9 9 0 0 0-6-15a14 14 0 0 0-26-4a11 11 0 0 0-17 5a7 7 0 0 0-5 14z"/></g>
  <path class="bob-rain" d="M30 48l-6 16M70 50l-6 16M110 46l-6 16M150 52l-6 16M190 44l-6 16M230 50l-6 16M270 46l-6 16M310 52l-6 16M345 44l-6 16"/>
  <path class="bob-wind" d="M20 50h90q14 0 12-10t-13-5M130 62h110q14 0 12-10t-13-5M260 40h60"/>
  <path class="bob-hills" d="M0 92L30 66L52 82L92 48L132 84L168 62L206 88L250 54L292 86L324 66L360 88V120H0Z"/>
  <path class="bob-pines" d="M8 100l9-24 9 24zM28 102l7-19 7 19zM318 102l9-26 9 26zM338 104l8-20 8 20zM302 104l6-16 6 16z"/>
  <path class="bob-shack" d="M52 102V86l15-9 15 9v16z"/><path class="bob-window" d="M62 88h10v7H62z"/>
  <path class="bob-lake" d="M0 100H360V120H0Z"/>
  <path class="bob-glint" d="M110 107h34M170 113h46M240 106h28M60 114h26M290 113h30"/>
  <path class="bob-fog" d="M0 72H230M80 82H360M0 92H290M120 62H360"/>
</svg>`;

const length = (minutes) => {
  const hours = Math.floor(minutes / 60);
  return hours ? `${hours} h${minutes % 60 ? ` ${minutes % 60} min` : ""}` : `${minutes} min`;
};
export { length as duration };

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
export function townTop(root, page) {
  const link = el("link", { rel: "stylesheet", href: new URL("town.css", import.meta.url) });
  const sky = el("div", { className: "bob-sky" });
  sky.innerHTML = SKY;
  const when = el("strong");
  const next = el("span");
  const weather = el("span");
  const later = el("span");
  const money = el("strong", { className: "bob-money" });
  const board = el("div", { className: "bob-board" }, el("p", {}, when, next), el("p", {}, weather, later), money);
  const tabs = el("nav", { className: "bob-pages" });
  tabs.setAttribute("aria-label", "Bobtown");
  tabs.append(
    ...PAGES.map(([href, label]) => {
      const tab = el("a", { className: "button", href }, label);
      if (href === page) tab.setAttribute("aria-current", "page");
      return tab;
    }),
  );
  const awayList = el("ul");
  const awayTitle = el("h2");
  let shownAway = null;
  const awayBox = el("section", { className: "window bob-away", hidden: true }, awayTitle, awayList);
  awayBox.append(el("div", { className: "buttons" }, button("OK", () => (awayBox.hidden = true))));
  root.classList.add("bob");
  root.append(link, el("div", { className: "bob-top" }, sky, board), ...(PAGES.length > 1 ? [tabs] : []), awayBox);

  const count = () => {
    if (!world || root.hidden) return;
    const left = Math.max(0, Math.ceil((world.turnMs + arrived - performance.now()) / MINUTE));
    const text = `${world.night ? "dawn" : "nightfall"} in ${length(left)}`;
    if (next.textContent !== text) next.textContent = text;
  };
  setInterval(count, 5000);

  return (state) => {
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
      awayTitle.textContent = `WHILE YOU WERE AWAY (${length(shownAway.minutes)})`;
      awayList.replaceChildren(...awayLines(shownAway.list).map((line) => el("li", {}, line)));
      awayBox.hidden = false;
    }
  };
}
