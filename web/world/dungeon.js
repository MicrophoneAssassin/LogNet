// The haunted woods: getting a party ready, then the delve. The delve is a table
// like any game's, "room", and the heroes and meals are the town's, "dungeon".

import { ask, button, el } from "../ui.js";
import { diceStylesheet, makeDie, setDie } from "../games/dice.js";
import { beast, face, WOODS } from "./beasts.js";
import { follow as askFor, style, townTop } from "./town.js";

await style("dungeon.css");
document.head.append(diceStylesheet());

export const uses = ["world", "dungeon", "room", "away"];
export const follow = () => askFor("dungeon");

const FIGHTER = 0;
const SCOUT = 1;
const MAGE = 2;
const CLASSES = ["Fighter", "Scout", "Mage"];
const ABOUT = [
  "Tough. Fights the front row, and cleaves two enemies at once.",
  "Shoots any enemy, lands the biggest single hits, and spots traps.",
  "Strikes any enemy, blasts two at once, and reads runes.",
];
const SKILLS = ["Cleave", "Aimed shot", "Blast"];
const MAX_LEVEL = 5;
const MAX_GEAR = 3;
// What each meal does on a delve, in the kitchen's order.
const MEALS = [
  "The first blow of every fight misses.",
  "1 more on every roll outside fights.",
  "Every hit on the party does 1 less.",
  "Every hit the party lands does 1 more.",
  "The first hero to fall gets up at half health.",
  "Two rerolls a fight instead of one.",
];
const FIRES = [3, 7];
const BOSS = 10;

let app, root, top, state;
let aiming = false; // the scout's next tap on an enemy is an aimed shot
// Taps on the town's things wait for the answer, as they can be bought twice.
let waiting = false;
const parts = {};

const off = () => !state.connected || waiting;
const running = () => ["playing", "paused"].includes(state.room.state);
const table = (message) => app.send({ game: "dungeon", v: state.room.v, ...message });
const move = (choice) => table({ t: "act", move: choice });
const count = (n, one, many = `${one}s`) => `${n} ${n === 1 ? one : many}`;

function act(message) {
  if (waiting || !app.send({ t: "do", ...message })) return;
  waiting = true;
  draw();
}

export function refused() {
  waiting = false;
  if (state) draw();
}

// Redraws one part of the page, only if what it shows has changed: a bot's move
// must not swallow a tap somewhere else.
function show(name, data, build) {
  const part = parts[name];
  part.element.hidden = !data;
  const key = JSON.stringify(data);
  if (!data || key === part.key) {
    if (!data) part.key = "";
    return;
  }
  part.key = key;
  part.element.replaceChildren(...build(data).filter(Boolean));
}

const bar = (hp, max) => {
  const fill = el("i");
  fill.style.width = `${(100 * hp) / max}%`;
  return el("span", { className: "dun-bar" }, fill);
};

// --- Getting ready ------------------------------------------------------------------

function heroCard({ hero, gear, disabled }) {
  const classes = CLASSES.map((name, cls) => {
    const pick = button("", () => act({ do: "hero", cls }), { disabled });
    pick.append(face(cls), el("b", {}, name));
    pick.setAttribute("aria-pressed", String(hero?.cls === cls));
    return pick;
  });
  const inside = [el("h2", {}, "Your hero"), el("div", { className: "dun-classes" }, ...classes)];
  if (!hero) return [...inside, el("p", {}, "Pick a class. You can change it between delves.")];
  inside.push(
    el("p", {}, ABOUT[hero.cls]),
    el("p", { className: "dun-stats" }, el("span", {}, "Level ", el("b", {}, `${hero.level} of ${MAX_LEVEL}`)), el("span", {}, "Health ", el("b", {}, String(hero.health))), el("span", {}, "Gear ", el("b", {}, `${hero.gear} of ${MAX_GEAR}`))),
  );
  if (gear && hero.gear < MAX_GEAR) {
    inside.push(button(`Put on a piece of gear: +2 health (${gear} to share)`, () => act({ do: "fit", gear: hero.gear + 1 }), { className: "dun-wide", disabled }));
  }
  return inside;
}

