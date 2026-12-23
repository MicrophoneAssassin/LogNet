// The tackle shop: fishing the lake, the shelf and its orders, and the book of
// what everyone has learned about the fish.

import { load, save } from "../store.js";
import { ask, button, el } from "../ui.js";
import { Reel } from "./reel.js";
import { duration, follow as askFor, townTop, tripMinute } from "./town.js";

export const uses = ["world", "shop", "cast", "catch", "away"];

const SPOTS = ["Dock", "Reeds", "Rocks", "Island"];
const DEPTHS = ["Shallow", "Middle", "Deep"];
const BAITS = ["Worm", "Corn", "Minnow", "Crayfish", "Firefly"];
const LOVES = ["worms", "corn", "minnows", "crayfish", "fireflies"];
const TIMES = ["day or night", "by day", "at night"];
const PRICES = ["Low", "Fair", "High"];
const GEAR = ["Rod", "Stockroom", "Boat"];
const GEAR_HELP = ["Big fish pull less hard.", "Holds more fish, and brings bigger orders.", "Reaches more of the lake."];
// The boat each needs, as in core/world/shop.cpp.
const SPOT_BOAT = [0, 0, 1, 3];
const DEPTH_BOAT = [0, 0, 2];
const ASK_ABOVE = 20; // dollars that anyone may spend without being asked
const MAP = [[74, 134], [44, 62], [238, 146], [262, 56]]; // where the spots are

// Body length and height, tail, and back fin, enough to tell twelve apart.
const SHAPES = [
  [50, 34, 0, 1], [56, 24, 0, 2], [54, 32, 0, 1], [56, 22, 1, 0], [66, 32, 0, 3], [64, 24, 0, 2],
  [68, 28, 0, 2], [66, 20, 0, 1], [70, 20, 0, 2], [76, 22, 1, 1], [84, 15, 0, 0], [90, 14, 2, 4],
];
const FINS = ["M58 0q8-9 16-1", "M36 0q10-14 24-2", "M32 0l6-11 5 6 5-6 5 6 6 4", "M28 0q12-12 36-3", "M20-1l4-6 5 6 5-6 5 6 5-5 5 6"];

function fishPicture(index, className = "fish") {
  const [length, height, tail, fin] = SHAPES[index];
  const left = 50 - length / 2;
  const right = left + length;
  const tails = [`M${right - 6} 25l14-11-4 11 4 11z`, `M${right - 7} 25l12-9q5 9 0 18z`, `M${right - 6} 25l17-14-8 14 4 7z`];
  const span = el("span", { className });
  span.innerHTML = `<svg viewBox="0 0 100 50" aria-hidden="true"><g transform="translate(0 ${25 - height / 2 + 2})"><path d="${FINS[fin]}" class="fin"/></g><path class="fin" d="${tails[tail]}"/><ellipse cx="50" cy="25" rx="${length / 2}" ry="${height / 2}"/><path class="belly" d="M${left + 4} ${25 + height / 6}Q50 ${25 + height * 0.62} ${right - 6} ${25 + height / 8}"/><circle class="eye" cx="${left + length * 0.16}" cy="${25 - height * 0.12}" r="2.4"/></svg>`;
  return span;
}

const pounds = (tenths) => `${(tenths / 10).toFixed(1)} lb`;

let app, state, top, pageTabs, pages;
let page = "lake";
// Taps wait for the server's answer, so buying twice takes two decisions.
let waiting = false;

export const follow = () => askFor("shop");

function act(message) {
  if (waiting || !app.send({ t: "do", ...message })) return;
  waiting = true;
  draw();
}

export function refused(code) {
  waiting = false;
  if (phase === "asked") phase = null;
  if (phase === "sent" && code === "cast_gone") {
    landed = false;
    phase = "over";
    story.textContent = "It got away while the phone was out of touch.";
  }
  if (state) draw();
}

// --- The lake -------------------------------------------------------------------

let spots, depths, baits, buyBait, castButton, lakeNote, map, sheet;
let choice = { spot: 0, depth: 0, bait: 0 };

const choices = (names, key) =>
  names.map((name, index) => {
    const pick = el("button", { type: "button", onclick: () => choose(key, index) }, el("span", {}, name), el("small"));
    return pick;
  });

function choose(key, index) {
  choice = { ...choice, [key]: index };
  draw();
}

const group = (label, buttons) => {
  const box = el("div", { className: "shop-picks" }, ...buttons);
  box.setAttribute("role", "group");
  box.setAttribute("aria-label", label);
  return box;
};

