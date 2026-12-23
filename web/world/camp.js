// The camp: what has happened, everyone's campers and their jobs, the buildings,
// the kitchen, and the shelf of trophies from earlier trips.

import { ask, button, el } from "../ui.js";
import { CAMP, crew, fishPicture, picture, SIGNS } from "./art.js";
import { duration, follow as askFor, style, townTop, tripDate, tripMinute } from "./town.js";

await style("camp.css");

export const uses = ["world", "camp", "away"];

const CHOP = 0;
const FORAGE = 1;
const BUILD = 2;
const BAITS = ["worms", "corn", "minnows", "crayfish", "fireflies"];
const ASK_ABOVE = 20; // dollars that anyone may spend without being asked
const ASK_TOKENS = 8; // or this many tokens and up

let app, state, top, scene, event, visitor, quest, fair, campers, stores, buildings, kitchen, smoker, trophies;
// Taps wait for the server's answer, so doing something twice takes two decisions.
let waiting = false;
let drawn = "";
let shownCrew = "";

export const follow = () => askFor("camp");

const off = () => !state.connected || waiting;

function act(message) {
  if (waiting || !app.send({ t: "do", ...message })) return;
  waiting = true;
  draw();
}

export function refused() {
  waiting = false;
  if (state) draw();
}

const name = (word) => word[0].toUpperCase() + word.slice(1);

// --- Campers -------------------------------------------------------------------

const DOING = ["Chopping wood", "Foraging", "Working on the"];

function doing({ job, build }) {
  return job === BUILD ? `${DOING[BUILD]} ${state.camp.buildings[build].name}` : DOING[job];
}

// The buttons that send your camper off, one for each length.
function lengths(message, what, gains) {
  const { minutes } = state.camp;
  return el(
    "div",
    { className: "camp-lengths" },
    ...minutes.map((time, length) => {
      const made = button("", () => act({ do: "job", length, ...message }), { disabled: off() });
      made.append(el("b", {}, duration(time)), el("small", {}, gains[length]));
      made.setAttribute("aria-label", `${what} for ${duration(time)}: ${gains[length]}`);
      return made;
    }),
  );
}

async function hurry(who, end, price, whose) {
  if (price > ASK_ABOVE && !(await ask(`Spend $${price} of the shared money to finish ${whose} job now?`, "Pay"))) return;
  act({ do: "hurry", who, end });
}

function camperRow(camper, who) {
  const { mine, job, done, end, haul, bait, baits } = camper;
  const whose = mine ? "Your camper" : `${camper.name}'s camper`;
  const row = el("li", { className: done ? "ready" : "" }, el("b", {}, whose));
  if (job === undefined) {
    row.append(el("small", {}, "Waiting by the fire."));
  } else if (done) {
    const found = job === CHOP ? `${haul} wood` : `${haul} food and ${baits} ${BAITS[bait]}`;
    row.append(el("small", {}, `Back with ${found}.`));
  } else {
    const left = Math.max(1, Math.ceil(end - tripMinute()));
    // The server charges by the time now, not when it last sent a message.
    const price = Math.ceil(Math.max(0, end - Math.floor(tripMinute())) / 10);
    row.append(el("small", {}, `${doing(camper)}, ${duration(left)} to go.`));
    const fast = button(`Finish now $${price}`, () => hurry(who, end, price, mine ? "your" : `${camper.name}'s`), { disabled: off() || state.world.money < price });
    row.append(fast);
  }
  return row;
}

function drawCampers() {
  const { camp } = state;
  const mine = camp.campers.find((camper) => camper.mine);
  const idle = !mine || mine.job === undefined || mine.done;
  const rows = camp.campers.map(camperRow);
  const inside = [el("h2", {}, "Campers")];
  if (rows.length) inside.push(el("ul", { className: "plain camp-crew" }, ...rows));
  if (camp.ready) inside.push(button("Collect", () => act({ do: "collect" }), { className: "camp-collect", disabled: off() }));
  if (idle) {
    const full = (have, max) => (have >= max ? " The store is full, so more would be left behind." : "");
    inside.push(
      el("h3", {}, "Send your camper"),
      el("p", { className: "camp-job" }, `Chop wood.${full(camp.wood, camp.woodMax)}`),
      lengths({ job: CHOP }, "Chop wood", camp.chop.map((n) => `${n} wood`)),
      el("p", { className: "camp-job" }, `Forage for food and bait.${full(camp.food, camp.foodMax)}`),
      lengths({ job: FORAGE }, "Forage", camp.forage.map((n) => `${n} food`)),
      el("p", { className: "camp-note" }, "Or work on a building below."),
    );
  }
  campers.replaceChildren(...inside);
}