function seatRow(seat, index, { you, connected }, heroes) {
  const row = el("li", {});
  const add = (text, label, onclick) => {
    const made = button(text, onclick, { disabled: !connected });
    made.setAttribute("aria-label", label);
    row.append(made);
  };
  if (!seat) {
    row.append(el("span", {}, "Room for one more"));
    if (you === null) add("Join", `Join in place ${index + 1}`, () => table({ t: "sit", seat: index }));
    else add("Hire a hand", `Hire a bot for place ${index + 1}`, () => table({ t: "bot", seat: index }));
    return row;
  }
  const hero = !seat.bot && heroes.find((one) => one.seat === index);
  const about = seat.bot ? "hired hand" : hero ? `level ${hero.level} ${CLASSES[hero.cls].toLowerCase()}` : "no class picked yet";
  if (hero) row.append(face(hero.cls));
  row.append(el("span", {}, el("b", {}, you === index ? `${seat.name} (you)` : seat.name), el("small", {}, `${about}${seat.online ? "" : ", offline"}`)));
  if (you === index) add("Leave", "Leave the party", () => table({ t: "leave" }));
  else if (seat.bot ? you !== null : !seat.online) add("Remove", `Remove ${seat.name}`, () => table({ t: "free", seat: index }));
  return row;
}

function partyCard({ seats, you, connected, heroes, canStart, night }) {
  const inside = [el("h2", {}, "The party"), el("ul", { className: "plain dun-seats" }, ...seats.map((seat, i) => seatRow(seat, i, { you, connected }, heroes)))];
  if (you === null) return inside;
  if (!canStart) return [...inside, el("p", {}, "It takes at least two. A hired hand will do.")];
  return [
    ...inside,
    el("p", {}, night ? "\u263e It is night: the woods are harder, and pay better." : "It is day in the woods. After nightfall they are harder, and pay better."),
    button("Into the woods", () => table({ t: "start" }), { className: "dun-go", disabled: !connected }),
  ];
}

function mealCard({ meals, packed, disabled }) {
  const have = meals.map((meal, i) => ({ ...meal, i })).filter((meal) => meal.count);
  const inside = [el("h2", {}, "A meal to bring")];
  if (!have.length) return [...inside, el("p", {}, "Nothing is cooked. The kitchen at camp makes meals that help on a delve.")];
  const pick = (meal, name, about) => {
    const made = button("", () => act({ do: "pack", meal }), { disabled });
    made.append(el("b", {}, name), el("small", {}, about));
    made.setAttribute("aria-pressed", String(packed === meal));
    return made;
  };
  return [...inside, el("div", { className: "dun-meals" }, ...have.map(({ name, count: left, i }) => pick(i + 1, `${name[0].toUpperCase()}${name.slice(1)} \u00d7${left}`, MEALS[i])), pick(0, "No meal", "Save them for later."))];
}

async function claim(who, name) {
  if (await ask(`Take over ${name}'s hero on this phone? If you have a hero, ${name} gets yours.`, "Take over")) act({ do: "claim", who });
}

function heroesCard({ heroes, materials, gear, disabled }) {
  const rows = heroes.map(({ name, mine, cls, level }, who) => {
    const row = el("li", {}, face(cls), el("span", {}, el("b", {}, name), el("small", {}, `level ${level} ${CLASSES[cls].toLowerCase()}`)));
    if (!mine) {
      const take = button("Take over", () => claim(who, name), { disabled });
      take.setAttribute("aria-label", `Take over ${name}'s hero`);
      row.append(take);
    }
    return row;
  });
  return [
    el("h2", {}, "Brought home"),
    el("p", {}, `${count(materials, "material")} and ${count(gear, "piece")} of gear nobody is wearing. Materials trim the camp's buildings, and some visitors trade for them.`),
    rows.length > 1 && el("details", {}, el("summary", {}, "Lost or new phone?"), el("p", {}, "Heroes belong to a phone. Take over the one that was yours."), el("ul", { className: "plain dun-seats" }, ...rows)),
  ];
}

const RESULTS = { won: ["The Hollow Bear is beaten!", "Everyone who set out goes up a level."], lost: ["The party fell.", "Whatever wasn't sent home is lost, but nobody loses levels or gear."], home: ["Home safe.", "Everything the party found came back."] };

