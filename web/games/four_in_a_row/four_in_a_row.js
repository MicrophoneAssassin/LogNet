import { playersStylesheet, seatAround } from "../players.js";

export const file = "FOURROW.EXE";
// Solid and ring, so the two stay apart in Night Mode, which has one color.
export const seatLabels = ["●", "○"];

const COLUMNS = 7;
const ROWS = 6;
const NAMES = ["solid", "ring"];

export function status({ view, you, seats }) {
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  if (view.winner !== null) return view.winner === you ? "You win!" : `${name(view.winner)} wins.`;
  if (view.turn === null) return "It's a draw.";
  return view.turn === you ? "Your turn. Tap a column." : `${name(view.turn)}'s turn.`;
}

const markOf = (seat) => Object.assign(document.createElement("i"), { className: NAMES[seat] });

function buildBoard(root, title) {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("four_in_a_row.css", import.meta.url);
  const board = document.createElement("div");
  board.className = "c4";
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", `${title} board`);
  const frame = document.createElement("div");
  frame.className = "frame";
  for (let column = 0; column < COLUMNS; column++) {
    const button = document.createElement("button");
    button.type = "button";
    for (let row = 0; row < ROWS; row++) {
      const hole = document.createElement("span");
      hole.style.setProperty("--fall", row + 1); // how far a disc drops to get here
      button.append(hole);
    }
    frame.append(button);
  }
  board.append(frame);
  root.replaceChildren(playersStylesheet(), link, board);
}

export function render(root, room, connected, play) {
  const { view, legal, title } = room;
  if (!view) return root.replaceChildren();
  if (!root.querySelector(".c4")) buildBoard(root, title);
  seatAround(root.querySelector(".c4"), room, seatLabels, markOf);

  root.querySelectorAll(".c4 button").forEach((button, column) => {
    let filled = 0;
    button.querySelectorAll("span").forEach((disc, row) => {
      const cell = row * COLUMNS + column;
      const seat = view.cells[cell];
      disc.className = NAMES[seat] ?? "";
      disc.classList.toggle("last", view.last === cell);
      disc.classList.toggle("won", view.line?.includes(cell) ?? false);
      if (seat !== -1) filled++;
    });
    const top = NAMES[view.cells[(ROWS - filled) * COLUMNS + column]];
    const contents = filled ? `${filled} ${filled === 1 ? "disc" : "discs"}, ${top} on top` : "empty";
    button.setAttribute("aria-label", `Column ${column + 1}: ${contents}`);
    button.disabled = !connected || !legal.includes(column);
    button.onclick = () => play(column);
  });
}

export const help = `
<h3>Goal</h3>
<p>Get four of your discs in a line: across, up and down, or on a slant.</p>
<h3>Playing</h3>
<ul>
  <li>One player has solid red discs (●) and the other has yellow rings (○). Take turns.</li>
  <li>Tap a column to drop a disc in it. It falls to the lowest empty space.</li>
  <li>A full column can't take another disc.</li>
  <li>The latest disc has an outline, so you can see what was just played.</li>
  <li>The first move swaps between players from one game to the next.</li>
</ul>
<h3>End</h3>
<p>The first to make a line of four wins, and the line is marked. If the board fills with no line, it's a draw.</p>
`;