// --- Stores and buildings ------------------------------------------------------

function meter(label, have, max) {
  const bar = el("i");
  bar.style.width = `${Math.min(100, (100 * have) / max)}%`;
  return el("div", { className: "camp-meter" }, el("span", {}, label), el("b", {}, `${have} of ${max}`), el("div", {}, bar));
}

async function decorate(build, id, trim) {
  if (await ask(`Use ${trim} of the shared materials to trim the ${id}?`, "Trim it")) act({ do: "trim", build });
}

function buildingRow({ name: id, does, wood, work, progress, paid, trim, trimmed }, build) {
  const { camp } = state;
  const built = progress >= work;
  const row = el("li", { className: built ? "built" : "" }, el("b", {}, name(id)), el("small", {}, does));
  if (built) {
    row.append(el("small", { className: "camp-done" }, trimmed ? "Built and trimmed" : "Built"));
    if (trimmed) return row;
    const dress = button("", () => decorate(build, id, trim), { className: "camp-dress", disabled: off() || camp.materials < trim });
    dress.append(el("b", {}, "Trim it"), el("small", {}, `${trim} materials from the woods, you have ${camp.materials}`));
    dress.setAttribute("aria-label", `Trim the ${id} for ${trim} materials. You have ${camp.materials}.`);
    row.append(dress);
    return row;
  }
  const bar = el("i");
  bar.style.width = `${(100 * progress) / work}%`;
  // The workshop needs more wood than there is room for without the woodshed.
  const short = wood > camp.woodMax ? " Build the woodshed first, to hold that much wood." : "";
  row.append(el("div", { className: "camp-progress" }, bar), el("small", {}, paid ? `${work - progress} work left.` : `Takes ${wood} wood and ${work} work.${short}`));
  const mine = camp.campers.find((camper) => camper.mine);
  if (mine && mine.job !== undefined && !mine.done) return row;
  // The wood your camper is holding counts, as it is put away first.
  const holding = mine?.done && mine.job === CHOP ? mine.haul : 0;
  if (!paid && Math.min(camp.woodMax, camp.wood + holding) < wood) return row;
  row.append(lengths({ job: BUILD, build }, `Work on the ${id}`, camp.work.map((n) => `${n} work`)));
  return row;
}

// --- Something happening --------------------------------------------------------

function cost({ wood, food, money, fish, materials, tokens, gear, bait, baits }) {
  const part = (amount, unit) => amount && `${amount > 0 ? "+" : "\u2212"}${unit === "$" ? `$${Math.abs(amount)}` : `${Math.abs(amount)} ${unit}`}`;
  return [part(wood, "wood"), part(food, "food"), part(money, "$"), part(fish, "fish"), part(materials, "materials"), part(tokens, "tokens"), part(gear, "gear"), baits && part(baits, BAITS[bait])].filter(Boolean).join(", ");
}

function drawEvent() {
  const { camp } = state;
  event.hidden = !camp.event;
  if (!camp.event) return;
  const { id, text, choices, until } = camp.event;
  const answers = choices.map((choice, i) => {
    const made = button("", () => act({ do: "answer", event: id, choice: i }), { disabled: off() || !choice.ok });
    made.append(el("b", {}, choice.label), el("small", {}, cost(choice) || "costs nothing"));
    return made;
  });
  const left = Math.max(1, Math.ceil(until - tripMinute()));
  event.replaceChildren(el("h2", {}, "Something's up"), el("p", {}, text), el("div", { className: "camp-answers" }, ...answers), el("small", {}, `If nobody answers in ${duration(left)}: ${choices[1].label.toLowerCase()}.`));
}

// --- Visitors and prizes -----------------------------------------------------------

const timeLeft = (until) => duration(Math.max(1, Math.ceil(until - tripMinute())));

function drawVisitor() {
  const guest = state.camp.visitor;
  visitor.hidden = !guest;
  if (!guest) return;
  const { id, who, text, label, task, reward, goods, ok, until } = guest;
  const yes = button("", () => act({ do: "visit", visitor: id, choice: 0 }), { disabled: off() || !ok });
  yes.append(el("b", {}, label), el("small", {}, goods ? cost(goods) : reward ? `for ${reward}` : "costs nothing"));
  const no = button("", () => act({ do: "visit", visitor: id, choice: 1 }), { disabled: off() });
  no.append(el("b", {}, "No thanks"), el("small", {}, "sends them on"));
  const inside = [el("h2", {}, who), el("p", { className: "camp-says" }, `\u201c${text}\u201d`)];
  if (task) inside.push(el("small", {}, `Quest: ${task}. You would have 12 hours.`));
  visitor.replaceChildren(...inside, el("div", { className: "camp-answers" }, yes, no), el("small", {}, `Here for another ${timeLeft(until)}.`));
}

