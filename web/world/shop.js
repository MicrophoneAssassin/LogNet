// The tackle shop: fishing the lake, the shelf and its orders, and the book of
// what everyone has learned about the fish.

import { load, save } from "../store.js";
import { ask, button, el } from "../ui.js";
import { BAITS as BAIT_ART, FIGHT, fishDrawing, fishPicture, GEAR as GEAR_ART, hookAt, LAKE, LOCK, picture, REEL, STAND } from "./art.js";
import { Reel } from "./reel.js";
import { duration, follow as askFor, style, townTop, tripMinute } from "./town.js";

await style("shop.css");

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
const BOATS = ["", "a rowboat", "an anchor", "an outboard motor"];
const GEAR_TOP = [4, 3, 3];
const ON_ICE = 8; // fish drawn on a shelf, however many are for sale

const pounds = (tenths) => `${(tenths / 10).toFixed(1)} lb`;

let app, state, top, pages;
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

let cells, tags, baits, buyBait, castButton, lakeNote, angler, rig, lure, sheet;
let choice = { spot: 0, depth: 0, bait: 0 };

function choose(change) {
  choice = { ...choice, ...change };
  draw();
}

const group = (className, label, ...inside) => {
  const box = el("div", { className }, ...inside);
  box.setAttribute("role", "group");
  box.setAttribute("aria-label", label);
  return box;
};

// The lake is cut open like an aquarium. Tapping it picks a spot and a depth.
function createLake() {
  const map = group("shop-map", "Where to fish");
  map.innerHTML = LAKE;
  [angler, rig, lure] = [".shop-angler", ".shop-rig", ".shop-lure"].map((name) => map.querySelector(name));
  cells = DEPTHS.flatMap((_, depth) => SPOTS.map((_, spot) => ({ spot, depth, pick: el("button", { type: "button", onclick: () => choose({ spot, depth }) }) })));
  tags = SPOTS.map((name) => el("p", {}, el("b", {}, name), el("small")));
  map.append(
    el("div", { className: "shop-tags" }, ...tags),
    el("div", { className: "shop-cells" }, ...cells.map(({ pick }) => pick)),
    el("div", { className: "shop-depths" }, ...DEPTHS.map((name) => el("span", {}, name))),
  );
  baits = BAITS.map((name, bait) => el("button", { type: "button", onclick: () => choose({ bait }) }, picture("shop-bait", "0 0 40 32", BAIT_ART[bait]), el("span", {}, name), el("small")));
  buyBait = button("", () => {
    const { bait } = choice;
    act({ do: "bait", bait, from: state.shop.bait[bait].left });
  });
  castButton = button("Cast", startCast, { className: "shop-cast" });
  lakeNote = el("p", { className: "shop-note" });
  sheet = createSheet();
  return el("section", { className: "shop-lake" }, map, el("div", { className: "shop-setup" }, group("shop-tray", "Bait", ...baits), el("div", { className: "shop-go" }, buyBait, castButton), lakeNote), sheet);
}

const needs = ({ spot, depth }) => Math.max(SPOT_BOAT[spot], DEPTH_BOAT[depth]);

// What is in one part of the water: the fish known to live there, or a lock.
function fillCell(cell, boat, fish) {
  const { spot, depth, pick } = cell;
  const locked = needs(cell) > boat;
  const here = fish.flatMap((one, i) => (one.spot === spot && one.depth === depth ? [i] : []));
  const key = `${locked} ${here}`;
  if (cell.key === key) return;
  cell.key = key;
  const place = `${SPOTS[spot]}, ${DEPTHS[depth].toLowerCase()}`;
  const names = here.map((i) => fish[i].name).join(" and ");
  pick.setAttribute("aria-label", locked ? `${place}: needs ${BOATS[needs(cell)]}` : names ? `${place}: ${names} here` : place);
  pick.replaceChildren(...(locked ? [picture("shop-lock", "0 0 20 20", LOCK)] : here.map((i) => fishPicture(i))));
}

const place = (part, [x, y]) => (part.style.transform = `translate(${x}px, ${y}px)`);

