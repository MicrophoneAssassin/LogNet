// The themes a phone can pick from. Their colors are in style.css, and
// index.html applies the saved one before the page is drawn.

export const themes = [
  { id: "campfire", name: "Campfire" },
  { id: "fleece", name: "Fleece Vest" },
  { id: "desktop", name: "Desktop 95" },
  { id: "cup", name: "Paper Cup" },
  { id: "pocket", name: "Pocket LCD" },
  { id: "ranger", name: "Ranger" },
];

export const currentTheme = () => document.body.dataset.theme;

// Matches the phone's own status bar to the header.
export function tintBrowser() {
  const color = getComputedStyle(document.body).getPropertyValue("--chrome").trim();
  document.querySelector('meta[name="theme-color"]').content = color;
}

export function setTheme(id) {
  localStorage.setItem("lognet.theme", id);
  document.body.dataset.theme = id;
  tintBrowser();
}

// A theme that has since been removed falls back to the default.
if (!themes.some(({ id }) => id === currentTheme())) document.body.dataset.theme = themes[0].id;
tintBrowser();
