import { button, el } from "../../ui.js";
import { cardStylesheet, drawCard as drawPlain, inlineCard, suitIcon, suitName, suitOf } from "../cards.js";
import { playersStylesheet, playerStrip } from "../players.js";

export const file = "45S.EXE";
export const seatLabels = ["P1", "P2", "P3", "P4"];

// After a tap the next card or button can appear under the same finger, so a
// double tap would also use that one.
const TAP_GAP_MS = 600;

let lastTap = -TAP_GAP_MS;
let selected = new Set(); // cards picked to throw away in the draw
let drawn = ""; // what is on screen, to leave it alone when nothing changed

const isTrump = (code, trump) => suitOf(code) === trump || code === "AH";
const drawCard = (code, trump, onclick) => drawPlain(code, { tag: isTrump(code, trump) ? "trump" : "", onclick });
const nameOf = ({ seats }, seat) => seats[seat]?.name ?? seatLabels[seat];
const sideOf = (view, seat) => seat % view.sides;
const seatsOf = (view, side) => [...Array(view.players).keys()].filter((seat) => sideOf(view, seat) === side);
const sideName = (room, side) =>
  seatsOf(room.view, side)
    .map((seat) => nameOf(room, seat))
    .join(" & ");

export function status(room) {
  const { view, you, legal } = room;
  const name = (seat) => nameOf(room, seat);
  const mine = view.turn === you;
  if (view.winner !== null) {
    const us = you !== null && sideOf(view, you) === view.winner;
    return us ? "You win the match!" : `${sideName(room, view.winner)} ${view.sides === view.players ? "wins" : "win"} the match.`;
  }
  switch (view.phase) {
    case "scored":
      return legal.includes("deal") ? "Your deal." : `${name((view.dealer + 1) % view.players)} deals next.`;
    case "bid":
      return mine ? "Your bid." : `${name(view.turn)} is bidding.`;
    case "trump":
      return mine ? `You won the bid at ${view.bid}. Name trump.` : `${name(view.turn)} is naming trump.`;
    case "draw":
      if (!mine) return `${name(view.turn)} is drawing.`;
      return view.hand.length > 5 ? `Throw away at least ${view.hand.length - 5}, then draw.` : "Pick cards to throw away, then draw.";
    default:
      return mine ? `Your turn to ${view.trick.length ? "play" : "lead"}.` : `${name(view.turn)}'s turn.`;
  }
}

// What to do now, right above the cards: filled in when it's this player's
// move, and plain while they wait.
function prompt(room) {
  const { view, you, legal } = room;
  const name = (seat) => nameOf(room, seat);
  const mine = view.turn !== null && view.turn === you;
  let text;
  if (view.winner !== null) {
    text = status(room);
  } else if (view.phase === "scored") {
    const next = (view.dealer + 1) % view.players;
    return bar(legal.includes("deal"), legal.includes("deal") ? "YOUR DEAL: check the summary, then press Deal the next hand." : `Waiting for ${name(next)} to deal…`);
  } else if (!mine) {
    const doing = { bid: "bid", trump: "name trump", draw: "draw", play: view.trick.length ? "play" : "lead" }[view.phase];
    text = `Waiting for ${name(view.turn)} to ${doing}…`;
  } else if (view.phase === "bid") {
    text = legal.length > 1 ? "YOUR BID: pick a bid, or pass." : `YOUR BID: ${view.bid} is the top bid, so pass.`;
  } else if (view.phase === "trump") {
    text = `NAME TRUMP: you won the bid at ${view.bid}. Tap a suit.`;
  } else if (view.phase === "draw") {
    text = "DRAW: tap the cards to throw away, then press the button under them.";
  } else {
    text = view.trick.length ? "YOUR TURN: tap a card to play it." : "YOUR LEAD: tap a card to lead it.";
  }
  return bar(mine, text);
}

function bar(mine, text) {
  const line = el("p", { className: `prompt${mine ? " mine" : ""}` }, text);
  line.setAttribute("aria-live", "polite");
  return line;
}