function createLake() {
  map = el("div", { className: "shop-map" });
  map.innerHTML = `<svg viewBox="0 0 320 190" aria-hidden="true">
    <path class="shore" d="M0 0H320V190H0Z"/>
    <path class="water" d="M24 40Q40 8 110 16T230 14Q300 18 306 70T290 160Q250 186 170 178T60 178Q14 160 18 110T24 40Z"/>
    <path class="depth" d="M90 66Q140 40 196 52T236 108Q210 140 150 134T84 108T90 66Z"/><path class="depth" d="M124 78Q156 64 186 76T190 108Q160 120 134 108T124 78Z"/>
    <path class="plank" d="M56 184l8-44h20l-6 44z"/><path class="plank" d="M52 150h44v5H52z"/>
    <path class="reeds" d="M28 84V56M34 88V50M41 90V58M48 88V48M55 86V56M61 82V52"/>
    <path class="rocks" d="M210 160l10-14 12 4 8-12 16 8 8 16z"/>
    <path class="island" d="M236 64q6-16 28-16t26 14q-6 10-28 10t-26-8z"/><path class="reeds" d="M264 52V30M264 30l-9 10M264 30l9 10M264 22l-7 9M264 22l7 9"/>
  </svg>`;
  spots = choices(SPOTS, "spot");
  spots.forEach((spot, i) => {
    spot.className = "shop-spot";
    spot.style.left = `${(MAP[i][0] / 320) * 100}%`;
    spot.style.top = `${(MAP[i][1] / 190) * 100}%`;
  });
  map.append(...spots);
  depths = choices(DEPTHS, "depth");
  baits = choices(BAITS, "bait");
  buyBait = button("", () => {
    const { bait } = choice;
    act({ do: "bait", bait, from: state.shop.bait[bait].left });
  });
  castButton = button("Cast", startCast, { className: "shop-cast" });
  lakeNote = el("p", { className: "shop-note" });
  sheet = createSheet();
  const setup = el("div", { className: "shop-setup" }, el("h3", {}, "How deep"), group("Depth", depths), el("h3", {}, "Bait"), group("Bait", baits), buyBait, castButton, lakeNote);
  return el("section", { className: "window shop-lake" }, el("h2", {}, "THE LAKE"), map, setup, sheet);
}

function drawLake() {
  const { shop, connected } = state;
  const boat = shop.gear[2].level;
  if (SPOT_BOAT[choice.spot] > boat) choice.spot = 0;
  if (DEPTH_BOAT[choice.depth] > boat) choice.depth = 0;
  const busy = phase !== null;
  const mark = (buttons, key, locked, detail) =>
    buttons.forEach((pick, i) => {
      pick.setAttribute("aria-pressed", String(choice[key] === i));
      pick.disabled = busy || locked(i);
      pick.lastChild.textContent = detail(i);
    });
  const others = (i) => shop.fishing.filter(({ spot }) => spot === i).map(({ name }) => name).join(", ");
  mark(spots, "spot", (i) => SPOT_BOAT[i] > boat, (i) => (SPOT_BOAT[i] > boat ? "needs a boat" : others(i)));
  mark(depths, "depth", (i) => DEPTH_BOAT[i] > boat, (i) => (DEPTH_BOAT[i] > boat ? "needs a boat" : ""));
  mark(baits, "bait", () => false, (i) => (i ? String(shop.bait[i].left) : "plenty"));
  baits.forEach((pick, i) => pick.setAttribute("aria-label", `${BAITS[i]}, ${i ? `${shop.bait[i].left} left` : "never runs out"}`));

  const { left, price } = shop.bait[choice.bait];
  buyBait.hidden = busy || choice.bait === 0;
  buyBait.textContent = `Buy ${shop.pack} ${BAITS[choice.bait].toLowerCase()} for $${price}`;
  buyBait.disabled = !connected || waiting || state.world.money < price;
  castButton.hidden = busy;
  castButton.disabled = !connected || waiting || left === 0;
  castButton.textContent = left === 0 ? "No bait left" : "Cast";
  const full = shop.held >= shop.room;
  const names = shop.fishing.map(({ name, spot }) => `${name} is fishing the ${SPOTS[spot].toLowerCase()}.`);
  if (full) names.unshift("The stockroom is full, so a catch goes back in the lake.");
  lakeNote.textContent = names.join(" ");
  lakeNote.hidden = busy || !names.length;
}