function resultCard({ view: { outcome, banked, bankedGear, log } }) {
  const [title, text] = RESULTS[outcome];
  return [el("h2", {}, title), el("p", {}, `${text} Brought home: ${count(banked, "material")} and ${count(bankedGear, "piece")} of gear.`), logList(log.slice(-4))];
}

// --- The delve -------------------------------------------------------------------------

function trail({ stage }) {
  const steps = Array.from({ length: BOSS + 1 }, (_, i) => el("i", { className: `${i < stage ? "past" : i === stage ? "here" : ""} ${FIRES.includes(i) ? "fire" : i === BOSS ? "boss" : ""}` }));
  const room = stage + 1 - FIRES.filter((fire) => fire < stage).length;
  const text = stage === BOSS ? "The bear's den" : FIRES.includes(stage) ? "Campfire" : `Room ${room} of 8`;
  return [el("b", {}, text), el("span", { className: "dun-steps" }, ...steps)];
}

const has = (legal, what, at) => legal.find((one) => one.do === what && (at === undefined || one.at === at));

function foe({ kind, name, hp, max, target, damage }, index, { party, you, legal, disabled }) {
  const made = button("", () => {
    const shot = aiming && has(state.room.legal, "skill", index);
    const choice = shot || has(state.room.legal, "attack", index);
    aiming = false;
    if (choice) move(choice);
  });
  const reach = has(legal, "attack", index);
  made.disabled = disabled || !reach;
  made.className = `dun-foe${hp ? "" : " down"}${kind === BOSS ? " bear" : ""}`;
  made.append(beast(kind), el("b", {}, name), bar(hp, max));
  const whom = target === you ? "you" : party[target].name;
  made.append(el("small", {}, hp ? `${hp} of ${max}` : "down"));
  if (hp) made.append(el("span", { className: `dun-intent${target === you ? " mine" : ""}` }, `Will hit ${whom}: ${damage}`));
  const mine = party[you];
  if (hp && mine?.at === index) made.classList.add("picked");
  made.setAttribute("aria-label", hp ? `${reach ? "Attack " : ""}${name}, ${hp} of ${max} health, will hit ${whom} for ${damage}` : `${name}, down`);
  return made;
}

function fightScene(data) {
  const row = (front) => {
    const foes = data.enemies.map((enemy, i) => [enemy, i]).filter(([enemy]) => enemy.front === front);
    return foes.length && el("div", { className: `dun-row${front ? " front" : ""}` }, ...foes.map(([enemy, i]) => foe(enemy, i, data)));
  };
  return [row(false), row(true)];
}

const TITLES = { path: "Two ways on", trap: "A trap!", door: "A carved door", camp: "A campfire" };

// What the party has to go on, which can be different for each phone.
function clue({ phase, text, secret, said, options, party, you, pot, potGear }) {
  if (phase === "path") return "Pick a way. If the party can't agree, each side rolls for it.";
  if (phase === "event") return text;
  if (phase === "camp") {
    const deeper = pot - Math.floor(pot / 2);
    return `Everyone rests. The party is carrying ${count(pot, "material")} and ${count(potGear, "piece")} of gear. Go home and keep it all, or go deeper: ${deeper} and the gear are sent home, and the other ${pot - deeper} could be lost.`;
  }
  const trap = phase === "trap";
  const reader = party.findIndex(({ cls }) => cls === (trap ? SCOUT : MAGE));
  if (secret !== undefined) return `Only you can ${trap ? "see it: the safe way is" : "read it: the word is"} \u201c${options[secret]}\u201d. ${party.some(({ hired }, i) => !hired && i !== you) ? "Tell the others!" : ""}`;
  if (said !== undefined) return `${party[reader].name} says: \u201cIt's ${options[said]}!\u201d`;
  if (reader >= 0) return `${party[reader].name} can ${trap ? "see the safe way" : "read the runes"}. Ask!`;
  return trap ? "Nobody here can spot it. Pick a way, and everyone rolls: 4 or more jumps clear." : "Nobody here can read it. Pick a word, and everyone heaves: any 6 opens it.";
}

