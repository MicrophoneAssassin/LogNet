// Draws playing cards. Suits are shapes rather than characters, so they look
// the same on every phone and can be told apart in Night Mode. The styles apply
// inside an element with the class "cards".

import { el } from "../ui.js";

const SUITS = {
  S: { name: "Spades", path: "M12 2C5 8 2 11 2 15a5 5 0 0 0 9 3l-2 4h6l-2-4a5 5 0 0 0 9-3c0-4-3-7-10-13z" },
  C: { name: "Clubs", path: "M12 2a5 5 0 0 0-4.6 7A5 5 0 1 0 11 17l-2 5h6l-2-5a5 5 0 1 0 3.6-8A5 5 0 0 0 12 2z" },
  D: { name: "Diamonds", path: "M12 1l8 11-8 11-8-11z" },
  H: { name: "Hearts", path: "M12 22C5 16 2 12 2 8a5 5 0 0 1 10-2 5 5 0 0 1 10 2c0 4-3 8-10 14z" },
};
const RANKS = { A: "Ace", J: "Jack", Q: "Queen", K: "King" };

export const rankOf = (code) => code.slice(0, -1);
export const suitOf = (code) => code.at(-1);

export const suitName = (suit) => SUITS[suit].name;
export const cardName = (code) => `${RANKS[rankOf(code)] ?? rankOf(code)} of ${suitName(suitOf(code))}`;

export const cardStylesheet = () => el("link", { rel: "stylesheet", href: new URL("cards.css", import.meta.url).href });

export function suitIcon(suit) {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("viewBox", "0 0 24 24");
  svg.setAttribute("class", "suit");
  svg.setAttribute("aria-hidden", "true");
  const path = document.createElementNS(svg.namespaceURI, "path");
  path.setAttribute("d", SUITS[suit].path);
  svg.append(path);
  return svg;
}

// A card inside a sentence: "K" and its suit.
export function inlineCard(code) {
  const card = el("b", { className: "inline-card" }, rankOf(code), suitIcon(suitOf(code)));
  card.setAttribute("role", "img");
  card.setAttribute("aria-label", cardName(code));
  return card;
}

// A button if `onclick` is given, otherwise a picture. `tag` is a word to print
// at the bottom, such as "trump".
export function drawCard(code, { tag = "", onclick } = {}) {
  const red = "DH".includes(suitOf(code));
  const card = el(
    onclick ? "button" : "div",
    { className: `card${red ? " red" : ""}` },
    el("span", { className: "rank" }, rankOf(code)),
    suitIcon(suitOf(code)),
    el("span", { className: "tag" }, tag && `[${tag.toUpperCase()}]`),
  );
  if (onclick) Object.assign(card, { type: "button", onclick });
  else card.setAttribute("role", "img");
  card.setAttribute("aria-label", cardName(code) + (tag && `, ${tag}`));
  card.dataset.card = code;
  return card;
}