// --- One cast -----------------------------------------------------------------------
//
// phase: null, "asked", "waiting" for a bite, "reeling", "sent" the result, "over"

// Browsers complain about buzzing before the first touch, and iPhones never do.
const buzz = (ms) => navigator.userActivation?.hasBeenActive && navigator.vibrate?.(ms);

let phase = null;
let cast = null;
let reel = null;
let holding = false;
let frame = 0;
let last = 0;
let biteAt = 0;
let landed = false;
let sold = false;
let seenCast = null, seenCatch = null, pendingCatch = null;
let title, story, water, shadow, bar, word, hold, sheetButtons, easy, picture;

const ENDINGS = {
  snapped: "Snap! The line broke. Let go sooner when it runs.",
  slack: "The line went slack, and it shook off the hook.",
  far: "It ran out all your line. Reel whenever it rests.",
};

function createSheet() {
  title = el("h3");
  title.setAttribute("role", "status");
  story = el("p");
  picture = el("div", { className: "shop-caught" });
  shadow = el("i");
  water = el("div", { className: "shop-water" }, el("span", {}, "you"), shadow);
  water.setAttribute("aria-hidden", "true");
  bar = el("i");
  word = el("b");
  const strain = el("div", { className: "shop-strain" }, bar, word);
  hold = el("button", { type: "button", className: "shop-hold" }, "Hold to reel");
  const press = (on) => (event) => {
    event.preventDefault();
    if (on && event.pointerId !== undefined && event.isTrusted) hold.setPointerCapture(event.pointerId);
    grip(on);
  };
  hold.onpointerdown = press(true);
  hold.onpointerup = hold.onpointercancel = hold.onlostpointercapture = press(false);
  hold.oncontextmenu = (event) => event.preventDefault(); // a long press on Android
  hold.onkeydown = (event) => (event.key === " " || event.key === "Enter") && press(true)(event);
  hold.onkeyup = press(false);
  easy = el("input", { type: "checkbox", checked: load("easyreel") === "1", onchange: () => save("easyreel", easy.checked ? "1" : "0") });
  sheetButtons = el("div", { className: "buttons" });
  // Phones sleep, and the fish doesn't wait.
  document.addEventListener("visibilitychange", () => {
    if (document.hidden && (phase === "reeling" || phase === "waiting")) finish(false, "It got away while the phone was asleep.");
  });
  addEventListener("hashchange", () => {
    if (location.hash !== "#shop" && (phase === "reeling" || phase === "waiting")) finish(false, "It got away while you were elsewhere.");
  });
  return el("div", { className: "shop-sheet", hidden: true }, title, picture, story, water, strain, hold, el("label", { className: "shop-easy" }, easy, "Easy reel (no penalty)"), sheetButtons);
}

function grip(on) {
  holding = on && phase === "reeling";
  hold.classList.toggle("held", holding);
}

function startCast() {
  if (phase || waiting) return;
  phase = "asked";
  act({ do: "cast", ...choice });
  if (!waiting) phase = null; // no connection
  draw();
  if (phase) sheet.parentElement.scrollIntoView({ block: "nearest" });
}

function tick() {
  const now = performance.now(); // the same clock as biteAt
  frame = 0;
  if (phase === "waiting" && now >= biteAt) {
    phase = "reeling";
    reel = new Reel(cast.pull, easy.checked);
    buzz(80);
    drawSheet();
  }
  if (phase === "reeling") {
    reel.advance((now - last) / 1000, holding);
    drawReel();
    if (reel.ended) finish(reel.ended === "landed", ENDINGS[reel.ended]);
  }
  last = now;
  if (phase === "waiting" || phase === "reeling") frame = requestAnimationFrame(tick);
}

let wasRunning = false;
function drawReel() {
  const { strain, line, running, red } = reel;
  if (running && !wasRunning) buzz(40);
  wasRunning = running;
  const text = red ? "Too tight! Let go" : running ? (holding ? "It's running! Let go" : "It's running") : strain < 0.12 ? "Slack! Reel" : strain > 0.8 ? "Tight" : "Good";
  if (word.textContent !== text) word.textContent = text;
  if (title.textContent !== (running ? "It's running!" : "It's resting. Reel!")) title.textContent = running ? "It's running!" : "It's resting. Reel!";
  bar.style.width = `${Math.min(100, strain * 100)}%`;
  sheet.classList.toggle("red", red || strain > 0.88);
  sheet.classList.toggle("running", running);
  shadow.style.left = `${12 + line * 78}%`;
}

