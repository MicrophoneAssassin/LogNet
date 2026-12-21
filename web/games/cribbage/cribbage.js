import { button, el } from "../../ui.js";
import { cardName, cardStylesheet, drawCard, inlineCard } from "../cards.js";

export const file = "CRIBBAGE.EXE";
export const seatLabels = ["P1", "P2"];

// After a tap the next card or button can appear under the same finger, so a
// double tap would also use that one.
const TAP_GAP_MS = 600;
const TARGET = 121;

let lastTap = -TAP_GAP_MS;
let selected = new Set(); // cards picked for the crib
let drawn = ""; // what is on screen, to leave it alone when nothing changed

const nameOf = ({ seats }, seat) => seats[seat]?.name ?? seatLabels[seat];
const whose = (room, seat) => (seat === room.you ? "your" : `${nameOf(room, seat)}'s`);
const points = (number) => `${number} point${number === 1 ? "" : "s"}`;

function skunk({ scores, winner }) {
  const loser = scores[1 - winner];
  if (loser <= 60) return " A double skunk!";
  return loser <= 90 ? " A skunk!" : "";
}

export function status(room) {
  const { view, you, legal } = room;
  if (view.winner !== null) {
    const score = `${view.scores[view.winner]} to ${view.scores[1 - view.winner]}`;
    return `${view.winner === you ? "You win" : `${nameOf(room, view.winner)} wins`}, ${score}.${skunk(view)}`;
  }
  if (view.phase === "scored") return legal.includes("deal") ? "Your deal." : `${nameOf(room, 1 - view.dealer)} deals next.`;
  if (view.phase === "discard") {
    if (legal.length) return `Throw two cards into ${whose(room, view.dealer)} crib.`;
    const slow = [0, 1].filter((seat) => !view.ready[seat]);
    return `Waiting for ${slow.map((seat) => nameOf(room, seat)).join(" and ")} to throw.`;
  }
  return view.turn === you ? "Your turn." : `${nameOf(room, view.turn)}'s turn.`;
}

// What to do now, right above the cards.
function prompt(room) {
  const { view, you, legal } = room;
  const mine = legal.length > 0;
  let text = status(room);
  if (view.winner === null) {
    const waiting = view.turn === null ? null : nameOf(room, view.turn);
    if (view.phase === "scored") {
      text = mine ? "YOUR DEAL: check the counts, then press Deal the next hand." : `Waiting for ${nameOf(room, 1 - view.dealer)} to deal…`;
    } else if (view.phase === "discard") {
      if (mine) text = `THROW TWO: tap two cards for ${whose(room, view.dealer)} crib.`;
    } else if (!mine) {
      text = `Waiting for ${waiting} to play…`;
    } else {
      const last = view.played.at(-1);
      const again = view.count > 0 && last.seat === you;
      text = view.count === 0 ? "YOUR LEAD: tap a card to play it." : again ? `${nameOf(room, 1 - you)} says go. PLAY AGAIN: tap a card.` : "YOUR TURN: tap a card to play it.";
    }
  }
  const line = el("p", { className: `prompt${mine ? " mine" : ""}` }, text);
  line.setAttribute("aria-live", "polite");
  return line;
}

// --- The board ---

function svg(tag, attributes, ...children) {
  const element = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
  element.append(...children);
  return element;
}

// Seat 0 has round pegs and seat 1 square ones, so color doesn't matter.
function peg(seat, x, y, back = false) {
  const attributes = { class: `peg${back ? " back" : ""}` };
  return seat === 0
    ? svg("circle", { ...attributes, cx: x, cy: y, r: 3 })
    : svg("rect", { ...attributes, x: x - 2.7, y: y - 2.7, width: 5.4, height: 5.4 });
}

// Three rows of forty holes, joined into one track that winds right, left and
// right again. The start sits before the first hole and 121 after the last.
const ROW_Y = [13, 39, 65];
const LANE = 4; // from the middle of the track to each player's holes
function holeAt(seat, score) {
  const row = score === 0 ? 0 : Math.min(2, Math.floor((score - 1) / 40));
  const step = score - row * 40; // 1 to 40, 0 at the start, 41 at the end
  let x = 28 + (step - 1) * 6.3 + Math.floor((step - 1) / 5) * 2.6;
  if (step === 0) x = 17;
  if (step === 41) x = 304;
  const back = row === 1;
  // Seat 0 keeps to the same side of the track, so its lane swaps on the way back.
  return [back ? 320 - x : x, ROW_Y[row] + (seat === 0) * (back ? 2 : -2) * LANE + (back ? -LANE : LANE)];
}

