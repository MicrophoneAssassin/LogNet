import { diceStylesheet, makeDie, setDie } from "../dice.js";

export const file = "YACHT.EXE";
export const seatLabels = ["P1", "P2", "P3", "P4"];

const BOXES = [
  ["Ones"], ["Twos"], ["Threes"], ["Fours"], ["Fives"], ["Sixes"],
  ["Choice", "any dice"], ["Four of a Kind", "add all five"], ["Full House", "add all five"],
  ["Little Straight", "1 to 5, for 30"], ["Big Straight", "2 to 6, for 30"], ["Yacht", "all alike, for 50"],
];
const DICE = 5;

// The dice kept for the next roll. It starts from the server's choice each time
// the dice change, and a tap changes it here until the roll is sent.
let selected = 0;
let seenDice = "";
let shown = 0; // whose log is open
let seenTurn;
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

  const tabs = document.createElement("div");
  tabs.className = "yacht-tabs";
  for (let seat = 0; seat < players; seat++) {
    const tab = document.createElement("button");
    tab.type = "button";
    tab.append(document.createElement("span"), document.createElement("b"));
    tabs.append(tab);
  }

  // The two pages of the log: Ones to Sixes, then the rest.
  const log = document.createElement("div");
  log.className = "yacht-log";
  BOXES.forEach(([name, hint], box) => {
    const row = document.createElement("div");
    row.className = "box";
    const label = document.createElement("span");
    if (box < 6) {
      const die = makeDie();
      setDie(die, box + 1);
      label.append(die);
    }
    label.append(name);
    if (hint) {
      const small = document.createElement("small");
      small.textContent = hint;
      label.append(small);
    }
    row.append(label, document.createElement("span"));
    log.append(row);
  });

  const bonus = document.createElement("p");
  bonus.className = "yacht-bonus";

  board.append(tabs, dice, roll, log, bonus);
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
  // Someone else's turn shows how many they rolled, to match the dice they kept.
  const rolling = DICE - keepCount(shownKeep);
  roll.textContent = view.rolls === 3 ? "Roll dice" : `Roll ${rolling}`;
  roll.setAttribute("aria-label", view.rolls === 3 ? "Roll all five dice" : `Roll the ${rolling} dice not kept`);
  roll.disabled = !connected || !legal.some((move) => "roll" in move) || everything;
  roll.onclick = () => play({ roll: view.rolls === 3 ? 0 : selected });
  info.textContent = view.turn === null ? "" : `Rolls left: ${view.rolls}`;

  // A tap on a player shows their log. It goes back to this player's own when
  // it's their turn. Someone watching follows whoever is playing.
  if (view.turn !== seenTurn) {
    seenTurn = view.turn;
    if (you === null || view.turn === you) shown = view.turn ?? 0;
  }
  const nameOf = (seat) => (seat === you ? "You" : seats[seat]?.name ?? seatLabels[seat]);
  root.querySelectorAll(".yacht-tabs button").forEach((tab, seat) => {
    const up = view.turn === seat;
    tab.firstChild.textContent = nameOf(seat);
    tab.lastChild.textContent = view.totals[seat];
    tab.classList.toggle("up", up);
    tab.setAttribute("aria-pressed", seat === shown);
    tab.setAttribute("aria-label", `${nameOf(seat)}: ${view.totals[seat]} points${up ? ", playing now" : ""}. Show this log`);
    tab.onclick = () => {
      shown = seat;
      draw();
    };
  });

  root.querySelectorAll(".yacht-log .box").forEach((row, box) => {
    const value = view.sheets[shown][box];
    const cell = row.lastChild;
    if (shown === you && legal.some((move) => move.score === box)) {
      const points = view.potential[box];
      const button = cell.firstChild instanceof HTMLButtonElement ? cell.firstChild : document.createElement("button");
      if (!button.parentNode) cell.replaceChildren(button);
      button.type = "button";
      button.textContent = `+${points}`;
      button.classList.toggle("nothing", points === 0);
      button.setAttribute("aria-label", `Score ${points} in ${BOXES[box][0]}`);
      button.disabled = !connected;
      button.onclick = () => play({ score: box });
    } else {
      cell.textContent = value ?? "";
    }
  });

  const upper = view.upper[shown];
  const bonus = root.querySelector(".yacht-bonus");
  bonus.style.setProperty("--progress", Math.min(1, upper / 63));
  bonus.textContent = view.bonus[shown] ? `Ones to Sixes: ${upper}, bonus +${view.bonus[shown]}` : `Ones to Sixes: ${upper} of 63 for +35`;
}

export function render(root, room, connected, play) {
  if (!room.view) return root.replaceChildren();
  if (root.querySelector(".yacht")?.dataset.players !== String(room.view.players)) {
    build(root, room.title, room.view.players);
    shown = room.you < room.view.players ? room.you ?? 0 : 0;
    seenTurn = undefined;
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
  <li>The page shows one player's log at a time. Tap a name at the top to look at theirs.</li>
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