function choiceScene(data) {
  const { phase, options, party, legal, disabled } = data;
  const buttons = options.map((option, pick) => {
    const choice = legal.find((one) => one.pick === pick);
    const who = party.filter(({ vote }) => vote === pick).map(({ name }) => name);
    const made = button("", () => move({ n: state.room.view.n, pick }), { disabled: disabled || !choice });
    made.append(el("b", {}, option));
    if (who.length) made.append(el("small", {}, who.join(", ")));
    if (party[data.you]?.vote === pick) made.classList.add("picked");
    return made;
  });
  return [el("div", { className: "dun-note" }, el("h2", {}, TITLES[phase] ?? "Something odd"), el("p", {}, clue(data))), el("div", { className: "dun-options" }, ...buttons)];
}

function picked({ cls, do: what, at }, enemies) {
  if (what === "guard") return "guard";
  if (what === "step") return "change rows";
  if (what === "attack") return `attack ${enemies[at].name}`;
  return ["cleave", `aim at ${enemies[at]?.name}`, "blast"][cls];
}

function actionBar({ me, legal, enemies, others, disabled, aimed }) {
  const die = makeDie();
  setDie(die, me.die);
  die.setAttribute("role", "img");
  die.setAttribute("aria-label", `You rolled ${me.die}`);
  const { cls, hit, big, skills, front } = me;
  const shot = cls === SCOUT;
  const what = me.do
    ? `Your pick: ${picked(me, enemies)}. ${others.length ? `Waiting for ${others.join(" and ")}. You can still change it.` : ""}`
    : hit === 0
      ? "A 1 misses. Reroll, guard or change rows."
      : aimed
        ? `Tap an enemy for an aimed shot: ${big} damage.`
        : `Tap an enemy to attack: ${hit} damage.`;
  const make = (title, about, onclick, on, mine) => {
    const made = button("", onclick, { disabled: disabled || !on, className: mine ? "picked" : "" });
    made.append(el("b", {}, title), el("small", {}, about));
    return made;
  };
  const go = (name) => () => move(has(state.room.legal, name));
  const skill = make(
    SKILLS[cls],
    hit === 0 ? `would miss, ${skills} left` : `${shot ? `${big} to one` : `${big} each to the 2 weakest${cls === FIGHTER ? " in reach" : ""}`}, ${skills} left`,
    () => {
      if (!shot) return go("skill")();
      aiming = !aiming;
      draw();
    },
    has(legal, "skill"),
    me.do === "skill",
  );
  if (shot) skill.setAttribute("aria-pressed", String(aimed));
  return [
    el("div", { className: "dun-roll" }, el("div", { className: "dun-die" }, die), el("p", {}, what)),
    el(
      "div",
      { className: "dun-actions" },
      skill,
      make("Guard", "half damage", go("guard"), has(legal, "guard"), me.do === "guard"),
      make(front ? "Fall back" : "Step up", front ? "to the back row" : "to the front row", go("step"), has(legal, "step"), me.do === "step"),
      make("Reroll", me.rerolls ? `${me.rerolls} left` : "used", go("reroll"), has(legal, "reroll")),
    ),
  ];
}

function memberCard({ hero, seat, index, you, fight, enemies, connected }) {
  const { name, cls, level, hp, max, front, die } = hero;
  const card = el("li", { className: hp ? "" : "down" }, face(cls));
  const doing = !fight ? "" : !hp ? "down until the fight ends" : `${front ? "Front" : "Back"} row, rolled ${die}. ${hero.do ? `Will ${picked(hero, enemies)}.` : "Choosing\u2026"}`;
  card.append(el("span", {}, el("b", {}, index === you ? `${name} (you)` : name), el("small", {}, `level ${level} ${CLASSES[cls].toLowerCase()}, ${hp} of ${max} health`), bar(hp, max), doing && el("small", {}, doing)));
  const add = (text, label, onclick) => {
    const made = button(text, onclick, { disabled: !connected });
    made.setAttribute("aria-label", label);
    card.append(made);
  };
  if (!seat) {
    if (you === null) add("Play", `Play ${name}`, () => table({ t: "sit", seat: index }));
    else add("Hire a hand", `Have a bot play ${name}`, () => table({ t: "bot", seat: index }));
  } else if (seat.name !== name) {
    card.lastElementChild.append(el("small", {}, `played by ${seat.name}${seat.bot ? " (bot)" : ""}`));
  }
  if (seat && !seat.online && you !== null) add("Free", `Free ${name}'s place, as ${seat.name} is offline`, () => table({ t: "free", seat: index }));
  return card;
}

