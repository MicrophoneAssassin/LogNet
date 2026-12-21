import { playersStylesheet, seatAround } from "../players.js";

export const file = "TICTAC.EXE";
export const seatLabels = ["X", "O"];

export function status({ view, you, seats }) {
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  if (view.winner !== null) return view.winner === you ? "You win!" : `${name(view.winner)} wins.`;
  if (view.turn === null) return "It's a draw.";
  return view.turn === you ? "Your turn." : `${name(view.turn)}'s turn.`;
}

// A shape drawn several times, each stroke narrower, for an edge and a highlight.
const strokes = (shape, ...layers) => layers.map(([className, width]) => `<g class="${className}" stroke-width="${width}">${shape}</g>`).join("");
const picture = (shapes, className = "") => `<svg class="${className}" viewBox="0 0 100 100" aria-hidden="true">${shapes}</svg>`;
const STICKS = ["M18 14L83 86M66 67l5-15", "M84 16L16 84M37 63l-14-4"].map((d) => strokes(`<path d="${d}"/>`, ["edge", 15], ["stick", 10], ["bark", 2])).join("");
// The dashes have no length, so their round ends make a ring of pebbles.
const PEBBLES = strokes('<circle cx="50" cy="50" r="35" pathLength="11" stroke-dasharray="0 1"/>', ["edge", 21], ["stone", 16], ["shine", 5]);
const PICTURES = [STICKS, PEBBLES].map((shapes) => picture(shapes));
// The four lines, a bit crooked, as if drawn with a stick.
const LINES = strokes('<path d="M34 4C32 30 35 62 33 96M66 5c2 28-1 60 1 91M4 33c30 2 60-1 92 1M5 67c28-2 62 1 91-1"/>', ["groove", 3], ["scratch", 1.4]);

const markOf = (seat) => {
  const holder = document.createElement("i");
  holder.innerHTML = PICTURES[seat];
  return holder.firstChild;
};

function buildBoard(root, title) {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("tictactoe.css", import.meta.url);
  const board = document.createElement("div");
  board.className = "ttt";
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", `${title} board`);
  const squares = document.createElement("div");
  squares.className = "squares";
  for (let i = 0; i < 9; i++) {
    const cell = document.createElement("button");
    cell.type = "button";
    squares.append(cell);
  }
  squares.insertAdjacentHTML("beforeend", picture(LINES, "scratches"));
  const logs = document.createElement("div");
  logs.className = "logs";
  logs.append(squares);
  board.append(logs);
  root.replaceChildren(playersStylesheet(), link, board);
}

export function render(root, room, connected, play) {
  const { view, legal, title } = room;
  if (!view) return root.replaceChildren();
  if (!root.querySelector(".ttt")) buildBoard(root, title);
  seatAround(root.querySelector(".ttt"), room, seatLabels, markOf);

  root.querySelectorAll(".ttt button").forEach((cell, i) => {
    const mark = seatLabels[view.cells[i]] ?? "";
    const place = `Row ${Math.floor(i / 3) + 1}, column ${(i % 3) + 1}`;
    if (cell.dataset.mark !== mark) cell.innerHTML = PICTURES[view.cells[i]] ?? "";
    cell.dataset.mark = mark;
    cell.setAttribute("aria-label", `${place}: ${mark || "empty"}`);
    cell.classList.toggle("won", view.line?.includes(i) ?? false);
    cell.disabled = !connected || !legal.includes(i);
    cell.onclick = () => play(i);
  });
}

export const help = `
<h3>Goal</h3>
<p>Get three of your marks in a row: across, down or corner to corner.</p>
<h3>Playing</h3>
<ul>
  <li>X (crossed sticks) and O (a ring of pebbles) take turns. Tap an empty square to put your mark there.</li>
  <li>The first move swaps between players from one game to the next.</li>
</ul>
<h3>End</h3>
<p>The first to make a row of three wins, and the row lights up. If every square fills with no row, it's a draw.</p>
`;