function drawQuest() {
  const open = state.camp.quest;
  quest.hidden = !open;
  if (!open) return;
  const { who, task, done, count, reward, due } = open;
  quest.replaceChildren(el("h2", {}, "Quest"), meter(task, done, count), el("small", {}, `${who} will leave ${reward}. ${timeLeft(due)} to go.`));
}

async function buy(item, { name: prize, price }) {
  if (price >= ASK_TOKENS && !(await ask(`Spend ${price} of the shared tokens on a ${prize}?`, "Buy"))) return;
  act({ do: "prize", item });
}

function drawFair() {
  const { tokens, tokensLeft, prizes } = state.camp;
  const rows = prizes.map((prize, item) => {
    const row = el("li", {}, picture("bob-icon", "0 0 24 24", SIGNS.token), el("span", {}, el("b", {}, name(prize.name)), el("small", {}, prize.have ? "At camp" : `${prize.price} tokens`)));
    if (prize.have) return row;
    const get = button("Buy", () => buy(item, prize), { disabled: off() || tokens < prize.price });
    get.setAttribute("aria-label", `Buy the ${prize.name} for ${prize.price} tokens`);
    row.append(get);
    return row;
  });
  fair.replaceChildren(
    el("h2", {}, "Prize counter"),
    el("p", { className: "camp-tokens" }, picture("bob-icon", "0 0 24 24", SIGNS.token), `${tokens} ${tokens === 1 ? "token" : "tokens"}`),
    el("p", { className: "camp-note" }, tokensLeft ? `Finish games in the Arcade to win up to ${tokensLeft} more today.` : "No more from the Arcade until the next Bobtown day."),
    el("ul", { className: "plain camp-list camp-prizes" }, ...rows),
  );
}

// --- Kitchen and smokehouse -------------------------------------------------------

function mealRow({ name: meal, bonus, food, fish, price, count, ok }, index) {
  const needs = [`${food} food`];
  if (fish) needs.push(price ? "1 big fish" : `${fish} fish`);
  const cook = button("Cook", () => act({ do: "cook", meal: index, from: count }), { disabled: off() || !ok });
  cook.setAttribute("aria-label", `Cook ${meal}`);
  return el("li", {}, el("span", {}, el("b", {}, `${name(meal)}${count ? ` \u00d7${count}` : ""}`), el("small", {}, `${bonus}. Takes ${needs.join(" and ")}.`)), cook);
}

function smokeRow({ fish, name: kind, cooler, food }) {
  const smoke = button(`+${food} food`, () => act({ do: "smoke", fish, from: cooler }), { disabled: off() || state.camp.food >= state.camp.foodMax });
  smoke.setAttribute("aria-label", `Smoke a ${kind} for ${food} food`);
  return el("li", {}, fishPicture(fish), el("span", {}, el("b", {}, name(kind)), el("small", {}, `${cooler} in the cooler`)), smoke);
}

// --- The page --------------------------------------------------------------------

export function create(root, theApp) {
  app = theApp;
  top = townTop(root);
  scene = el("div", { className: "camp-scene" });
  scene.innerHTML = CAMP;
  const section = (className) => el("section", { className, hidden: true });
  [event, visitor, quest, campers, stores, buildings, kitchen, smoker, fair, trophies] = ["camp-event", "camp-card camp-visitor", "camp-card", "camp-card", "camp-card camp-stores", "camp-card", "camp-card", "camp-card", "camp-card", "camp-card camp-shelf"].map(section);
  const rules = el("div");
  rules.innerHTML = HELP; // our own text
  root.append(scene, event, visitor, quest, campers, stores, buildings, kitchen, smoker, fair, trophies, el("details", { className: "help" }, el("summary", {}, "Help"), rules));
  // Countdowns move on between the server's messages.
  setInterval(() => !root.hidden && state && draw(), 5000);
}