const logList = (lines) => el("ul", { className: "dun-log" }, ...lines.map((line) => el("li", {}, line)));

async function leave() {
  const { seats, you, view } = state.room;
  const alone = !seats.some((seat, i) => seat && !seat.bot && i !== you);
  const loss = alone ? `This ends the delve. Only what was sent home is kept: ${count(view.banked, "material")}.` : "Someone else or a bot can play your hero, and you still share what they bring home.";
  if (await ask(`Leave the woods? ${loss}`, "Leave")) table({ t: "leave" });
}

// --- The page ----------------------------------------------------------------------------

export function create(theRoot, theApp) {
  app = theApp;
  root = theRoot;
  top = townTop(root);
  const add = (name, tag, className) => {
    parts[name] = { element: el(tag, { className, hidden: true }), key: "" };
    root.append(parts[name].element);
  };
  add("result", "section", "dun-card dun-result");
  const scene = el("section", { className: "dun-scene" });
  scene.innerHTML = WOODS;
  root.append(scene);
  for (const [name, className] of [["trail", "dun-trail"], ["paused", "dun-paused"], ["fight", "dun-fight"], ["choice", "dun-choice"]]) {
    parts[name] = { element: el("div", { className, hidden: true }), key: "" };
    scene.append(parts[name].element);
  }
  parts.scene = { element: scene };
  add("actions", "section", "dun-card dun-mine");
  add("log", "section", "dun-card");
  add("members", "ul", "plain dun-card dun-members");
  add("loot", "section", "dun-card");
  add("hero", "section", "dun-card");
  add("party", "section", "dun-card");
  add("meal", "section", "dun-card");
  add("heroes", "section", "dun-card");
  parts.log.element.setAttribute("role", "status");
  const rules = el("div");
  rules.innerHTML = HELP; // our own text
  root.append(el("details", { className: "help" }, el("summary", {}, "Help"), rules));
}

function drawDelve(on) {
  const { room, connected } = state;
  const { view, you, seats, legal } = room;
  const paused = room.state === "paused";
  const disabled = !connected || paused;
  const fight = on && view.phase === "fight";
  const me = fight && you !== null && view.party[you];
  if (!fight || !has(legal, "skill")) aiming = false;
  parts.scene.element.hidden = !on;
  parts.scene.element.classList.toggle("night", Boolean(on && view.night));
  show("trail", on && { stage: view.stage }, trail);
  show("paused", on && paused && { paused }, () => ["Someone has left. Fill their place below to go on."]);
  // Only what the enemies show, so that the others' picks don't redraw them.
  show("fight", fight && { enemies: view.enemies, party: view.party.map(({ name }, i) => ({ name, at: i === you ? view.party[i].at : undefined })), you, legal, disabled }, fightScene);
  const { phase, text, secret, said, options, pot, potGear } = view ?? {};
  show("choice", on && !fight && { phase, text, secret, said, options, pot, potGear, party: view.party, you, legal, disabled }, choiceScene);
  const others = on ? view.party.filter((hero, i) => i !== you && hero.hp && !hero.do).map(({ name }) => name) : [];
  show("actions", me && me.hp > 0 && { me, legal, enemies: view.enemies.map(({ name }) => ({ name })), others, disabled, aimed: aiming }, actionBar);
  show("log", on && view.log.length > 0 && { log: view.log }, ({ log }) => [el("h2", {}, "What happened"), logList(log)]);
  show("members", on && { party: view.party, seats, you, fight, enemies: view.enemies, connected }, ({ party }) =>
    party.map((hero, index) => memberCard({ hero, seat: seats[index], index, you, fight, enemies: view.enemies, connected })));
  show("loot", on && { pot, potGear, banked: view.banked, bankedGear: view.bankedGear, meal: view.meal, seated: you !== null, connected }, (loot) => [
    el("p", {}, `Carrying ${count(loot.pot, "material")} and ${count(loot.potGear, "piece")} of gear. Sent home: ${loot.banked} and ${loot.bankedGear}.`),
    loot.meal > 0 && el("p", {}, `From the meal: ${MEALS[loot.meal - 1][0].toLowerCase()}${MEALS[loot.meal - 1].slice(1)}`),
    loot.seated ? button("Leave the woods", leave, { disabled: !loot.connected }) : el("p", {}, "You are watching."),
  ]);
}

