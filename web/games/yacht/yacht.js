import { diceStylesheet, makeDie, setDie } from "../dice.js";

export const file = "YACHT.EXE";
export const seatLabels = ["P1", "P2", "P3", "P4"];

const BOXES = [
  "Ones", "Twos", "Threes", "Fours", "Fives", "Sixes",
  "Choice", "Four of a Kind", "Full House", "Little Straight", "Big Straight", "Yacht",
];
const DICE = 5;

// The dice kept for the next roll. It starts from the server's choice each time
// the dice change, and a tap changes it here until the roll is sent.
let selected = 0;
let seenDice = "";
let latest = null;

export function status({ view, you, seats }) {
  const name = (seat) => seats[seat]?.name ?? seatLabels[seat];
  if (view.turn === null) {
    const winners = view.winners;
    const score = view.totals[winners[0]];
    if (winners.length > 1) return `A tie at ${score}: ${winners.map(name).join(" and ")}.`;
    return winners[0] === you ? `You win with ${score}!` : `${name(winners[0])} wins with ${score}.`;
  }
  if (view.turn !== you) return `${name(view.turn)}'s turn.`;
  return view.rolls === 3 ? "Your turn. Roll the dice." : view.rolls ? "Keep some dice and roll again, or tap a box." : "Tap a box to score.";
}

function build(root, title, players) {
  const board = document.createElement("div");
  board.className = "yacht";
  board.dataset.players = players;
  board.setAttribute("role", "group");
  board.setAttribute("aria-label", title);

  const dice = document.createElement("div");
  dice.className = "yacht-dice";
  for (let i = 0; i < DICE; i++) {
    const button = document.createElement("button");
    button.type = "button";
    button.append(makeDie(), document.createElement("small"));
    dice.append(button);
  }

  const roll = document.createElement("div");
  roll.className = "yacht-roll";
  roll.append(document.createElement("button"), document.createElement("span"));
  roll.firstChild.type = "button";

  const sheet = document.createElement("table");
  sheet.className = "yacht-sheet";
  const head = sheet.createTHead().insertRow();
  head.append(document.createElement("th"));
  for (let seat = 0; seat < players; seat++) head.append(document.createElement("th"));
  const body = sheet.createTBody();
  const row = (label, className) => {
    const tr = body.insertRow();
    if (className) tr.className = className;
    tr.append(document.createElement("th"));
    tr.firstChild.textContent = label;
    for (let seat = 0; seat < players; seat++) tr.insertCell();
    return tr;
  };
  BOXES.forEach((label) => row(label));
  row("Upper", "sub");
  row("Bonus 63+", "sub");
  const foot = sheet.createTFoot().insertRow();
  foot.append(document.createElement("th"));
  foot.firstChild.textContent = "Total";
  for (let seat = 0; seat < players; seat++) foot.insertCell();

  board.append(dice, roll, sheet);
  root.replaceChildren(diceStylesheet(), stylesheet(), board);
}

function stylesheet() {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL("yacht.css", import.meta.url);
  return link;
}

const keepCount = (mask) => [...Array(DICE).keys()].filter((i) => mask >> i & 1).length;

