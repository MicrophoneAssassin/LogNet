import { loadJson, saveJson } from "../store.js";
import { button, el } from "../ui.js";

export const uses = [];

let page;
let loaded = false;

export function create(root) {
  page = el("div", { className: "ref" });
  root.append(page);
}

// ref.html is our own file, not something a player typed, so it may be HTML.
async function fetchPage() {
  loaded = true;
  page.textContent = "Loading…";
  try {
    const response = await fetch("ref.html");
    if (!response.ok) throw new Error(response.statusText);
    page.innerHTML = await response.text();
    rememberTicks();
  } catch {
    loaded = false;
    page.replaceChildren(el("p", {}, "Could not load the reference page."), button("Try again", fetchPage));
  }
}

// Ticked boxes are remembered on this phone by the text next to them.
function rememberTicks() {
  const ticked = new Set(loadJson("ticks") ?? []);
  for (const box of page.querySelectorAll('input[type="checkbox"]')) {
    const label = box.parentElement.textContent.trim();
    box.checked = ticked.has(label);
    box.onchange = () => {
      box.checked ? ticked.add(label) : ticked.delete(label);
      saveJson("ticks", [...ticked]);
    };
  }
  const reset = page.querySelector("#untick");
  if (!reset) return;
  reset.onclick = () => {
    ticked.clear();
    saveJson("ticks", []);
    for (const box of page.querySelectorAll('input[type="checkbox"]')) box.checked = false;
  };
}

export function render({ connected }) {
  if (!loaded && connected) fetchPage();
}