function board(room) {
  const { view } = room;
  const parts = [svg("path", { class: "track", d: "M17 13H292a13 13 0 0 1 0 26H28a13 13 0 0 0 0 26H304" })];
  for (const seat of [0, 1]) {
    for (let score = 0; score <= TARGET; score++) {
      const [cx, cy] = holeAt(seat, score);
      parts.push(svg("circle", { class: "hole", cx, cy, r: score === TARGET ? 2.4 : 1.4 }));
    }
  }
  // The skunk lines, after 60 and 90.
  for (const [score, y] of [[60, ROW_Y[1]], [90, ROW_Y[2]]]) {
    const x = (holeAt(0, score)[0] + holeAt(0, score + 1)[0]) / 2;
    parts.push(svg("line", { class: "skunk", x1: x, x2: x, y1: y - 9, y2: y + 9 }));
  }
  for (const [score, y] of [[20, 28.5], [40, 28.5], [60, 54.5], [80, 54.5], [100, 80.5], [120, 80.5]]) {
    parts.push(svg("text", { x: holeAt(0, score)[0], y, "text-anchor": "middle" }, String(score)));
  }
  for (const seat of [0, 1]) {
    if (view.scores[seat] > 0) parts.push(peg(seat, ...holeAt(seat, view.back[seat]), true));
    parts.push(peg(seat, ...holeAt(seat, view.scores[seat])));
  }
  const picture = svg("svg", { class: "board", viewBox: "0 0 320 84", role: "img" }, ...parts);
  picture.setAttribute("aria-label", `Cribbage board: ${[0, 1].map((seat) => `${nameOf(room, seat)} ${view.scores[seat]}`).join(", ")}`);
  return picture;
}

// --- The table ---

const cardBack = () => el("span", { className: "back" });

// One player's side of the table: peg, name, cards left and score.
function playerStrip(room, seat, className) {
  const { view } = room;
  const shape = svg("svg", { viewBox: "0 0 8 8", "aria-hidden": "true" }, peg(seat, 4, 4));
  const up = view.winner === null && (view.turn === seat || (view.phase === "discard" && !view.ready[seat]));
  const strip = el("div", { className: `player ${className}${up ? " up" : ""}` }, shape, el("span", { className: "name" }, nameOf(room, seat)));
  if (seat === view.dealer) strip.append(el("span", { className: "crib-mark" }, "CRIB"));
  if (view.phase === "play") {
    const left = view.counts[seat];
    const backs = el("span", { className: "backs" }, ...Array.from({ length: left }, cardBack));
    backs.setAttribute("role", "img");
    backs.setAttribute("aria-label", `${left} card${left === 1 ? "" : "s"} left`);
    strip.append(backs);
  }
  const score = el("span", { className: "total" }, String(view.scores[seat]));
  score.setAttribute("role", "img");
  score.setAttribute("aria-label", points(view.scores[seat]));
  strip.append(score);
  return strip;
}

// While the crib is filling up: two cards from each player.
function cribSpot(room) {
  const { view } = room;
  const thrown = view.ready.filter(Boolean).length * 2;
  const slots = Array.from({ length: 4 }, (_, i) => el("div", { className: i < thrown ? "card facedown" : "card empty" }));
  const owner = whose(room, view.dealer);
  return el("div", { className: "middle crib" }, el("p", {}, `${owner[0].toUpperCase()}${owner.slice(1)} crib`), el("div", { className: "slots" }, ...slots));
}

// --- The play ---

function pegText(item) {
  const parts = [];
  if (item.fifteen) parts.push("fifteen for 2");
  if (item.thirtyOne) parts.push("thirty-one for 2");
  if (item.pairs) parts.push(`${{ 2: "a pair", 6: "three of a kind", 12: "four of a kind" }[item.pairs]} for ${item.pairs}`);
  if (item.run) parts.push(`a run of ${item.run} for ${item.run}`);
  if (item.last) parts.push(item.final ? "last card for 1" : "a go for 1");
  return parts.join(", ");
}

function plays(room) {
  const { view, you } = room;
  const below = you ?? 1;
  const cards = view.played.map((item, i) => {
    const card = drawCard(item.card);
    card.style.gridColumn = `${i + 1} / span 2`;
    card.style.gridRow = item.seat === below ? 2 : 1;
    card.classList.toggle("done", i < view.pile);
    card.setAttribute("aria-label", `${nameOf(room, item.seat)}: ${cardName(item.card)}, count ${item.count}`);
    return card;
  });
  const starter = view.starter ? drawCard(view.starter) : el("div", { className: "card empty" });
  return el(
    "div",
    { className: "middle play" },
    el("div", { className: "side" }, el("p", {}, "Starter"), starter, el("p", { className: "count" }, "Count ", el("b", {}, String(view.count)))),
    el("div", { className: "plays" }, ...cards),
  );
}

