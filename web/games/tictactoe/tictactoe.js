export const file = "TICTAC.EXE";
export const seatLabels = ["X", "O"];

export function status({ view, you, seats }) {
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  if (view.winner !== null) return view.winner === you ? "You win!" : `${name(view.winner)} wins.`;
  if (view.turn === null) return "It's a draw.";
  return view.turn === you ? "Your turn." : `${name(view.turn)}'s turn.`;
}

function buildBoard(root, title) {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("tictactoe.css", import.meta.url);
  const board = document.createElement("div");
  board.className = "ttt";
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", `${title} board`);
  for (let i = 0; i < 9; i++) {
    const cell = document.createElement("button");
    cell.type = "button";
    board.append(cell);
  }
  root.replaceChildren(link, board);
}

export function render(root, { view, legal, title }, connected, play) {
  if (!view) return root.replaceChildren();
  if (!root.querySelector(".ttt")) buildBoard(root, title);

  root.querySelectorAll(".ttt button").forEach((cell, i) => {
    const mark = seatLabels[view.cells[i]] ?? "";
    const place = `Row ${Math.floor(i / 3) + 1}, column ${(i % 3) + 1}`;
    cell.textContent = mark;
    cell.setAttribute("aria-label", `${place}: ${mark || "empty"}`);
    cell.classList.toggle("won", view.line?.includes(i) ?? false);
    cell.disabled = !connected || !legal.includes(i);
    cell.onclick = () => play(i);
  });
}