// The phone decides how it ended. The server is told until it answers.
function finish(won, text) {
  cancelAnimationFrame(frame);
  frame = 0;
  grip(false);
  landed = won;
  sold = false;
  story.textContent = text ?? "";
  phase = "sent";
  tell();
  draw();
}

const tell = () => app.send({ t: "do", do: "pull", cast: cast.cast, landed });
// The answer can be lost with the connection. Asking twice pays only once.
setInterval(() => phase === "sent" && tell(), 3000);

const FACTS = (fish) => [
  `they like the ${SPOTS[fish.spot]?.toLowerCase()}`,
  `they stay ${["in the shallows", "in the middle depths", "deep down"][fish.depth]}`,
  `they bite ${TIMES[fish.time]}`,
  `they love ${LOVES[fish.likesBait]}`,
  `they bite more in this weather: ${fish.likes?.toLowerCase()}`,
  `they bite less in this weather: ${fish.hates?.toLowerCase()}`,
];

function showCatch(result) {
  if (phase !== "sent" || result.cast !== cast.cast) return;
  phase = "over";
  if (!result.landed) return;
  title.textContent = `A ${pounds(result.weight)} ${result.name}!`;
  picture.replaceChildren(fishPicture(result.fish));
  const lines = [];
  if (result.first) lines.push("The first one of the trip!");
  else if (result.beat) lines.push(`You beat ${result.beat}'s record!`);
  else if (result.record) lines.push("Your biggest one yet.");
  if (result.learned !== undefined) lines.push(`You learned something: ${FACTS(state.shop.fish[result.fish])[result.learned]}.`);
  if (!result.kept) lines.push("The stockroom is full, so you let it go.");
  story.textContent = lines.join(" ");
}

const leaveSheet = () => {
  phase = null;
  draw();
};

function sheetActions() {
  const { shop, catch: result, connected } = state;
  const again = button("Cast again", () => ((phase = null), startCast()), { disabled: !connected || waiting || shop.bait[choice.bait].left === 0, className: "shop-cast" });
  const list = [button("Done", leaveSheet), again];
  if (landed && result?.kept && !sold) {
    const fish = shop.fish[result.fish];
    if (fish.cooler > 0) {
      const sell = button(`Sell it, $${fish.prices[fish.level]}`, () => {
        sold = true;
        act({ do: "shelf", fish: result.fish, count: fish.shelf + 1 });
      }, { disabled: !connected || waiting });
      sell.setAttribute("aria-label", `Put a ${fish.name} on the shelf for $${fish.prices[fish.level]}`);
      list.unshift(sell);
    }
  }
  return list;
}

function drawSheet() {
  sheet.hidden = phase === null;
  sheet.dataset.phase = phase ?? "";
  if (phase === "asked" || phase === "waiting") {
    title.textContent = "Waiting for a bite…";
    story.textContent = "Hold the button to reel. Let go when the fish runs, or the line snaps.";
    picture.replaceChildren();
    sheet.classList.remove("red", "running");
  }
  if (phase === "reeling") story.textContent = "";
  if (phase === "sent" && landed) title.textContent = "Got it!";
  if ((phase === "sent" || phase === "over") && !landed) title.textContent = "It got away";
  hold.hidden = phase === "over" || phase === "sent";
  hold.disabled = phase !== "reeling";
  sheetButtons.hidden = phase !== "over";
  if (phase === "over") sheetButtons.replaceChildren(...sheetActions());
}

// --- The shop ----------------------------------------------------------------------------

let orders, shelf, gear, stock;

function createCounter() {
  orders = el("ul", { className: "plain shop-orders" });
  shelf = el("ul", { className: "plain" });
  gear = el("ul", { className: "plain" });
  stock = el("p", { className: "shop-note" });
  return el(
    "div",
    {},
    el("section", { className: "window shop-board" }, el("h2", {}, "ORDERS"), orders),
    el("section", { className: "window" }, el("h2", {}, "SHELF"), stock, shelf),
    el("section", { className: "window" }, el("h2", {}, "UPGRADES"), gear),
  );
}

const off = () => !state.connected || waiting;

function orderRow({ id, who, what, count, have, pay, due }) {
  const left = Math.max(0, Math.round(due - tripMinute()));
  const fill = button(`Fill $${pay}`, () => act({ do: "fill", order: id }), { disabled: off() || have < count });
  fill.setAttribute("aria-label", `Fill ${who}'s order of ${what} for $${pay}`);
  return el("li", { className: "row" }, el("span", {}, el("b", {}, who), ` wants ${what}.`, el("small", {}, `You have ${have}. Due in ${duration(left)}.`)), fill);
}