// One player's strip: their part in the auction, their side's tricks and score.
function seatStrip(room, seat) {
  const { view } = room;
  const side = sideOf(view, seat);
  const tags = [];
  if (seat === view.dealer) tags.push("DEAL");
  if (view.phase === "bid" && view.bids[seat] !== null) tags.push(view.bids[seat] ? `BID ${view.bids[seat]}` : "PASS");
  else if (view.phase !== "bid" && seat === view.bidder) tags.push(`BID ${view.bid}`);
  if (view.phase === "draw" && view.drew[seat] !== null) tags.push(`DREW ${view.drew[seat]}`);
  const extra = [];
  if (view.phase === "play" || view.phase === "scored") {
    const won = view.tricks[side];
    const pips = el("span", { className: "tricks" }, ...Array.from({ length: 5 }, (_, i) => el("i", { className: i < won ? "on" : "" })));
    pips.setAttribute("role", "img");
    pips.setAttribute("aria-label", `${won} trick${won === 1 ? "" : "s"}`);
    extra.push(pips);
  }
  // Partners share a mark, a ring or a square.
  const mark = view.sides < view.players ? el("i", { className: `team${side ? " square" : ""}` }) : undefined;
  return playerStrip(nameOf(room, seat), { mark, up: view.turn === seat, tags, extra, score: view.scores[side] });
}

// Beside the cards: the trump suit, and what it was won with.
function trumpSide({ view }) {
  const patch = view.trump ? [suitIcon(view.trump), el("b", {}, suitName(view.trump))] : [el("b", {}, "?")];
  return el("div", { className: "side" }, el("p", {}, "Trump"), el("div", { className: "patch" }, ...patch), el("p", {}, view.bid ? `Bid ${view.bid}` : "No bid"));
}

function spot(card, trump, caption, won = false, up = false) {
  const picture = card ? drawCard(card, trump) : el("div", { className: "card empty" });
  return el("div", { className: `spot${won ? " won" : ""}${up ? " up" : ""}` }, picture, el("p", {}, caption));
}

// The kitty until it's picked up, then the trick being played, or the last
// trick until someone leads again.
function middle(room) {
  const { view } = room;
  const name = (seat) => nameOf(room, seat);
  const pile = (cards, text) =>
    [el("div", { className: "pile" }, el("div", {}, ...Array.from({ length: cards }, () => el("div", { className: "card facedown" }))), el("p", {}, text))];
  if (view.phase === "bid") return pile(3, "The kitty, for the top bidder");
  if (view.phase === "trump") return pile(3, `The kitty goes to ${name(view.bidder)}`);
  if (view.phase === "draw") return pile(1, `${name(view.turn)} to draw`);
  // Each trick starts with its leader, in seat order round the table.
  const cards = view.trick.length || !view.lastTrick ? view.trick : view.lastTrick.cards;
  const winner = view.trick.length ? null : view.lastTrick?.winner;
  const leader = cards.length ? cards[0].seat : view.turn;
  return [...Array(view.players).keys()].map((i) => {
    const seat = (leader + i) % view.players;
    const played = cards.find((item) => item.seat === seat);
    const won = seat === winner;
    const up = seat === view.turn;
    let caption = name(seat);
    if (up) caption = `▶ ${name(seat)}`; // the bar below says what they're doing
    else if (won) caption = `${name(seat)} won`;
    return spot(played?.card, view.trump, caption, won, up);
  });
}

function notes(room) {
  const { view } = room;
  const name = (seat) => nameOf(room, seat);
  const list = [];
  if (view.phase === "bid") {
    if (view.redealt) list.push(["Everyone passed, so the deal moved on."]);
    if (view.last) {
      const parts = [...Array(view.sides).keys()].map((side) => `${sideName(room, side)} ${view.last[side] >= 0 ? "+" : ""}${view.last[side]}`);
      list.push([`Last hand: ${parts.join(", ")}.`]);
    }
  }
  if (view.phase === "play") {
    if (view.trick.length && view.lastTrick) {
      const { cards, winner } = view.lastTrick;
      const shown = cards.flatMap(({ card }, i) => (i ? [", ", inlineCard(card)] : [inlineCard(card)]));
      list.push([`${name(winner)} won the last trick: `, ...shown, "."]);
    }
    if (view.best) list.push(["Best trump so far: ", inlineCard(view.best.card), `, ${name(view.best.seat)}.`]);
    const drew = [...Array(view.players).keys()].map((seat) => `${name(seat)} ${view.drew[seat]}`);
    list.push([`Cards drawn: ${drew.join(", ")}.`]);
  }
  return list.map((parts) => el("p", { className: "small" }, ...parts));
}