function draw() {
  const { root, room, connected, play } = latest;
  const { view, legal, seats, you } = room;
  const dice = view.dice.join("");
  const canRoll = legal.some((move) => "roll" in move) && view.rolls < 3;
  if (dice !== seenDice) {
    seenDice = dice;
    selected = view.turn === you ? view.kept : selected;
  }
  const shownKeep = view.turn === you ? selected : view.kept;

  root.querySelectorAll(".yacht-dice button").forEach((button, i) => {
    const kept = Boolean(shownKeep >> i & 1) && view.rolls < 3;
    setDie(button.firstChild, view.dice[i]);
    button.lastChild.textContent = kept ? "KEEP" : "";
    button.setAttribute("aria-pressed", kept);
    button.setAttribute("aria-label", view.dice[i] ? `Die ${i + 1}: ${view.dice[i]}${kept ? ", kept" : ""}` : `Die ${i + 1}: not rolled`);
    button.disabled = !connected || !canRoll;
    button.onclick = () => {
      selected ^= 1 << i;
      draw();
    };
  });

  const [roll, info] = root.querySelector(".yacht-roll").children;
  const everything = selected === (1 << DICE) - 1;
  roll.textContent = view.rolls === 3 ? "Roll dice" : `Roll ${DICE - keepCount(selected)}`;
  roll.setAttribute("aria-label", view.rolls === 3 ? "Roll all five dice" : `Roll the ${DICE - keepCount(selected)} dice not kept`);
  roll.disabled = !connected || !legal.some((move) => "roll" in move) || everything;
  roll.onclick = () => play({ roll: view.rolls === 3 ? 0 : selected });
  info.textContent = view.turn === null ? "" : `Rolls left: ${view.rolls}`;

  const heads = root.querySelectorAll(".yacht-sheet thead th");
  const rows = root.querySelectorAll(".yacht-sheet tbody tr");
  const foot = root.querySelectorAll(".yacht-sheet tfoot td");
  for (let seat = 0; seat < view.players; seat++) {
    heads[seat + 1].textContent = seat === you ? "You" : seats[seat]?.name ?? seatLabels[seat];
    heads[seat + 1].classList.toggle("on-turn", view.turn === seat);
    BOXES.forEach((name, box) => {
      const cell = rows[box].cells[seat + 1];
      const value = view.sheets[seat][box];
      const pick = seat === you && legal.some((move) => move.score === box);
      if (pick) {
        const points = view.potential[box];
        const button = cell.firstChild instanceof HTMLButtonElement ? cell.firstChild : cell.appendChild(document.createElement("button"));
        button.type = "button";
        button.textContent = `+${points}`;
        button.setAttribute("aria-label", `Score ${points} in ${name}`);
        button.disabled = !connected;
        button.onclick = () => play({ score: box });
      } else {
        cell.textContent = value ?? "";
      }
    });
    rows[BOXES.length].cells[seat + 1].textContent = view.upper[seat];
    rows[BOXES.length + 1].cells[seat + 1].textContent = view.bonus[seat] ? `+${view.bonus[seat]}` : "";
    foot[seat].textContent = view.totals[seat];
  }
}

export function render(root, room, connected, play) {
  if (!room.view) return root.replaceChildren();
  if (root.querySelector(".yacht")?.dataset.players !== String(room.view.players)) {
    build(root, room.title, room.view.players);
  }
  latest = { root, room, connected, play };
  draw();
}

export const help = `
<h3>Goal</h3>
<p>Score the most points by rolling five dice and filling in the twelve boxes on your score sheet.</p>
<h3>Playing</h3>
<ul>
  <li>On your turn, tap <b>Roll dice</b> to roll all five.</li>
  <li>You may roll up to three times. After each roll, tap the dice you want to keep (they say KEEP), then tap <b>Roll</b> to roll the others again. Tap a kept die again to roll it too.</li>
  <li>When you're happy, or after the third roll, tap a box on your sheet. The dice score in that box, and the turn ends. You must fill one box every turn, even with a bad roll, and a box can only be used once.</li>
  <li>You can score in a box at any point after your first roll, with 0 points if the dice don't fit it.</li>
  <li>The game lasts twelve turns each. The first player changes from one game to the next.</li>
</ul>
<h3>The boxes</h3>
<ul>
  <li><b>Ones to Sixes:</b> add up only the dice showing that number.</li>
  <li><b>Choice:</b> any dice. Add up all five.</li>
  <li><b>Four of a Kind:</b> at least four dice the same. Add up all five. Otherwise 0.</li>
  <li><b>Full House:</b> three dice the same and two of another number. Add up all five. Five alike is not a full house.</li>
  <li><b>Little Straight:</b> 1, 2, 3, 4, 5. Scores 30.</li>
  <li><b>Big Straight:</b> 2, 3, 4, 5, 6. Scores 30.</li>
  <li><b>Yacht:</b> all five dice the same. Scores 50.</li>
</ul>
<h3>Scoring</h3>
<p>Your total is every box added together. If Ones to Sixes add up to 63 or more (that's three of each number), you get a 35 point bonus. Once everyone has filled all twelve boxes, the highest total wins. A tie is shared.</p>
`;