function shelfRow(fish, index) {
  const { name, cooler, shelf: count, level, prices } = fish;
  const set = (wanted) => () => act({ do: "shelf", fish: index, count: wanted });
  const make = (text, label, onclick, disabled) => {
    const made = button(text, onclick, { disabled: off() || disabled });
    made.setAttribute("aria-label", label);
    return made;
  };
  const price = make(`${PRICES[level]} $${prices[level]}`, `${name}: ${PRICES[level]} price, $${prices[level]}. Change it`, () => act({ do: "price", fish: index, level: (level + 1) % 3 }));
  return el(
    "li",
    { className: "shop-item" },
    fishPicture(index),
    el("span", {}, el("b", {}, name), el("small", {}, `${count} for sale, ${cooler} in the cooler`)),
    el(
      "div",
      { className: "buttons" },
      make("\u2212", `Take one ${name} off the shelf`, set(count - 1), count === 0),
      make("+", `Put one ${name} on the shelf`, set(count + 1), cooler === 0),
      make("All", `Put every ${name} on the shelf`, set(count + cooler), cooler === 0),
      price,
    ),
  );
}

async function upgrade(index) {
  const { level, price, next } = state.shop.gear[index];
  if (price > ASK_ABOVE && !(await ask(`Spend $${price} of the shared money on ${next}?`, "Buy it"))) return;
  act({ do: "upgrade", gear: index, level: level + 1 });
}

function gearRow({ level, price, next }, index) {
  const label = el("span", {}, el("b", {}, index === 2 && level === 0 ? "No boat yet" : `${GEAR[index]} ${index === 2 ? level : level + 1}`), el("small", {}, price ? `Next: ${next}. ${GEAR_HELP[index]}` : "As good as it gets."));
  if (!price) return el("li", { className: "row" }, label);
  const buy = button(`$${price}`, () => upgrade(index), { disabled: off() || state.world.money < price });
  buy.setAttribute("aria-label", `Buy ${next} for $${price}`);
  return el("li", { className: "row" }, label, buy);
}

function drawCounter() {
  const { shop } = state;
  orders.replaceChildren(...(shop.orders.length ? shop.orders.map(orderRow) : [el("li", {}, "No orders right now. People ask for fish they have seen here.")]));
  const rows = shop.fish.flatMap((fish, i) => (fish.cooler || fish.shelf ? [shelfRow(fish, i)] : []));
  shelf.replaceChildren(...(rows.length ? rows : [el("li", {}, "Nothing to sell yet. Go fishing!")]));
  stock.textContent = `Holding ${shop.held} of ${shop.room} fish. Customers come every so often, mostly by day, even while you're away.`;
  gear.replaceChildren(...shop.gear.map(gearRow));
}

// --- The book -----------------------------------------------------------------------------

let book;

function createBook() {
  book = el("ul", { className: "plain shop-book" });
  return el("section", { className: "window" }, el("h2", {}, "RECORDS AND LAKE NOTES"), book);
}

function bookEntry(fish, index) {
  if (!fish.caught) return el("li", { className: "unknown" }, fishPicture(index), el("span", {}, el("b", {}, "???"), el("small", {}, "Nobody has landed one yet.")));
  const known = (label, value) => el("span", { className: "fact" }, `${label}: `, el("b", {}, value ?? "?"));
  const facts = el(
    "small",
    {},
    known("Spot", SPOTS[fish.spot]),
    known("Depth", DEPTHS[fish.depth]),
    known("Bites", TIMES[fish.time]),
    known("Bait", BAITS[fish.likesBait]),
    known("Likes", fish.likes),
    known("Hates", fish.hates),
  );
  return el("li", {}, fishPicture(index), el("span", {}, el("b", {}, fish.name), el("small", {}, `Best: ${pounds(fish.best)} by ${fish.mine ? "you" : fish.by}. Caught: ${fish.caught}.`), facts));
}

const drawBook = () => book.replaceChildren(...state.shop.fish.map(bookEntry));

// --- The page -------------------------------------------------------------------------------

