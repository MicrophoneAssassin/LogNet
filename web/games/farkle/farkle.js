import { diceStylesheet, makeDie, setDie } from "../dice.js";

export const file = "FARKLE.EXE";
export const seatLabels = ["P1", "P2", "P3", "P4"];

const DICE = 6;

// The dice picked to set aside. It starts empty each time the dice change, and
// a tap changes it here until the move is sent.
let selected = 0;
let seenState = "";
let latest = null;

const bits = (mask) => [...Array(DICE).keys()].filter((i) => mask >> i & 1).length;
const worth = (view, mask) => view.takes.find(([m]) => m === mask)?.[1] ?? 0;

export function status({ view, you, seats, legal }) {
  const name = (seat) => (seat === you ? "You" : seats[seat]?.name ?? seatLabels[seat]);
  if (view.turn === null) {
    const winners = view.winners;
    const score = view.scores[winners[0]];
    if (winners.length > 1) return `A tie at ${score}: ${winners.map(name).join(" and ")}.`;
    return winners[0] === you ? `You win with ${score}!` : `${name(winners[0])} wins with ${score}.`;
  }
  const farkle = view.farkled === null ? "" : `${name(view.farkled)} farkled! `;
  if (view.turn !== you) return `${farkle}${name(view.turn)}'s turn.`;
  if (view.rolled) return "Tap the dice that score, then set them aside.";
  if (view.points === 0) return `${farkle}Your turn. Roll the dice.`;
  const hot = view.held === 0 ? "Hot dice! " : "";
  return legal.includes("bank") ? `${hot}Roll again, or bank ${view.points}.` : `${hot}Roll again. You need ${view.entry} to get on the board.`;
}

function build(root, title, players) {
  const board = document.createElement("div");
  board.className = "farkle";
  board.dataset.players = players;
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", title);

  const dice = document.createElement("div");
  dice.className = "farkle-dice";
  for (let i = 0; i < DICE; i++) {
    const button = document.createElement("button");
    button.type = "button";
    button.append(makeDie(), document.createElement("small"));
    dice.append(button);
  }

  const turn = document.createElement("p");
  turn.className = "farkle-turn";

  const actions = document.createElement("div");
  actions.className = "farkle-actions";
  for (const kind of ["roll", "take", "bank"]) {
    const button = document.createElement("button");
    button.type = "button";
    button.dataset.kind = kind;
    actions.append(button);
  }

  const scores = document.createElement("table");
  scores.className = "farkle-scores";
  const body = scores.createTBody();
  for (let seat = 0; seat < players; seat++) {
    const row = body.insertRow();
    const name = document.createElement("th");
    name.append(document.createElement("span"), document.createElement("i"));
    row.append(name);
    row.insertCell();
  }

  const note = document.createElement("p");
  note.className = "farkle-note";

  board.append(dice, turn, actions, scores, note);
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("farkle.css", import.meta.url);
  root.replaceChildren(diceStylesheet(), link, board);
}

