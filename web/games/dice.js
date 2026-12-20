// Dice for any game: build one with makeDie(), then call setDie() to show a
// value. 0 is a blank face, for dice that haven't been rolled yet. A game links
// diceStylesheet() once, next to its own.

// Which of the nine spots (three rows of three) hold a pip for each value.
const PIPS = [
  [],
  [4],
  [0, 8],
  [0, 4, 8],
  [0, 2, 6, 8],
  [0, 2, 4, 6, 8],
  [0, 2, 3, 5, 6, 8],
];

export function diceStylesheet() {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("dice.css", import.meta.url);
  return link;
}

export function makeDie() {
  const die = document.createElement("span");
  die.className = "die";
  for (let i = 0; i < 9; i++) die.append(document.createElement("i"));
  return die;
}

export function setDie(die, value) {
  die.dataset.value = value;
  die.classList.toggle("blank", value === 0);
  die.querySelectorAll("i").forEach((pip, i) => pip.classList.toggle("on", PIPS[value]?.includes(i) ?? false));
}