export function create(root, theApp) {
  app = theApp;
  top = townTop(root, "#shop");
  root.append(el("link", { rel: "stylesheet", href: new URL("shop.css", import.meta.url) }));
  const names = { lake: "Lake", counter: "Shop", book: "Book" };
  pageTabs = Object.entries(names).map(([id, label]) => button(label, () => ((page = id), draw()), { value: id }));
  pages = { lake: createLake(), counter: createCounter(), book: createBook() };
  for (const element of Object.values(pages)) element.hidden = true; // until the shop arrives
  const tabs = el("div", { className: "shop-tabs" }, ...pageTabs);
  tabs.setAttribute("role", "group");
  tabs.setAttribute("aria-label", "Tackle shop");
  const rules = el("div");
  rules.innerHTML = HELP; // our own text
  root.append(tabs, ...Object.values(pages), el("details", { className: "window help" }, el("summary", {}, "HELP"), rules));
}

// Redrawing could swallow a tap, so each page is only redrawn when it differs.
const drawn = {};
function draw() {
  const { shop, world, connected } = state;
  if (!shop || !world) return;
  for (const tab of pageTabs) {
    tab.setAttribute("aria-pressed", String(tab.value === page));
    const ready = tab.value === "counter" && shop.orders.some(({ have, count }) => have >= count);
    tab.textContent = { lake: "Lake", counter: ready ? "Shop: order ready" : "Shop", book: "Book" }[tab.value];
  }
  for (const [id, element] of Object.entries(pages)) element.hidden = id !== page;
  const key = JSON.stringify([shop, world.money, connected, waiting, Math.floor(world.ms / 60000)]);
  if (page === "lake") {
    drawLake();
    drawSheet();
  } else if (drawn[page] !== key) {
    drawn[page] = key;
    page === "counter" ? drawCounter() : drawBook();
  }
}

export function render(theState) {
  const news = state?.shop !== theState.shop;
  state = { ...theState };
  top(theState);
  if (news || !state.connected) waiting = false;
  if (!state.connected && phase === "asked") phase = null;
  if (state.cast && state.cast !== seenCast) {
    seenCast = state.cast;
    if (phase === "asked") {
      cast = state.cast;
      phase = "waiting";
      last = performance.now();
      biteAt = last + cast.wait;
      frame ||= requestAnimationFrame(tick);
    }
  }
  if (state.catch && state.catch !== seenCatch && state.shop) {
    seenCatch = state.catch;
    pendingCatch = state.catch;
  }
  // The shop that comes right after it holds what was learned.
  if (pendingCatch && news) {
    showCatch(pendingCatch);
    pendingCatch = null;
  }
  draw();
}

const HELP = `
<h3>Goal</h3>
<p>Run one tackle shop together. Fish the lake, sell what you catch, and spend the money on gear that reaches bigger fish. There is no way to lose, and the shop keeps selling while everyone is away.</p>
<h3>Fishing</h3>
<ul>
  <li>Pick a spot on the map, a depth and a bait, then tap <b>Cast</b> and wait for a bite.</li>
  <li><b>Hold</b> the button to reel. When the fish <b>runs, let go</b>, or the line gets too tight and snaps.</li>
  <li>Don't let go for long: a slack line loses the fish, and a running fish can take all your line.</li>
  <li>Tugging again and again jerks the line. Smooth is better.</li>
  <li><b>Easy reel</b> makes it gentler on this phone. There is no penalty.</li>
  <li>If your phone goes to sleep, the fish gets away. The bait is used up either way.</li>
</ul>
<h3>Finding fish</h3>
<p>Each fish has a favorite spot, depth, bait and weather, and some only bite by day or at night. Every catch can teach you one of these, and it goes in the <b>Book</b> for everyone. A Bobtown day lasts 100 minutes: 65 of daylight, then 35 of night. The sign at the top shows tomorrow's weather, so you can plan.</p>
<h3>Selling</h3>
<ul>
  <li>A catch goes in the cooler. Under <b>Shop</b>, use <b>+</b> or <b>All</b> to put fish on the shelf.</li>
  <li>Tap the price to change it. Low sells fast, High sells slowly for more.</li>
  <li><b>Orders</b> pay about double. They take fish from the cooler first, then the shelf. An order you miss just goes away.</li>
  <li>The stockroom holds a limited number. When it is full, a catch goes back in the lake.</li>
</ul>
<h3>Upgrades</h3>
<ul>
  <li><b>Rod:</b> fish pull less hard, so big ones can be landed.</li>
  <li><b>Stockroom:</b> holds more, and brings bigger orders.</li>
  <li><b>Boat:</b> first the Rocks, then deep water, then the Island.</li>
</ul>
<p>The money is shared, so anything over $20 asks first, and upgrades go in the journal with your name.</p>
`;