function draw() {
  const { root, room, connected, play } = latest;
  const { view, legal, seats, you } = room;
  const mine = view.turn !== null && view.turn === you;
  const state = `${view.turn}/${view.dice.join("")}/${view.held}/${view.rolled}`;
  if (state !== seenState) {
    seenState = state;
    selected = 0;
  }
  const picking = mine && view.rolled;
  const worthNow = picking ? worth(view, selected) : 0;

  root.querySelectorAll(".farkle-dice button").forEach((button, i) => {
    const held = Boolean(view.held >> i & 1);
    const taken = picking && Boolean(selected >> i & 1);
    setDie(button.firstChild, view.dice[i]);
    button.lastChild.textContent = held ? "SET" : taken ? "TAKE" : "";
    button.classList.toggle("held", held);
    button.setAttribute("aria-pressed", taken);
    const label = view.dice[i] ? `Die ${i + 1}: ${view.dice[i]}` : `Die ${i + 1}: not rolled`;
    button.setAttribute("aria-label", label + (held ? ", set aside" : taken ? ", picked" : ""));
    button.disabled = !connected || !picking || held;
    button.onclick = () => {
      selected ^= 1 << i;
      draw();
    };
  });

  const turnLine = root.querySelector(".farkle-turn");
  const left = DICE - bits(view.held);
  turnLine.textContent =
    view.turn === null ? "" : view.points || view.rolled ? `Turn points: ${view.points}${picking && worthNow ? ` +${worthNow}` : ""}` : `Dice to roll: ${left}`;

  const [roll, take, bank] = root.querySelectorAll(".farkle-actions button");
  const canRoll = legal.includes("roll");
  const canBank = legal.includes("bank");
  roll.hidden = !canRoll;
  roll.textContent = `Roll ${left}`;
  roll.setAttribute("aria-label", `Roll the ${left} dice not set aside`);
  roll.disabled = !connected;
  roll.onclick = () => play("roll");
  bank.hidden = !canRoll;
  bank.textContent = `Bank ${view.points}`;
  bank.setAttribute("aria-label", `Bank ${view.points} points and end your turn`);
  bank.disabled = !connected || !canBank;
  bank.onclick = () => play("bank");
  take.hidden = !picking;
  take.textContent = worthNow ? `Set aside +${worthNow}` : "Set aside";
  take.setAttribute("aria-label", worthNow ? `Set aside the picked dice for ${worthNow} points` : "Set aside the picked dice: pick scoring dice first");
  take.disabled = !connected || worthNow === 0;
  take.onclick = () => play({ take: selected });

  const rows = root.querySelectorAll(".farkle-scores tr");
  for (let seat = 0; seat < view.players; seat++) {
    rows[seat].classList.toggle("on-turn", view.turn === seat);
    const [label, bar] = rows[seat].cells[0].children;
    bar.style.setProperty("--progress", Math.min(1, view.scores[seat] / view.target));
    label.textContent = seat === you ? "You" : seats[seat]?.name ?? seatLabels[seat];
    rows[seat].cells[1].textContent = view.scores[seat];
  }

  const name = (seat) => (seat === you ? "you" : seats[seat]?.name ?? seatLabels[seat]);
  const note = root.querySelector(".farkle-note");
  if (view.turn !== null && view.final !== null) note.textContent = `Last round: ${name(view.final)} reached ${view.target}. Everyone else gets one more turn.`;
  else if (view.turn !== null && view.farkled !== null) note.textContent = `${view.farkled === you ? "You" : name(view.farkled)} farkled and lost the turn's points.`;
  else if (mine && !view.rolled && !view.points && !view.scores[you]) note.textContent = `You need ${view.entry} in one turn to get on the board.`;
  else note.textContent = view.turn === null ? "" : `First to ${view.target} starts the last round.`;
}

export function render(root, room, connected, play) {
  if (!room.view) return root.replaceChildren();
  if (root.querySelector(".farkle")?.dataset.players !== String(room.view.players)) {
    build(root, room.title, room.view.players);
  }
  latest = { root, room, connected, play };
  draw();
}

export const help = `
<h3>Goal</h3>
<p>Be the player with the most points when the game ends. Push your luck: keep rolling for more points, but a roll with nothing that scores (a <b>Farkle</b>) loses everything you collected that turn.</p>
<h3>Playing</h3>
<ul>
  <li>You have six dice. On your turn, tap <b>Roll 6</b>.</li>
  <li>Tap the dice that score (they say TAKE), then tap <b>Set aside</b>. Every die you set aside has to score. You must set aside at least one die.</li>
  <li>Then either tap <b>Roll</b> to roll the dice you have left, or tap <b>Bank</b> to add this turn's points to your score and end your turn.</li>
  <li><b>Farkle:</b> if a roll has no scoring dice, you lose the turn's points and it's the next player's turn.</li>
  <li><b>Hot dice:</b> if all six dice are set aside, you get all six back. Roll them again or bank.</li>
  <li><b>Getting on the board:</b> your first bank needs 500 points or more from a single turn. After that you can bank any amount.</li>
</ul>
<h3>Scoring dice</h3>
<ul>
  <li>A single 1 is 100. A single 5 is 50.</li>
  <li>Three of a kind: three 1s are 1000. Three 2s are 200, three 3s are 300, and so on up to three 6s at 600.</li>
  <li>More of a kind doubles each time: four is double the three, five is four times it, six is eight times it. Six 1s score 8000.</li>
  <li>A straight (1, 2, 3, 4, 5, 6) is 1500.</li>
  <li>Three pairs (such as 2 2, 4 4, 5 5) is 1500. Four of a kind and a pair doesn't count.</li>
  <li>The straight and three pairs only count when all six dice are rolled together in one roll.</li>
</ul>
<h3>End of the game</h3>
<p>When a player banks and reaches 10000 or more, everyone else gets one last turn to beat them. Then the highest score wins. A tie is shared. The first player changes from one game to the next.</p>
`;
