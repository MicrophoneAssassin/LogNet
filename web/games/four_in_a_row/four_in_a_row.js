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

function buildBoard(root, title) {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("four_in_a_row.css", import.meta.url);
  const board = document.createElement("div");
  board.className = "c4";
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", `${title} board`);
  for (let column = 0; column < COLUMNS; column++) {
    const button = document.createElement("button");
    button.type = "button";
    for (let row = 0; row < ROWS; row++) button.append(document.createElement("span"));
    board.append(button);
  }
  root.replaceChildren(link, board);
}

export function render(root, { view, legal, title }, connected, play) {
  if (!view) return root.replaceChildren();
  if (!root.querySelector(".c4")) buildBoard(root, title);

  root.querySelectorAll(".c4 > button").forEach((button, column) => {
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
