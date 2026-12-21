// What this phone remembers. Night Mode and the theme are kept separately, see index.html.
//
// For the simulator: ?player=2 gives a second tab its own identity, since tabs
// on the same address share local storage.
const suffix = new URLSearchParams(location.search).get("player") ?? "";
const key = (name) => `lognet.${name}${suffix}`;

export const load = (name) => localStorage.getItem(key(name));
export const save = (name, value) => localStorage.setItem(key(name), value);
export const forget = (name) => localStorage.removeItem(key(name));

// Returns null if nothing readable is stored.
export function loadJson(name) {
  try {
    return JSON.parse(load(name));
  } catch {
    return null;
  }
}
export const saveJson = (name, value) => save(name, JSON.stringify(value));