function summary(room) {
  const { view } = room;
  const { taken, change, made } = view.result;
  const sides = [...Array(view.sides).keys()];
  const bidSide = sideOf(view, view.bidder);
  const row = (label, values, className = "") =>
    el("tr", { className }, el("th", { scope: "row" }, ...label), ...values.map((value) => el("td", {}, String(value))));
  const signed = (points) => (points >= 0 ? `+${points}` : String(points));
  return el(
    "table",
    { className: "summary" },
    el("caption", {}, "HAND SUMMARY"),
    el("tr", {}, el("td"), ...sides.map((side) => el("th", { scope: "col" }, sideName(room, side)))),
    row(["Tricks, 5 each"], view.tricks.map((tricks) => tricks * 5)),
    row(view.best ? ["Best trump, ", inlineCard(view.best.card)] : ["No trump played"], sides.map((side) => (view.best && sideOf(view, view.best.seat) === side ? 5 : 0))),
    row([`Bid ${view.bid}: ${made ? "made" : "set"}`], sides.map((side) => (side !== bidSide ? "" : made ? "✓" : `${taken[side]} < ${view.bid}`))),
    row(["This hand"], change.map(signed), "total"),
  );
}

function discardMove(view) {
  let mask = 0;
  view.hand.forEach((code, i) => {
    if (selected.has(code)) mask |= 1 << i;
  });
  return { discard: mask };
}

export function render(root, room, connected, play) {
  const { view, legal } = room;
  if (!view) {
    drawn = "";
    return root.replaceChildren();
  }
  const drawing = view.phase === "draw" && view.turn === room.you;
  if (!drawing) selected = new Set();
  for (const code of selected) if (!view.hand.includes(code)) selected.delete(code);

  const now = JSON.stringify([view, legal, room.seats.map((seat) => seat?.name), room.you, connected, [...selected]]);
  if (root.querySelector(".ff") && drawn === now) return;
  drawn = now;
  const focused = root.contains(document.activeElement);

  const tap = (action) => () => {
    if (performance.now() - lastTap < TAP_GAP_MS) return;
    lastTap = performance.now();
    action();
  };
  const redraw = () => render(root, room, connected, play);
  const control = (label, action, properties) => button(label, action, { disabled: !connected, ...properties });

  const hand = (view.hand ?? []).map((code) => {
    if (drawing) {
      // Picking cards to throw away doesn't need the tap gap.
      const card = drawCard(code, view.trump, () => {
        if (selected.has(code)) selected.delete(code);
        else selected.add(code);
        redraw();
      });
      card.disabled = !connected;
      card.classList.toggle("selected", selected.has(code));
      card.setAttribute("aria-pressed", String(selected.has(code)));
      return card;
    }
    const card = drawCard(code, view.trump, tap(() => play(code)));
    const allowed = legal.includes(code);
    card.disabled = !connected || !allowed;
    // Grey only when it is this player's choice, not while they wait.
    card.classList.toggle("illegal", !allowed && view.phase === "play" && view.turn === room.you);
    return card;
  });

  const controls = [];
  const strings = legal.filter((move) => typeof move === "string");
  if (view.phase === "bid" && strings.length) {
    for (const move of strings.filter((move) => move.startsWith("bid:"))) {
      controls.push(control(`Bid ${move.slice(4)}`, tap(() => play(move))));
    }
    controls.push(control("Pass", tap(() => play("pass")), { className: "wide" }));
  } else if (view.phase === "trump" && strings.length) {
    for (const move of strings) {
      const suit = move.slice(6);
      const pick = control("", tap(() => play(move)), { className: "suit-pick" });
      pick.append(suitIcon(suit));
      pick.setAttribute("aria-label", `${suitName(suit)} are trump`);
      controls.push(pick);
    }
  } else if (drawing) {
    const move = discardMove(view);
    const allowed = legal.some((option) => option.discard === move.discard);
    const count = selected.size;
    const draws = 5 - (view.hand.length - count);
    const need = view.hand.length - 5 - count;
    let label = count === 0 ? "Keep all 5, draw none" : `Throw away ${count}, draw ${draws}`;
    if (need > 0) label = `Pick ${need} more to throw away`;
    controls.push(control(label, tap(() => play(move)), { className: "primary", disabled: !connected || !allowed }));
    if (view.hand.length > 5) {
      controls.push(el("p", { className: "small" }, `You hold the kitty too, so you throw away at least ${view.hand.length - 5}.`));
    }
  } else if (legal.includes("deal")) {
    controls.push(control("Deal the next hand", tap(() => play("deal")), { className: "primary" }));
  }

  const hands = el("div", { className: `hand${hand.length > 5 ? " many" : ""}` }, ...hand);
  hands.setAttribute("role", "group");
  hands.setAttribute("aria-label", drawing ? "Your cards: tap the ones to throw away" : "Your cards");
  const style = el("link", { rel: "stylesheet", href: new URL("forty_fives.css", import.meta.url).href });
  // This player at the bottom, and the rest in turn order above the cards.
  const below = room.you < view.players ? room.you ?? 0 : 0;
  const others = Array.from({ length: view.players - 1 }, (_, i) => (below + 1 + i) % view.players);
  const table = el(
    "div",
    { className: "ff cards" },
    el("div", { className: "others" }, ...others.map((seat) => seatStrip(room, seat))),
    el("div", { className: "middle" }, trumpSide(room), el("div", { className: "trick" }, ...middle(room))),
    seatStrip(room, below),
    prompt(room),
    ...(hand.length ? [hands] : []),
    ...(controls.length ? [el("div", { className: "buttons" }, ...controls)] : []),
    ...(view.phase === "scored" ? [summary(room)] : []),
    ...notes(room), // last, so the cards don't move as these come and go
  );
  // The stylesheet stays put; loading it again would make the table flicker.
  const old = root.querySelector(".ff");
  if (old) old.replaceWith(table);
  else root.replaceChildren(cardStylesheet(), playersStylesheet(), style, table);

  // Handhelds move between buttons with a d-pad, so don't lose their place.
  if (focused) table.querySelector("button:not(:disabled)")?.focus({ preventScroll: true });
}