// The newest card and what it scored.
function lastPlay(room) {
  const { view } = room;
  const parts = [];
  if (view.played.length) {
    const item = { ...view.played.at(-1), final: view.played.length === 8 };
    const scored = pegText(item);
    parts.push(`${nameOf(room, item.seat)} played `, inlineCard(item.card), ` to make ${item.count}${scored ? `: ${scored}` : ""}.`);
    if (view.phase === "play" && view.winner === null && view.count === 0) parts.push(" The count starts again.");
  } else if (view.starter?.startsWith("J")) {
    parts.push(`The starter is a jack: 2 for ${nameOf(room, view.dealer)}.`);
  } else {
    parts.push("No cards played yet.");
  }
  return el("p", { className: "small" }, ...parts);
}

function counted(room) {
  const { view } = room;
  return view.counted.map((item) => {
    const kinds = [
      ["Fifteens", item.fifteens],
      ["pairs", item.pairs],
      ["runs", item.runs],
      ["flush", item.flush],
      ["his nobs", item.nobs],
    ].filter(([, number]) => number);
    const cut = drawCard(view.starter);
    cut.classList.add("cut");
    const line = kinds.map(([kind, number]) => `${kind} ${number}`).join(", ");
    return el(
      "section",
      { className: "counted" },
      el("h3", {}, el("span", {}, `${nameOf(room, item.seat)}'s ${item.crib ? "crib" : "hand"}`), el("span", {}, points(item.total))),
      el("div", { className: "five" }, ...item.cards.map((code) => drawCard(code)), cut),
      el("p", { className: "small" }, line ? `${line[0].toUpperCase()}${line.slice(1)}.` : "Nothing."),
    );
  });
}

export function render(root, room, connected, play) {
  const { view, legal } = room;
  if (!view) {
    drawn = "";
    return root.replaceChildren();
  }
  const throwing = view.phase === "discard" && legal.length > 0;
  if (!throwing) selected = new Set();
  for (const code of selected) if (!view.hand.includes(code)) selected.delete(code);

  const now = JSON.stringify([view, legal, room.seats.map((seat) => seat?.name), room.you, connected, [...selected]]);
  if (root.querySelector(".cribbage") && drawn === now) return;
  drawn = now;
  const focused = root.contains(document.activeElement) ? document.activeElement.dataset.card ?? "" : null;

  const tap = (action) => () => {
    if (performance.now() - lastTap < TAP_GAP_MS) return;
    lastTap = performance.now();
    action();
  };

  const hand = (view.hand ?? []).map((code) => {
    if (throwing) {
      // Picking cards doesn't need the tap gap. A third takes the oldest's place.
      const card = drawCard(code, {
        tag: selected.has(code) ? "crib" : "",
        onclick: () => {
          if (!selected.delete(code)) selected.add(code);
          if (selected.size > 2) selected.delete(selected.values().next().value);
          render(root, room, connected, play);
        },
      });
      card.disabled = !connected;
      card.classList.toggle("selected", selected.has(code));
      card.setAttribute("aria-pressed", String(selected.has(code)));
      return card;
    }
    const card = drawCard(code, { onclick: tap(() => play(code)) });
    const allowed = legal.includes(code);
    card.disabled = !connected || !allowed;
    // Grey only when it is this player's choice, not while they wait.
    card.classList.toggle("illegal", !allowed && view.phase === "play" && legal.length > 0);
    return card;
  });

  const controls = [];
  if (throwing) {
    const need = 2 - selected.size;
    const mask = view.hand.reduce((bits, code, i) => bits | (selected.has(code) ? 1 << i : 0), 0);
    const label = need ? `Pick ${need}${need === 1 ? " more" : ""} for the crib` : `Throw into ${whose(room, view.dealer)} crib`;
    controls.push(button(label, tap(() => play({ crib: mask })), { className: "primary", disabled: !connected || need > 0 }));
  } else if (legal.includes("deal")) {
    controls.push(button("Deal the next hand", tap(() => play("deal")), { className: "primary", disabled: !connected }));
  }

  const hands = el("div", { className: "hand" }, ...hand);
  hands.setAttribute("role", "group");
  hands.setAttribute("aria-label", throwing ? "Your cards: tap two for the crib" : "Your cards");
  const thrown = view.thrown?.length
    ? [el("p", { className: "small" }, "You threw ", inlineCard(view.thrown[0]), " and ", inlineCard(view.thrown[1]), ` into ${whose(room, view.dealer)} crib.`)]
    : [];
  const below = room.you ?? 1;
  const table = el(
    "div",
    { className: "cribbage cards" },
    board(room),
    playerStrip(room, 1 - below, "them"),
    ...(view.phase === "play" ? [plays(room)] : view.phase === "discard" ? [cribSpot(room)] : []),
    playerStrip(room, below, "me"),
    prompt(room),
    ...(hand.length ? [hands] : []),
    ...(controls.length ? [el("div", { className: "buttons" }, ...controls)] : []),
    ...(view.phase === "discard" ? [] : [lastPlay(room)]),
    ...counted(room),
    ...(view.phase === "scored" ? [] : thrown),
  );
  // The stylesheets stay put; loading them again would make the table flicker.
  const old = root.querySelector(".cribbage");
  const style = el("link", { rel: "stylesheet", href: new URL("cribbage.css", import.meta.url).href });
  if (old) old.replaceWith(table);
  else root.replaceChildren(cardStylesheet(), style, table);

  // Someone using a keyboard shouldn't lose their place.
  if (focused !== null) {
    const same = focused && table.querySelector(`button[data-card="${focused}"]:not(:disabled)`);
    (same || table.querySelector("button:not(:disabled)"))?.focus({ preventScroll: true });
  }
}