function drawLake() {
  const { shop, connected } = state;
  const boat = shop.gear[2].level;
  if (needs(choice) > boat) choice = { ...choice, spot: 0, depth: 0 };
  const busy = phase !== null;
  for (const cell of cells) {
    fillCell(cell, boat, shop.fish);
    cell.pick.disabled = busy || needs(cell) > boat;
    cell.pick.setAttribute("aria-pressed", String(cell.spot === choice.spot && cell.depth === choice.depth));
  }
  tags.forEach((tag, i) => (tag.lastChild.textContent = SPOT_BOAT[i] > boat ? `needs ${["", "rowboat", "", "motor"][SPOT_BOAT[i]]}` : shop.fishing.filter(({ spot }) => spot === i).map(({ name }) => name).join(", ")));
  place(angler, STAND[choice.spot]);
  angler.classList.toggle("afloat", choice.spot > 0 && boat > 0);
  place(rig, hookAt(choice.spot, choice.depth));
  if (lure.dataset.bait !== String(choice.bait)) {
    lure.dataset.bait = choice.bait;
    lure.innerHTML = BAIT_ART[choice.bait];
  }
  baits.forEach((pick, i) => {
    pick.setAttribute("aria-pressed", String(choice.bait === i));
    pick.disabled = busy;
    pick.lastChild.textContent = i ? `${shop.bait[i].left} left` : "plenty";
    pick.setAttribute("aria-label", `${BAITS[i]}, ${i ? `${shop.bait[i].left} left` : "never runs out"}`);
  });

  const { left, price } = shop.bait[choice.bait];
  buyBait.hidden = busy || choice.bait === 0;
  buyBait.textContent = `Buy ${shop.pack} for $${price}`;
  buyBait.setAttribute("aria-label", `Buy ${shop.pack} ${LOVES[choice.bait]} for $${price}`);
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
let title, story, fight, bar, word, hold, sheetButtons, easy, caught;

const ENDINGS = {
  snapped: "Snap! The line broke. Let go sooner when it runs.",
  slack: "The line went slack, and it shook off the hook.",
  far: "It ran out all your line. Reel whenever it rests.",
};

function createSheet() {
  title = el("h3");
  title.setAttribute("role", "status");
  story = el("p");
  caught = el("div", { className: "shop-caught" });
  const water = el("div", { className: "shop-water" });
  water.innerHTML = FIGHT;
  fight = Object.fromEntries(["rod", "line", "float", "shadow", "splash"].map((part) => [part, water.querySelector(`.shop-${part}`)]));
  bar = el("i");
  word = el("b");
  const strain = el("div", { className: "shop-strain" }, bar, word);
  hold = el("button", { type: "button", className: "shop-hold" });
  hold.innerHTML = REEL;
  hold.append(el("span", {}, "Hold to reel"));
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
  return el("div", { className: "shop-sheet", hidden: true }, water, caught, title, story, strain, hold, el("label", { className: "shop-easy" }, easy, "Easy reel (no penalty)"), sheetButtons);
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
  if (phase) sheet.scrollIntoView({ block: "nearest" });
}

function tick() {
  const now = performance.now(); // the same clock as biteAt
  frame = 0;
  if (phase === "waiting" && now >= biteAt) {
    phase = "reeling";
    reel = new Reel(cast.pull, easy.checked);
    word.textContent = "";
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
  // Only a shadow, but its size says what is coming.
  const size = 0.55 + cast.pull / 110;
  const x = 104 + line * 215;
  const y = 74 + Math.min(1, line * 2.2) * 62 + Math.sin(performance.now() / (running ? 110 : 420)) * (running ? 5 : 8);
  const way = running ? -1 : 1;
  fight.shadow.setAttribute("transform", `translate(${x} ${y}) scale(${size * way} ${size})`);
  fight.splash.setAttribute("transform", `translate(${x} 64)`);
  drawLine(strain, x - 26 * size * way, y);
}

// The rod bends and the line straightens as the strain grows.
function drawLine(strain, x, y) {
  const tight = Math.min(1, strain);
  const [tipX, tipY] = [104 - tight * 10, 8 + tight * 30];
  fight.rod.setAttribute("d", `M50 43Q${84 - tight * 4} ${16 - tight * 8} ${tipX} ${tipY}`);
  fight.line.setAttribute("d", `M${tipX} ${tipY}Q${(tipX + x) / 2} ${(tipY + y) / 2 + (1 - tight) * 34} ${x} ${y}`);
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
  caught.innerHTML = `<i></i><span class="fish"><svg viewBox="0 0 100 50" aria-hidden="true">${fishDrawing(result.fish)}</svg></span>`;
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
  sheet.dataset.end = phase === "sent" || phase === "over" ? (landed ? "won" : "lost") : "";
  if (phase === "asked" || phase === "waiting") {
    title.textContent = "Waiting for a bite…";
    story.textContent = "Hold the reel to pull it in. Let go when the fish runs!";
    caught.replaceChildren();
    sheet.classList.remove("red", "running");
    fight.float.setAttribute("transform", "translate(236 64)");
    drawLine(0.1, 236, 56);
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
  shelf = el("ul", { className: "plain shop-shelf" });
  gear = el("ul", { className: "plain shop-gear" });
  stock = el("p", { className: "shop-note" });
  return el(
    "div",
    { className: "shop-front" },
    el("p", { className: "shop-awning" }, el("b", {}, "Bobtown Tackle")),
    el("section", { className: "shop-board" }, el("h2", {}, "Orders"), orders),
    el("section", { className: "shop-case" }, el("h2", {}, "On ice"), stock, shelf),
    el("section", { className: "shop-wall" }, el("h2", {}, "Upgrades"), gear),
  );
}

const off = () => !state.connected || waiting;

function orderRow({ id, who, fish, what, count, have, pay, due }) {
  const left = Math.max(0, Math.round(due - tripMinute()));
  const fill = button(`Fill $${pay}`, () => act({ do: "fill", order: id }), { disabled: off() || have < count });
  fill.setAttribute("aria-label", `Fill ${who}'s order of ${what} for $${pay}`);
  return el("li", { className: have < count ? "" : "ready" }, el("b", {}, who), fishPicture(fish), el("span", {}, `wants ${what}`), el("small", {}, `You have ${have}. Due in ${duration(left)}.`), fill);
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
  price.className = "shop-price";
  return el(
    "li",
    { className: "shop-item" },
    el("div", { className: "shop-ice" }, ...Array.from({ length: Math.min(count, ON_ICE) || 1 }, () => fishPicture(index, count ? "" : "ghost"))),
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

// Camp wood pays part, once there is a workshop.
const cost = ({ price, wood }) => (wood ? `$${price} and ${wood} wood` : `$${price}`);

async function upgrade(index) {
  const item = state.shop.gear[index];
  const { level, price, next } = item;
  if (price > ASK_ABOVE && !(await ask(`Spend ${cost(item)} of the shared stores on ${next}?`, "Buy it"))) return;
  act({ do: "upgrade", gear: index, level: level + 1 });
}

function gearRow(item, index) {
  const { level, price, next, wood } = item;
  const pips = el("span", { className: "shop-pips" }, ...Array.from({ length: GEAR_TOP[index] }, (_, i) => el("i", { className: i < level ? "on" : "" })));
  const label = el("span", {}, el("b", {}, index === 2 && level === 0 ? "No boat yet" : `${GEAR[index]} ${index === 2 ? level : level + 1}`), pips, el("small", {}, price ? `Next: ${next}. ${GEAR_HELP[index]}` : "As good as it gets."));
  const row = el("li", { className: index === 2 && level === 0 ? "none" : "" }, picture("shop-tool", "0 0 60 60", GEAR_ART[index]), label);
  if (!price) return row;
  const buy = button(`$${price}`, () => upgrade(index), { disabled: off() || state.world.money < price });
  if (wood) buy.append(el("small", {}, `+ ${wood} wood`));
  buy.setAttribute("aria-label", `Buy ${next} for ${cost(item)}`);
  row.append(buy);
  return row;
}

function drawCounter() {
  const { shop } = state;
  orders.replaceChildren(...(shop.orders.length ? shop.orders.map(orderRow) : [el("li", { className: "none" }, "No orders right now. People ask for fish they have seen here.")]));
  const rows = shop.fish.flatMap((fish, i) => (fish.cooler || fish.shelf ? [shelfRow(fish, i)] : []));
  shelf.replaceChildren(...(rows.length ? rows : [el("li", { className: "none" }, "Nothing to sell yet. Go fishing!")]));
  stock.textContent = `Holding ${shop.held} of ${shop.room} fish. Customers come every so often, mostly by day, even while you're away.`;
  gear.replaceChildren(...shop.gear.map(gearRow));
}

// --- The book -----------------------------------------------------------------------------

let book, found;

function createBook() {
  book = el("ul", { className: "plain shop-book" });
  found = el("p", { className: "shop-note" });
  return el("section", { className: "shop-guide" }, el("h2", {}, "Fish of the lake"), found, book);
}

function bookEntry(fish, index) {
  if (!fish.caught) return el("li", { className: "unknown" }, fishPicture(index), el("b", {}, "???"), el("small", {}, "Nobody has landed one yet."));
  const facts = [["Spot", SPOTS[fish.spot]], ["Depth", DEPTHS[fish.depth]], ["Bites", TIMES[fish.time]], ["Bait", BAITS[fish.likesBait]], ["Likes", fish.likes], ["Hates", fish.hates]];
  return el(
    "li",
    {},
    fishPicture(index),
    el("b", {}, fish.name),
    el("small", {}, `Best: ${pounds(fish.best)} by ${fish.mine ? "you" : fish.by}. Caught: ${fish.caught}.`),
    el("dl", {}, ...facts.map(([label, value]) => el("div", { className: value ? "" : "blank" }, el("dt", {}, label), el("dd", {}, value ?? "?")))),
  );
}

function drawBook() {
  const { fish } = state.shop;
  found.textContent = `Found ${fish.filter(({ caught }) => caught).length} of ${fish.length}. Each catch can teach you something new.`;
  book.replaceChildren(...fish.map(bookEntry));
}

// --- The page -------------------------------------------------------------------------------

export function create(root, theApp) {
  app = theApp;
  top = townTop(root);
  pages = { lake: createLake(), counter: createCounter(), book: createBook() };
  for (const element of Object.values(pages)) element.hidden = true; // until the shop arrives
  const rules = el("div");
  rules.innerHTML = HELP; // our own text
  root.append(...Object.values(pages), el("details", { className: "help" }, el("summary", {}, "Help"), rules));
}

// Redrawing could swallow a tap, so each page is only redrawn when it differs.
const drawn = {};
function draw() {
  const { shop, world, connected } = state;
  if (!shop || !world) return;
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
  page = { "#shop/counter": "counter", "#shop/book": "book" }[location.hash] ?? "lake";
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
  <li>Tap the water where the hook should go, which picks the spot and the depth. Pick a bait, then tap <b>Cast</b> and wait for a bite.</li>
  <li><b>Hold</b> the button to reel. When the fish <b>runs, let go</b>, or the line gets too tight and snaps.</li>
  <li>Don't let go for long: a slack line loses the fish, and a running fish can take all your line.</li>
  <li>Tugging again and again jerks the line. Smooth is better.</li>
  <li><b>Easy reel</b> makes it gentler on this phone. There is no penalty.</li>
  <li>If your phone goes to sleep, the fish gets away. The bait is used up either way.</li>
</ul>
<h3>Finding fish</h3>
<p>Each fish has a favorite spot, depth, bait and weather, and some only bite by day or at night. Every catch can teach you one of these, and it goes in the <b>Book</b> for everyone. Once you know both the spot and the depth, the fish swims there on the lake too. A Bobtown day lasts 100 minutes: 65 of daylight, then 35 of night. The sign at the top shows tomorrow's weather, so you can plan.</p>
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
<p>The money is shared, so anything over $20 asks first, and upgrades go in the journal with your name. Once the camp has a workshop, its wood pays part of each upgrade.</p>
`;
