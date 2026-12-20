import { button, el } from "../../ui.js";
import { cardName, drawCard, inlineCard, suitIcon, suitName } from "./cards.js";

export const file = "45S.EXE";
export const seatLabels = ["Player 1", "Player 2"];

// After a tap the next card or button can appear under the same finger, so a
// double tap would also use that one.
const TAP_GAP_MS = 600;

let lastTap = -TAP_GAP_MS;
let robbing = false; // choosing which card to give up
let drawn = ""; // what is on screen, to leave it alone when nothing changed

const nameOf = ({ seats }, seat) => seats[seat]?.name ?? seatLabels[seat];

export function status(room) {
  const { view, you, legal } = room;
  const name = (seat) => nameOf(room, seat);
  if (view.winner !== null) {
    return view.winner === you ? "You win the match!" : `${name(view.winner)} wins the match.`;
  }
  if (view.phase === "scored") {
    return legal.includes("deal") ? "Your deal." : `${name(1 - view.dealer)} deals next.`;
  }
  if (view.phase === "ready") {
    if (legal.includes("ready")) return "Look at your cards, then start.";
    const waiting = [0, 1].filter((seat) => !view.ready[seat]);
    return `Waiting for ${waiting.map(name).join(" and ")} to be ready.`;
  }
  const action = view.led ? "play" : "lead";
  return view.turn === you ? `Your turn to ${action}.` : `${name(view.turn)}'s turn to ${action}.`;
}

function scoreTable(room) {
  const { view } = room;
  const row = (seat) =>
    el(
      "tr",
      {},
      el("th", { scope: "row" }, nameOf(room, seat), el("small", {}, seat === view.dealer ? " dealt" : "")),
      el("td", {}, String(view.tricks[seat])),
      el("td", { className: "total" }, String(view.scores[seat])),
    );
  const heads = ["", "Tricks", "Score"].map((text) => el("th", { scope: "col" }, text));
  return el("table", { className: "scores" }, el("tr", {}, ...heads), row(0), row(1));
}

function spot(card, trump, caption, won = false) {
  const picture = card ? drawCard(card, trump) : el("div", { className: "card empty" });
  return el("div", { className: `spot${won ? " won" : ""}` }, picture, el("p", {}, caption));
}

// The turned-up card before play, then the trick being played, or the last
// trick until someone leads again.
function middle(room) {
  const { view } = room;
  const name = (seat) => nameOf(room, seat);
  if (view.phase === "ready") {
    const taken = view.robber !== null;
    return [spot(view.turnUp, view.trump, taken ? `${name(view.robber)} took it` : "Turned up", taken)];
  }
  if (view.led) {
    return [
      spot(view.led.card, view.trump, name(view.led.seat)),
      spot(null, view.trump, name(1 - view.led.seat)),
    ];
  }
  if (!view.lastTrick) return [spot(null, view.trump, `${name(view.turn)} leads`)];
  return view.lastTrick.cards.map(({ card, seat }) => {
    const won = seat === view.lastTrick.winner;
    return spot(card, view.trump, won ? `${name(seat)} won` : name(seat), won);
  });
}

function notes(room) {
  const { view } = room;
  const name = (seat) => nameOf(room, seat);
  const list = [];
  if (view.phase === "ready" && view.points) {
    list.push([`Last hand: ${name(0)} +${view.points[0]}, ${name(1)} +${view.points[1]}.`]);
  }
  if (view.phase === "play") {
    if (view.robber !== null) list.push([`${name(view.robber)} robbed the `, inlineCard(view.turnUp), "."]);
    if (view.led && view.lastTrick) {
      const { cards, winner } = view.lastTrick;
      list.push([`${name(winner)} won the last trick: `, inlineCard(cards[0].card), " then ", inlineCard(cards[1].card), "."]);
    }
    if (view.best) list.push(["Best trump so far: ", inlineCard(view.best.card), `, ${name(view.best.seat)}.`]);
  }
  return list.map((parts) => el("p", { className: "small" }, ...parts));
}

function summary(room) {
  const { view } = room;
  const row = (label, values, className = "") =>
    el("tr", { className }, el("th", { scope: "row" }, ...label), ...values.map((value) => el("td", {}, String(value))));
  const bonus = [0, 1].map((seat) => (view.best?.seat === seat ? 5 : 0));
  return el(
    "table",
    { className: "summary" },
    el("caption", {}, "HAND SUMMARY"),
    el("tr", {}, el("td"), ...[0, 1].map((seat) => el("th", { scope: "col" }, nameOf(room, seat)))),
    row(["Tricks, 5 each"], view.tricks.map((tricks) => tricks * 5)),
    row(view.best ? ["Best trump, ", inlineCard(view.best.card)] : ["No trump played"], bonus),
    row(["This hand"], view.points.map((points) => `+${points}`), "total"),
  );
}

