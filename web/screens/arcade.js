import { el, panel } from "../ui.js";
import { games } from "../games/catalog.js";

export const uses = ["hub"];

let people, list, netplay;

// Menu names from RetroArch; they can differ a little between versions.
const STEPS = {
  "Both devices": [
    "Join the LogNet Wi-Fi.",
    "Use the same core, the same core version and the same ROM file. FCEUmm for NES and Snes9x for SNES are good picks.",
  ],
  "Host (player 1)": [
    "Find your address: Main Menu > Information > Network Information.",
    "Netplay > Network settings: turn off Publicly Announce Netplay and Use Relay Server. Both need internet.",
    "Netplay > Host > Start Netplay Host, then load the game.",
  ],
  "Guest (player 2)": [
    "Load the same game.",
    "Netplay > Connect to Netplay Host, and enter the host's address. If it asks for a port, it is 55435.",
  ],
};

export function create(root) {
  people = el("p");
  list = el("div");
  netplay = el("ul", { className: "plain" });
  root.append(
    panel("GAMES", list),
    panel("WHO'S HERE", people),
    el(
      "details",
      { className: "window" },
      el("summary", {}, "RETROARCH NETPLAY"),
      el("p", {}, "Play NES and SNES together on two handhelds. LogNet only provides the Wi-Fi."),
      ...Object.entries(STEPS).flatMap(([who, steps]) => [
        el("h3", {}, who),
        el("ol", {}, ...steps.map((step) => el("li", {}, step))),
      ]),
      el("h3", {}, "Host address"),
      el("p", {}, `Use the hosting handheld's own address, not LogNet's (${location.hostname}). These devices have LogNet open:`),
      netplay,
      el("h3", {}, "Good to know"),
      el(
        "ul",
        {},
        el("li", {}, "Netplay shares one console with two controllers. It is not a link cable."),
        el("li", {}, "Game Boy and Game Boy Color: TGB Dual or SameBoy can link two copies of the same game."),
        el("li", {}, "Game Boy Advance: gpSP emulates the wireless adapter, for games that supported it."),
      ),
    ),
  );
}

function summary({ state, seats, you, yourTurn, canStart }) {
  if (yourTurn) return "Your turn!";
  const names = seats.filter(Boolean).map((seat) => seat.name);
  if (state === "playing") return you === null ? names.join(" vs ") : `Waiting for the other player${names.length > 2 ? "s" : ""}.`;
  if (state === "over") return `${names.join(" vs ")}: finished.`;
  if (!names.length) return "Nobody is playing.";
  if (canStart) return `${names.join(" vs ")}: ready to start.`;
  return you === null ? `Waiting for a player: ${names.join(", ")}.` : "Waiting for another player.";
}

export function render({ hub }) {
  if (!hub) return;
  list.replaceChildren(
    ...hub.games
      .filter((game) => games[game.id])
      .map((game) =>
        el(
          "a",
          { className: "button game-card", href: `#game/${game.id}` },
          el("strong", {}, game.title),
          el("span", { className: game.yourTurn ? "accent" : "" }, summary(game)),
        ),
      ),
  );
  people.textContent = hub.people.map((p) => (p.you ? `${p.name} (you)` : p.name)).join(", ");
  netplay.replaceChildren(
    ...hub.people.map((p) =>
      el("li", { className: "row" }, el("span", {}, p.name), el("span", { className: "mono" }, p.address)),
    ),
    el("li", { className: "row" }, el("span", {}, "Connected"), el("span", { className: "mono" }, String(hub.people.length))),
  );
}