function draw() {
  const { room, dungeon, world, connected } = state;
  if (!room || room.game !== "dungeon" || !dungeon || !world) return;
  const on = running();
  root.classList.toggle("in-woods", on);
  root.dataset.phase = on ? room.view.phase : room.state;
  drawDelve(on);
  const home = !on;
  const { heroes, materials, gear, meals, packed } = dungeon;
  const { seats, you, canStart, view } = room;
  show("result", home && room.state === "over" && { view: { outcome: view.outcome, banked: view.banked, bankedGear: view.bankedGear, log: view.log } }, resultCard);
  show("hero", home && { hero: heroes.find(({ mine }) => mine), gear, disabled: off() }, heroCard);
  show("party", home && { seats, you, connected, heroes, canStart, night: world.night }, partyCard);
  show("meal", home && { meals, packed, disabled: off() }, mealCard);
  show("heroes", home && (heroes.length > 0 || materials > 0) && { heroes, materials, gear, disabled: off() }, heroesCard);
}

export function render(theState) {
  const news = state?.dungeon !== theState.dungeon;
  state = { ...theState };
  top(theState);
  if (news || !state.connected) waiting = false;
  draw();
}

const HELP = `
<h3>Goal</h3>
<p>Take a party of two to four through eight rooms of haunted woods and beat the Hollow Bear. Win, and everyone who set out goes up a level. Bots can fill the other places.</p>
<h3>Fights</h3>
<ul>
  <li>Each round, every hero's die is rolled first. Look at yours, then choose. The higher the die, the harder you hit. A 1 always misses, and a 6 does 3 extra.</li>
  <li><b>Attack:</b> tap an enemy. Fighters must clear the front row before they can reach the back.</li>
  <li><b>Cleave, Blast and Aimed shot</b> hit harder or hit two, but you have only two in each fight, or three from level 4.</li>
  <li><b>Guard</b> halves what hits you. <b>Step up</b> and <b>Fall back</b> change your row: most enemies can only reach the front row while someone stands there.</li>
  <li><b>Reroll</b> rolls your die again, once a fight.</li>
  <li>Every enemy shows whom it will hit and how hard. The round plays out when everyone has picked, and you can change your pick until then.</li>
  <li>A hero with no health is out until the fight ends. If everyone falls, the delve is lost. After eight rounds the enemies hit harder and harder.</li>
</ul>
<h3>Between fights</h3>
<ul>
  <li>Everyone picks a way. If you don't agree, each side rolls a die and the highest wins. Bots don't vote.</li>
  <li>Only a <b>scout</b> sees the safe way past a trap, and only a <b>mage</b> can read a carved door. Their phone shows it to them alone, so speak up! Without one, the party has to roll.</li>
</ul>
<h3>Campfires</h3>
<p>There is one after the third room and one after the sixth. Everyone gets back half their health. Then choose: go home with everything, or go deeper. Going deeper sends half the materials and all the gear home, and the rest is lost if the party falls.</p>
<h3>What lasts</h3>
<ul>
  <li>Your hero keeps its level and gear all trip, even after a lost delve. A piece of gear adds 2 health, and a hero can wear three.</li>
  <li>Materials belong to everyone. They trim the camp's buildings, and some visitors trade for them.</li>
  <li>One meal from the camp's kitchen helps the whole party for one delve.</li>
  <li>The woods are day or night for a whole delve, as they were when it began. Night is harder and pays better.</li>
  <li>If you leave, a bot or someone else can play your hero. If nobody is left, only what was sent home is kept.</li>
</ul>
`;