export function render(root, room, connected, play) {
  const { view, legal } = room;
  if (!view) {
    drawn = "";
    return root.replaceChildren();
  }
  const mayRob = legal.some((move) => move.startsWith("rob:"));
  if (!mayRob) robbing = false;

  const now = JSON.stringify([view, legal, room.seats.map((seat) => seat?.name), room.you, connected, robbing]);
  if (root.querySelector(".ff") && drawn === now) return;
  drawn = now;
  const focused = root.contains(document.activeElement);

  const tap = (action) => () => {
    if (performance.now() - lastTap < TAP_GAP_MS) return;
    lastTap = performance.now();
    action();
  };
  const choose = (value) =>
    tap(() => {
      robbing = value;
      render(root, room, connected, play);
    });
  const control = (label, action, properties) => button(label, action, { disabled: !connected, ...properties });

  const hand = (view.hand ?? []).map((code) => {
    const move = robbing ? `rob:${code}` : code;
    const card = drawCard(code, view.trump, tap(() => play(move)));
    const allowed = legal.includes(move);
    card.disabled = !connected || !allowed;
    // Grey only when it is this player's choice, not while they wait.
    card.classList.toggle("illegal", !allowed && (robbing || view.turn === room.you));
    return card;
  });

  const controls = [];
  if (robbing) {
    controls.push(el("p", {}, "Tap the card to give up for the ", inlineCard(view.turnUp), "."));
    controls.push(control("Cancel", choose(false)));
  } else if (mayRob) {
    const rob = control("Rob the ", choose(true));
    rob.append(inlineCard(view.turnUp));
    rob.setAttribute("aria-label", `Rob the ${cardName(view.turnUp)}`);
    controls.push(rob, control("Keep my cards", tap(() => play("ready"))));
  } else if (legal.includes("ready")) {
    controls.push(control("Ready", tap(() => play("ready"))));
  } else if (legal.includes("deal")) {
    controls.push(control("Deal the next hand", tap(() => play("deal"))));
  }

  const hands = el("div", { className: "hand" }, ...hand);
  hands.setAttribute("role", "group");
  hands.setAttribute("aria-label", "Your cards");
  const style = el("link", { rel: "stylesheet", href: new URL("forty_fives.css", import.meta.url).href });
  const table = el(
    "div",
    { className: "ff" },
    el("p", { className: "trump" }, suitIcon(view.trump), `${suitName(view.trump).toUpperCase()} ARE TRUMP`, suitIcon(view.trump)),
    el("div", { className: "felt" }, scoreTable(room), el("div", { className: "trick" }, ...middle(room))),
    ...(hand.length ? [hands] : []),
    ...(controls.length ? [el("div", { className: "buttons" }, ...controls)] : []),
    ...(view.phase === "scored" ? [summary(room)] : []),
    ...notes(room), // last, so the cards don't move as these come and go
  );
  // The stylesheet stays put; loading it again would make the table flicker.
  const old = root.querySelector(".ff");
  if (old) old.replaceWith(table);
  else root.replaceChildren(style, table);

  // Handhelds move between buttons with a d-pad, so don't lose their place.
  if (focused) table.querySelector("button:not(:disabled)")?.focus({ preventScroll: true });
}

export const help = `
<p>A trick-taking card game for two, with these house rules.</p>
<h3>Goal</h3>
<p>Be the first to 45 points. Scores are checked only at the end of a hand. If you are tied at 45 or more, play another hand until the tie breaks.</p>
<h3>The deal</h3>
<ul>
  <li>Each player gets 5 cards. The next card is turned up, and its suit is trump for that hand.</li>
  <li>The deal swaps every hand. The player who didn't deal leads the first trick, and after that whoever won the last trick leads.</li>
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
<h3>Robbing</h3>
<ul>
  <li>Before the first trick, whoever holds the ace of trumps may swap any card from their hand for the turned-up card. When hearts are trump, A♥ is the ace of trumps.</li>
  <li>If the turned-up card is itself an ace, the dealer may take it the same way.</li>
  <li>Robbing is optional. Both players tap Ready every hand, so nobody can tell who was asked.</li>
</ul>
<h3>Playing a trick</h3>
<ul>
  <li>If a plain suit is led, follow suit or play a trump. If you can't follow suit, play anything.</li>
  <li>If a trump is led, you must play a trump if you have one. But the 5 and J of trumps and A♥ can be held back when they outrank the trump that was led.</li>
  <li>The highest trump wins the trick. With no trump in it, the highest card of the suit led wins.</li>
  <li>Cards you can't play are greyed out, and trumps are tagged [TRUMP].</li>
</ul>
<h3>Scoring</h3>
<ul>
  <li>5 points for each trick you win.</li>
  <li>5 more for winning the trick with the highest trump played that hand. If no trump was played, nobody gets this bonus.</li>
</ul>
`;