// Redrawing could swallow a tap, so it only happens when something differs.
function draw() {
  const { camp, world, connected } = state;
  if (!camp || !world) return;
  const key = JSON.stringify([camp, world.money, world.trip, connected, waiting, Math.floor(tripMinute())]);
  if (key === drawn) return;
  drawn = key;

  for (const [i, { progress, work, paid, trimmed }] of camp.buildings.entries()) {
    const plot = scene.querySelector(`[data-b="${i}"]`);
    plot.classList.toggle("built", progress >= work);
    plot.classList.toggle("started", paid && progress < work);
    plot.classList.toggle("trimmed", trimmed);
  }
  for (const [i, { have }] of camp.prizes.entries()) scene.querySelector(`[data-p="${i}"]`).classList.toggle("have", have);
  const people = crew(camp.campers);
  if (people !== shownCrew) scene.querySelector(".camp-crew-here").innerHTML = shownCrew = people;
  scene.setAttribute("role", "img");
  const up = camp.buildings.filter(({ progress, work }) => progress >= work).map((one) => (one.trimmed ? `trimmed ${one.name}` : one.name));
  scene.setAttribute("aria-label", up.length ? `The camp, with a ${up.join(", a ")}` : "The camp: a tent and a fire");

  for (const element of [campers, stores, buildings, fair]) element.hidden = false;
  drawEvent();
  drawVisitor();
  drawQuest();
  drawFair();
  drawCampers();
  stores.replaceChildren(el("h2", {}, "Stores"), meter("Wood", camp.wood, camp.woodMax), meter("Food", camp.food, camp.foodMax));
  buildings.replaceChildren(el("h2", {}, "Buildings"), el("ul", { className: "plain camp-builds" }, ...camp.buildings.map(buildingRow)));

  const done = (i) => camp.buildings[i].progress >= camp.buildings[i].work;
  kitchen.hidden = !done(1);
  kitchen.replaceChildren(el("h2", {}, "Kitchen"), el("p", { className: "camp-note" }, "Bring one on a delve in the woods. Everyone who goes shares it."), el("ul", { className: "plain camp-list" }, ...camp.meals.map(mealRow)));
  smoker.hidden = !done(2);
  smoker.replaceChildren(el("h2", {}, "Smokehouse"), camp.smoke.length ? el("ul", { className: "plain camp-list" }, ...camp.smoke.map(smokeRow)) : el("p", { className: "camp-note" }, "No fish in the cooler to smoke."));
  trophies.hidden = !camp.shelf.length;
  trophies.replaceChildren(el("h2", {}, "Trophy shelf"), el("ul", { className: "plain camp-list" }, ...camp.shelf.map(({ title, names, date }) => el("li", {}, picture("bob-icon", "0 0 24 24", SIGNS.trophy), el("span", {}, el("b", {}, name(title)), el("small", {}, [names, tripDate(date)].filter(Boolean).join(", ")))))));
}

export function render(theState) {
  const news = state?.camp !== theState.camp;
  state = { ...theState };
  top(theState);
  if (news || !state.connected) waiting = false;
  draw();
}

const HELP = `
<h3>Goal</h3>
<p>Build up the camp together over the trip. Look in for a couple of minutes, send your camper off, and come back to see what happened. There is no way to lose, and nothing built is ever lost.</p>
<h3>Campers</h3>
<ul>
  <li>Everyone has one camper, who does one job at a time: chopping wood, foraging or building.</li>
  <li>Jobs come in three lengths. Short ones pay more per hour, so checking in is worth it, but an overnight job brings the most at once.</li>
  <li>Tap <b>Collect</b> to put away what campers have brought back. Anyone can collect for everyone.</li>
  <li>Money can finish a job at once, at $1 for each 10 minutes left.</li>
  <li>In the rain, new jobs take a quarter longer.</li>
  <li>Foraging also turns up bait for the tackle shop: minnows or crayfish by day, fireflies at night.</li>
</ul>
<h3>Buildings</h3>
<ul>
  <li>The wood is paid when someone first starts a building. After that it needs work, and two campers on it are twice as fast.</li>
  <li><b>Woodshed:</b> holds more wood. <b>Kitchen:</b> cooks meals. <b>Smokehouse:</b> turns fish into food and holds more of it. <b>Workshop:</b> more wood from chopping, and wood pays up to a quarter of each shop upgrade.</li>
  <li>Materials from the woods can <b>trim</b> a finished building. It is only for show.</li>
</ul>
<h3>Things that happen</h3>
<p>Now and then something turns up, such as a raccoon. Anyone can answer. If nobody does within six hours, the second choice happens, which is never much.</p>
<h3>Visitors</h3>
<p>By day, a traveler may stop at camp for a few hours. Some know something about a fish, some want to trade, and some have a quest. Anyone can say yes for everyone.</p>
<p>A quest gives you 12 hours, one at a time, and counts what everybody does from then on. It pays by itself when it is done. If time runs out, you lose nothing.</p>
<h3>Arcade tokens</h3>
<p>Finishing a game in the Arcade wins the camp 2 tokens, or 3 if two or more people were playing. Up to 8 can be won in each Bobtown day. They buy decorations, which are only for show.</p>
<h3>New trips</h3>
<p>Config can start a new trip. Everything begins again, except the trophy shelf, the records and the journals of the last three trips.</p>
`;
