// A strip for each player, for games that seat them around the table. The game's
// own CSS sets the colors: --bg, --text and --accent.

import { el } from "../ui.js";

export const playersStylesheet = () => el("link", { rel: "stylesheet", href: new URL("players.css", import.meta.url).href });

// `mark` is an element showing their piece, `up` whether it's their move, `tags`
// short words in boxes, `extra` more elements, and `score` a number.
export function playerStrip(name, { mark, up = false, tags = [], extra = [], score } = {}) {
  const strip = el("div", { className: `strip${up ? " up" : ""}` }, ...(mark ? [mark] : []), el("span", { className: "name" }, name));
  strip.append(...tags.map((tag) => el("span", { className: "tag" }, tag)), ...extra);
  if (score !== undefined) {
    const total = el("span", { className: "total" }, String(score));
    total.setAttribute("role", "img");
    total.setAttribute("aria-label", `score ${score}`);
    strip.append(total);
  }
  return strip;
}

// For two-player boards: the other player above, and this one below.
export function seatAround(board, { you, seats, view }, fallback, mark) {
  board.querySelectorAll(".strip").forEach((strip) => strip.remove());
  const below = you ?? 1;
  const strip = (seat) => {
    const tags = view.winner === seat ? ["WINNER"] : [];
    return playerStrip(seats[seat]?.name ?? fallback[seat], { mark: mark(seat), up: view.turn === seat, tags });
  };
  board.prepend(strip(1 - below));
  board.append(strip(below));
}