export const help = `
<p>Six-card Cribbage for two, a card game scored by moving pegs along a board.</p>
<h3>Goal</h3>
<p>Be the first to 121 points. The game stops the moment someone gets there, even in the middle of a hand.</p>
<h3>The crib</h3>
<ul>
  <li>Each player gets 6 cards. Both throw 2 of them, face down, into the crib: tap two cards, then press the button.</li>
  <li>The crib is a third hand, and its points go to the dealer. So throw good cards into your own crib, and poor ones into the other player's.</li>
  <li>One more card is then turned up, the starter. If it's a jack, the dealer scores 2 ("his heels").</li>
  <li>The deal changes hands every time.</li>
</ul>
<h3>The play</h3>
<ul>
  <li>The player who didn't deal goes first. Take turns to play one card, adding its value to the count. An ace is 1, and a 10, J, Q or K is 10.</li>
  <li>The count can't go over 31. If you have no card that fits, that's a "go", and the other player carries on while they can. This page says go for you.</li>
  <li>At 31, or when nobody can play, the count starts again from 0. Whoever didn't play the last card leads, if they have any left.</li>
  <li>Playing the last card before the count restarts scores 1, unless it made 31, which has points of its own.</li>
</ul>
<p>You score for the card you play:</p>
<table>
  <tr><th>Your card makes</th><th>Points</th></tr>
  <tr><td>A count of 15</td><td>2</td></tr>
  <tr><td>A count of 31</td><td>2</td></tr>
  <tr><td>A go, or the last card</td><td>1</td></tr>
  <tr><td>A pair with the card before</td><td>2</td></tr>
  <tr><td>Three of a kind in a row</td><td>6</td></tr>
  <tr><td>Four of a kind in a row</td><td>12</td></tr>
  <tr><td>A run of 3 or more</td><td>1 a card</td></tr>
</table>
<p>The cards of a run can come in any order, such as 4, 6, 5, but with nothing else between them. Cards from before the count restarted are greyed out and don't matter any more.</p>
<h3>Counting the hands</h3>
<p>After the play, each player's 4 cards are counted together with the starter: first the player who didn't deal, then the dealer's hand, then the dealer's crib. That order matters near 121.</p>
<table>
  <tr><th>In the five cards</th><th>Points</th></tr>
  <tr><td>Each set of cards adding to 15</td><td>2</td></tr>
  <tr><td>Each pair</td><td>2</td></tr>
  <tr><td>Each run of 3, 4 or 5</td><td>1 a card</td></tr>
  <tr><td>All 4 in your hand of one suit</td><td>4</td></tr>
  <tr><td>And the starter too</td><td>5</td></tr>
  <tr><td>The jack of the starter's suit</td><td>1</td></tr>
</table>
<ul>
  <li>A card can count in several ways at once. 7, 7, 8, 9 is a pair, two runs and two fifteens.</li>
  <li>An ace is always low, so Q, K, A is not a run.</li>
  <li>A flush in the crib only counts if all 5 cards match.</li>
  <li>The last one is called "his nobs". A starter jack isn't his nobs.</li>
</ul>
<h3>The board</h3>
<p>The track winds along the top row to 40, back along the middle to 80, and along the bottom to 121. Player 1 has round pegs and player 2 square ones. The solid peg is the score now, and the hollow one is where it was before, so the gap is the last points scored. The dashed lines come after 60 and 90. Losing with 90 or fewer is a skunk; with 60 or fewer, a double skunk. Those are only for bragging.</p>
<h3>On this page</h3>
<p>All points are counted for you, so there is no "muggins" (claiming points the other player missed). There is no cut for the first deal either: it is picked at random, then alternates between games.</p>
`;