export const help = `
<p>Auction 45s, a trick-taking card game for 2 to 4. Two or three play each for themselves; four play as two partnerships, sitting across from each other (players 1 and 3 against 2 and 4).</p>
<h3>Goal</h3>
<p>Be the first to 120 points. Scores are checked only at the end of a hand. If the bidder makes their bid and reaches 120, they win, even if someone else passed 120 on the same hand. Otherwise the highest score at 120 or more wins; if that is a tie, play another hand.</p>
<h3>The deal</h3>
<ul>
  <li>Each player gets 5 cards, and 3 more go face down as the kitty. The deal passes to the left every hand.</li>
</ul>
<h3>Bidding</h3>
<ul>
  <li>Starting on the dealer's left, each player bids once: 15, 20, 25 or 30, or passes.</li>
  <li>Every bid must be higher than the one before. The dealer can't match a bid; they must go higher too.</li>
  <li>If everyone passes, the cards are thrown in and the next player deals.</li>
  <li>The highest bidder names trump and takes the kitty.</li>
</ul>
<h3>The draw</h3>
<ul>
  <li>Starting on the dealer's left, each player throws away any of their cards, face down, and is dealt as many new ones. The bidder goes last.</li>
  <li>The bidder holds 8 cards with the kitty, so throws away at least 3, and also ends up with 5.</li>
  <li>Everyone sees how many cards each player drew, but not which.</li>
</ul>
<h3>Card order, high to low</h3>
<p>The ace of hearts (A♥) is always a trump, and always the third-best one, whatever suit is trump.</p>
<table>
  <tr><th>Suit</th><th>High to low</th></tr>
  <tr><td>♠ ♣ trump</td><td>5 J A♥ A K Q 2 3 4 6 7 8 9 10</td></tr>
  <tr><td>♠ ♣</td><td>K Q J A 2 3 4 5 6 7 8 9 10</td></tr>
  <tr><td>♦ trump</td><td>5 J A♥ A K Q 10 9 8 7 6 4 3 2</td></tr>
  <tr><td>♦</td><td>K Q J 10 9 8 7 6 5 4 3 2 A</td></tr>
  <tr><td>♥ trump</td><td>5 J A♥ K Q 10 9 8 7 6 4 3 2</td></tr>
  <tr><td>♥</td><td>K Q J 10 9 8 7 6 5 4 3 2</td></tr>
</table>
<p>In black suits, low cards are better; in red suits, high cards are better.</p>
<h3>Playing a trick</h3>
<ul>
  <li>The bidder leads the first trick, and after that whoever won the last trick leads.</li>
  <li>If a plain suit is led, follow suit or play a trump. If you can't follow suit, play anything.</li>
  <li>If a trump is led, you must play a trump if you have one. But the 5 and J of trumps and A♥ can be held back when they outrank the trump that was led.</li>
  <li>The highest trump wins the trick. With no trump in it, the highest card of the suit led wins.</li>
  <li>Cards you can't play are greyed out, and trumps are tagged [TRUMP].</li>
</ul>
<h3>Scoring</h3>
<ul>
  <li>5 points for each trick won, and 5 more for winning the trick with the highest trump played that hand. A hand is worth 30, or 25 if no trump was played.</li>
  <li>If the bidder's side takes at least what they bid, they score everything they took. If not, they are set: the bid is taken off their score, which can go below zero.</li>
  <li>Everyone else scores what they took.</li>
</ul>
`;
