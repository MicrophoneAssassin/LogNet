// Ending a game for everyone, from its table or from Task Manager.

import { ask } from "../ui.js";

const QUESTIONS = {
  waiting: ["Clear the $ table for everyone?", "Clear table"],
  over: ["Clear the $ table for everyone? The final scores go too.", "Clear table"],
};
const IN_PROGRESS = ["End $ for everyone? The game is lost.", "End game"];

// `state` is the shell's own, so it stays up to date while the question is open.
export async function endGame(app, state, id) {
  const find = () => state.hub.games.find((game) => game.id === id);
  const players = () => find().seats.map((seat) => seat?.name ?? "").join("\n");
  const before = players();
  const { title, state: progress } = find();
  const [question, yes] = QUESTIONS[progress] ?? IN_PROGRESS;
  if (!(await ask(question.replace("$", title), yes))) return;
  // Bots may have moved meanwhile, but don't end a game between other people.
  if (players() === before) app.send({ t: "close", game: id, v: find().v });
}
