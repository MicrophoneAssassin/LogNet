import { el } from "../../ui.js";
import { playerStrip, playersStylesheet } from "../players.js";

export const file = "MANCALA.EXE";
export const seatLabels = ["P1", "P2"];

const PITS = 6;
const SIDE = 7;
const storeOf = (seat) => seat * SIDE + PITS;
const seedWord = (count) => `${count} ${count === 1 ? "seed" : "seeds"}`;

export function status({ view, you, seats }) {
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  const { turn, winner, last, pits } = view;
  if (turn === null) {
    if (winner === null) return "It's a draw, 24 each.";
    const score = `${pits[storeOf(winner)]} to ${pits[storeOf(1 - winner)]}`;
    return winner === you ? `You win, ${score}!` : `${name(winner)} wins, ${score}.`;
  }
  const next = turn === you ? "Your turn." : `${name(turn)}'s turn.`;
  if (last?.again) return turn === you ? "Last seed in your store. Go again!" : `${name(turn)} goes again.`;
  if (last?.took) return `${last.seat === you ? "You" : name(last.seat)} captured ${last.took}. ${next}`;
  return turn === you ? "Your turn. Tap a pit on the left." : next;
}

// A bowl with its seeds and their number. Seeds are only decoration: the number
// is what tells them apart.
function fill(bowl, cell, count, last) {
  const seeds = bowl.querySelector(".seeds");
  while (seeds.childElementCount > count) seeds.lastChild.remove();
  while (seeds.childElementCount < count) {
    seeds.append(el("i", { className: `c${(cell + seeds.childElementCount * 3) % 4}` }));
  }
  bowl.querySelector("b").textContent = count;
  bowl.classList.toggle("to", last?.to === cell);
  bowl.classList.toggle("from", last?.from === cell);
}

const bowlParts = () => [el("b"), el("span", { className: "seeds" })];

// The viewer's pits run down the left to their store at the bottom, and the
// other player's run up the right to theirs at the top, so seeds go round
// anticlockwise.
function build(root, title) {
  const link = el("link", { rel: "stylesheet", href: new URL("mancala.css", import.meta.url).href });
  const board = el("div", { className: "board" });
  const store = (side) => {
    const bowl = el("div", { className: `store ${side}` }, ...bowlParts());
    bowl.setAttribute("role", "img");
    return bowl;
  };
  board.append(store("far"));
  for (let row = 0; row < PITS; row++) {
    const near = el("button", { type: "button", className: "pit near" }, ...bowlParts());
    const far = el("div", { className: "pit far" }, ...bowlParts());
    far.setAttribute("role", "img");
    board.append(near, far);
  }
  board.append(store("near"));
  const mancala = el("div", { className: "mancala" }, board);
  mancala.setAttribute("role", "group");
  mancala.setAttribute("aria-label", `${title} board`);
  root.replaceChildren(playersStylesheet(), link, mancala);
}

export function render(root, room, connected, play) {
  const { view, legal, title, you, seats } = room;
  if (!view) return root.replaceChildren();
  if (!root.querySelector(".mancala")) build(root, title);
  const table = root.querySelector(".mancala");
  const me = you ?? 0;
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  const whose = (seat) => (seat === you ? "Your" : `${name(seat)}'s`);

  table.querySelectorAll(".strip").forEach((strip) => strip.remove());
  const strip = (seat) => {
    const tags = view.winner === seat ? ["WINNER"] : [];
    return playerStrip(name(seat), { up: view.turn === seat, tags, score: view.pits[storeOf(seat)] });
  };
  table.prepend(strip(1 - me));
  table.append(strip(me));

  for (const [side, seat] of [["near", me], ["far", 1 - me]]) {
    const store = table.querySelector(`.store.${side}`);
    const count = view.pits[storeOf(seat)];
    fill(store, storeOf(seat), count, view.last);
    store.setAttribute("aria-label", `${whose(seat)} store: ${seedWord(count)}`);
  }

  table.querySelectorAll(".pit.near").forEach((button, pit) => {
    const cell = me * SIDE + pit;
    const count = view.pits[cell];
    fill(button, cell, count, view.last);
    button.setAttribute("aria-label", `${whose(me)} pit ${pit + 1}: ${seedWord(count)}`);
    button.disabled = !connected || you === null || !legal.includes(pit);
    button.onclick = () => play(pit);
  });
  // Listed top to bottom, so the other player's last pit comes first.
  table.querySelectorAll(".pit.far").forEach((bowl, row) => {
    const pit = PITS - 1 - row;
    const cell = (1 - me) * SIDE + pit;
    const count = view.pits[cell];
    fill(bowl, cell, count, view.last);
    bowl.setAttribute("aria-label", `${whose(1 - me)} pit ${pit + 1}: ${seedWord(count)}`);
  });
}

export const help = `
<h3>Goal</h3>
<p>Finish with more seeds in your store than the other player. There are 48 seeds, 4 in each pit to begin with.</p>
<h3>The board</h3>
<p>Your six pits are on the left and your store is the long bowl at the bottom. The other player has the pits on the right and the store at the top. The number on each bowl counts its seeds.</p>
<h3>Playing</h3>
<ul>
  <li>On your turn, tap one of your pits. Its seeds are picked up and dropped one at a time into the bowls that follow: down your side, into your store, then up the other side and round again.</li>
  <li>You drop seeds into your own store, but skip the other player's store.</li>
  <li><b>Go again:</b> if your last seed lands in your store, you take another turn.</li>
  <li><b>Capture:</b> if your last seed lands in an empty pit on your side, and the pit beside it on the other side has seeds, you put your seed and all of those in your store.</li>
  <li>The latest move is marked: a dashed outline on the pit it came from, and a solid one where the last seed landed.</li>
  <li>The first move swaps between players from one game to the next.</li>
</ul>
<h3>End and scoring</h3>
<p>The game ends as soon as either player's six pits are all empty. Any seeds left on the other side go to that side's owner. Whoever has more seeds in their store wins, and 24 each is a draw.</p>
<p>This is the Kalah rule set, with 4 seeds a pit.</p>
`;
