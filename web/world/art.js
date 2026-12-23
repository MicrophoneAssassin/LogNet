// Bobtown's pictures, all SVG. Shapes are colored by class, such as c-wood, and
// town.css says what each looks like by day, at night and in Night Mode.

import { el } from "../ui.js";

const svg = (box, inside, more = "") => `<svg viewBox="${box}" aria-hidden="true" ${more}>${inside}</svg>`;

export function picture(className, box, inside) {
  const span = el("span", { className });
  span.innerHTML = svg(box, inside);
  return span;
}

// --- Fish ------------------------------------------------------------------------

// Body length and height, tail, back fin, back color, belly color and markings.
const FISH = [
  [54, 36, 0, 1, "#3f7487", "#f0a04b", "bars gill"],
  [60, 25, 0, 2, "#a88a1f", "#f7e6a8", "bars", "#d9622b"],
  [58, 34, 0, 1, "#6f8579", "#eef2e6", "spots"],
  [60, 23, 1, 0, "#5f4c2c", "#e8d593", "whiskers"],
  [70, 34, 0, 3, "#a86f25", "#f0d592", "scales"],
  [68, 26, 0, 2, "#76702f", "#ebe3b4", "bars"],
  [72, 30, 0, 2, "#4c7c3c", "#eef0cf", "stripe"],
  [70, 22, 0, 1, "#55826f", "#eef0ea", "pink spots"],
  [74, 21, 0, 2, "#93801f", "#f6f3dc", "bars"],
  [80, 24, 1, 1, "#4d5c67", "#dfe3df", "whiskers"],
  [86, 17, 0, 0, "#47702f", "#eaeec2", "spots"],
  [90, 16, 2, 4, "#66635b", "#d8d3c2", "scutes whiskers"],
];
const FINS = ["M58 1q8-10 16-1", "M34 2q12-17 28-1", "M31 2l5-13 5 7 6-7 5 7 7 5", "M28 2q12-15 38-1", "M18 3l5-7 6 6 6-6 6 6 6-5 6 6"];

// A point on the body's outline: `along` runs from 0 at the nose to 1 at the tail.
function edge(left, length, height, along) {
  const back = 1 - along;
  const middle = 3 * along * back;
  return [left + length * (middle * (0.12 * back + 0.62 * along) + along ** 3), height * 0.63 * middle + 3 * along ** 3];
}

function markings(kinds, left, length, height) {
  const at = (along) => edge(left, length, height, along);
  const draw = {
    bars: () => [0.42, 0.54, 0.66, 0.78].map((u) => { const [x, y] = at(u); return `<path class="mark" d="M${x} ${25 - y * 0.92}q-2 ${y * 0.7} 0 ${y * 1.2}"/>`; }).join(""),
    spots: () => [0.4, 0.5, 0.58, 0.67, 0.75, 0.84].map((u, i) => { const [x, y] = at(u); return `<circle class="dot" cx="${x}" cy="${25 - y * (i % 2 ? 0.2 : 0.6)}" r="1.5"/>`; }).join(""),
    scales: () => [0.45, 0.57, 0.69, 0.8].map((u, i) => { const [x, y] = at(u); return `<path class="scale" d="M${x} ${25 - y * 0.6}q4 ${y * 0.3} 0 ${y * 0.6}q4 ${y * 0.3} 0 ${y * 0.5}"/>`; }).join(""),
    stripe: () => `<path class="mark" d="M${left + length * 0.24} 25l4-2 5 3 5-3 6 3 6-3 6 2 9-1"/>`,
    pink: () => `<path class="pink" d="M${left + length * 0.22} 24H${left + length * 0.93}"/>`,
    gill: () => `<circle class="dot" cx="${left + length * 0.32}" cy="21" r="3"/>`,
    whiskers: () => `<path class="whisker" d="M${left + 3} 27q-1 8-7 9M${left + 7} 28q1 7-3 11"/>`,
    scutes: () => [0.35, 0.47, 0.58, 0.68, 0.78].map((u) => `<path class="scale" d="M${at(u)[0]} 25l3-3 3 3-3 3z"/>`).join(""),
  };
  return kinds.split(" ").map((kind) => draw[kind]()).join("");
}

// Facing left, in a box of 100 by 50.
export function fishDrawing(index) {
  const [length, height, tail, fin, back, belly, kinds, fins = back] = FISH[index];
  const left = 46 - length / 2;
  const right = left + length;
  const [l, r, h] = [left, right, height * 0.63];
  const over = `C${l + length * 0.12} ${25 - h} ${l + length * 0.62} ${25 - h} ${r} 22`;
  const under = `C${l + length * 0.62} ${25 + h} ${l + length * 0.12} ${25 + h} ${l} 25Z`;
  const tails = [`M${r - 3} 25l15-12q-5 12 0 24z`, `M${r - 3} 24q9-9 14-6 4 7 0 14-5 3-14-6z`, `M${r - 3} 25l18-15-9 15 5 8z`];
  const eye = l + length * 0.15;
  return `<g class="art" style="--a:${back};--b:${belly};--f:${fins}">
    <path class="fin" transform="translate(${46 - 50} ${25 - height * 0.42})" d="${FINS[fin]}z"/><path class="fin" d="${tails[tail]}M${l + length * 0.55} ${24 + height * 0.36}l9 6 1-8z"/>
    <path class="back" d="M${l} 25${over}V28${under}"/><path class="belly" d="M${l} 25Q${l + length * 0.4} ${26 + height * 0.16} ${r} 26V28${under}"/>
    ${markings(kinds, left, length, height)}
    <path class="gill" d="M${l + length * 0.27} ${25 - height * 0.2}q4 ${height * 0.2} 0 ${height * 0.42}"/><path class="fin" d="M${l + length * 0.32} 27l9 1-6 5z"/>
    <circle class="white" cx="${eye}" cy="${25 - height * 0.1}" r="3"/><circle class="eye" cx="${eye - 0.4}" cy="${25 - height * 0.1}" r="1.7"/></g>`;
}

export const fishPicture = (index, className = "") => picture(`fish ${className}`, "0 0 100 50", fishDrawing(index));

// --- The sky over every page ---------------------------------------------------------

export const SKY = svg("0 0 360 144", `
  <g class="bob-stars"><path d="M24 22h2v2h-2zM70 64h2v2h-2zM118 70h2v2h-2zM150 58h1v1h-1zM196 74h2v2h-2zM238 60h2v2h-2zM284 70h2v2h-2zM334 62h2v2h-2zM12 74h1v1h-1zM310 80h1v1h-1z"/></g>
  <g class="bob-orb"><g class="bob-sun"><circle r="21" opacity=".25"/><circle r="14"/></g><g class="bob-moon"><circle r="19" opacity=".14"/><path d="M4-13a13 13 0 1 0 8 19A11 11 0 0 1 4-13z"/></g></g>
  <g class="bob-clouds"><path d="M20 84h74a11 11 0 0 0-8-19 18 18 0 0 0-33-5 14 14 0 0 0-22 7 9 9 0 0 0-11 17z"/><path d="M226 76h64a9 9 0 0 0-6-15 16 16 0 0 0-30-4 12 12 0 0 0-19 5 8 8 0 0 0-9 14z"/><path d="M134 90h50a8 8 0 0 0-5-14 13 13 0 0 0-24-3 9 9 0 0 0-15 4 7 7 0 0 0-6 13z"/></g>
  <path class="c-far" d="M0 104L30 84 52 98 92 66 128 98 168 78 206 102 250 70 292 100 324 82 360 102V132H0Z"/>
  <path class="c-snow" d="M92 66l-11 9 7-1 4 4 5-4 7 2zM250 70l-10 8 6-1 4 4 5-4 7 2z"/>
  <path class="c-hill" d="M0 112Q40 98 88 112T190 110 290 112 360 104V134H0Z"/>
  <path class="c-pine" d="M0 130l8-24 8 24zM12 132l9-31 9 31zM100 130l6-18 6 18zM110 130l8-25 8 25zM214 130l6-17 6 17zM292 131l8-26 8 26zM304 132l10-34 10 34zM322 131l8-24 8 24zM338 133l10-32 10 32z"/>
  <path class="bob-smoke" d="M69 98q-5-6 0-11t1-11"/>
  <path class="c-shadow" d="M65 98h7v10h-7z"/><path class="c-red" d="M36 114l20-15 20 15z"/><path class="c-wood" d="M40 114h32v18H40z"/><path class="c-lit" d="M45 118h8v7h-8zM59 118h8v14h-8z"/>
  <path class="c-lake" d="M0 130H360V145H0Z"/><path class="bob-glint" d="M110 135h30M176 139h44M250 134h26M60 140h24M300 139h34"/>
  <path class="bob-rain" d="M20 60l-7 20M56 66l-7 20M94 60l-7 20M132 68l-7 20M168 60l-7 20M206 66l-7 20M244 60l-7 20M282 68l-7 20M320 60l-7 20M352 66l-7 20M38 96l-7 20M112 98l-7 20M186 96l-7 20M262 98l-7 20M338 96l-7 20"/>
  <path class="bob-wind" d="M10 74h100q14 0 12-10t-13-5M150 90h120q14 0 12-10t-13-5M280 66h50"/>
  <path class="bob-fog" d="M-20 96H200M90 108H380M-10 122H280M150 84H370"/>`, 'preserveAspectRatio="xMidYMax slice"');

// --- The camp: four plots around the fire ----------------------------------------------

// What materials from the woods add to each building.
const TRIMS = [
  `<path class="c-lit" d="M-32-28l9 1-5 7zM-20-27l9 1-5 7zM-8-25l9 1-5 7zM4-24l9 1-5 7zM16-22l9 1-5 7z"/><path class="camp-antler" d="M0-32v-6M0-36q-8 0-9-9M0-36q8 0 9-9M-6-39l-6-1M6-39l6-1"/>`,
  `<path class="camp-edging" d="M-33-25L0-47 33-25"/><path class="c-snow" d="M2-39a6 6 0 1 0 3 9 7 7 0 0 1-3-9z"/><path class="c-dark" d="M-3 -20h6v2h-6zM-3 -11h6v2h-6z"/><path class="c-lit" d="M-2.5 -18h5v7h-5z"/>`,
  `<path class="camp-edging" d="M-27-31L0-45 27-31"/><path class="camp-antler" d="M0-34v7M0-29q-6 0-7-6M0-29q6 0 7-6"/><path class="c-dark" d="M-20 -26h6v2h-6zM-20 -17h6v2h-6z"/><path class="c-lit" d="M-19.5 -24h5v7h-5z"/><path class="c-dark" d="M14 -26h6v2h-6zM14 -17h6v2h-6z"/><path class="c-lit" d="M14.5 -24h5v7h-5z"/>`,
  `<path class="camp-edging" d="M-33-25L0-47 33-25"/><path class="c-lit" d="M0-41l2 4.5 5 .5-4 3 1 5-4-2.5-4 2.5 1-5-4-3 5-.5z"/><path class="c-dark" d="M21 -24h6v2h-6zM21 -15h6v2h-6z"/><path class="c-lit" d="M21.5 -22h5v7h-5z"/>`,
];
// A building's plot, its frame while going up, and itself, with its feet at x, y.
const building = (index, x, y, inside) => `<g data-b="${index}" transform="translate(${x} ${y})">
  <path class="camp-plot" d="M-30 0V-22H30V0Z"/><path class="camp-frame" d="M-26 0V-30M26 0V-30M-30-30H30M-30-30L0-48 30-30"/><g class="camp-built">${inside}<g class="camp-trim">${TRIMS[index]}</g></g></g>`;
// What arcade tokens buy, in the order of core/world/prizes.cpp.
const PRIZES = [
  `<path class="c-wood" d="M118 58h3v46h-3z"/><path class="c-red" d="M121 59q9-4 16 0t10 0v14q-3 3-10 0t-16 0z"/><circle class="c-lit" cx="119.5" cy="57" r="2.5"/>`,
  `<path class="c-denim" d="M107 162q-1-12 6-12t6 12z"/><path class="c-snow" d="M108 146h10q0 9-5 11-5-2-5-11z"/><circle class="c-skin" cx="113" cy="145" r="3.5"/><path class="c-red" d="M107 144l7-15 5 15z"/>`,
  `<path class="camp-leg" d="M252 148v14M256 148v14"/><path class="c-red" d="M246 142q8-8 17 0 2 7-8 7-9 0-9-7z"/><path class="camp-neck" d="M248 143q-6-6-2-11t-3-7"/><path class="c-dark" d="M241 122l-5 4 5 1z"/>`,
  `<path class="c-seam" d="M62 34q58 34 118 8 62 26 120-8"/><g class="camp-bulbs c-lit">${[[82, 45], [104, 52], [128, 54], [152, 51], [208, 51], [232, 54], [256, 52], [278, 45]].map(([x, y]) => `<circle cx="${x}" cy="${y}" r="3.5"/>`).join("")}</g>`,
  `<path class="c-wood" d="M220 76h4v32h-4zM266 76h4v32h-4z"/><path class="c-straw" d="M223 82q22 26 44 0-4 22-22 22t-22-22z"/><path class="c-seam" d="M231 90l4 11M245 94v10M259 90l-4 11"/>`,
  `<path class="c-red" d="M206 158q34 9 72-4-4 12-16 12h-44q-10 0-12-8z"/><path class="c-plank" d="M206 157q34 9 72-4l1 3q-38 13-73 4z"/>`,
  `<path class="c-wood" d="M84 128q-3-20 9-20t9 20z"/><circle class="c-wood" cx="93" cy="104" r="7"/><circle class="c-wood" cx="87.5" cy="98.5" r="2.8"/><circle class="c-wood" cx="98.5" cy="98.5" r="2.8"/><path class="c-plank" d="M89 127q-2-13 4-13t4 13zM90 105h6v4h-6z"/><path class="c-dark" d="M90 101h2v2h-2zM95 101h2v2h-2zM92 105h2.5v2H92z"/>`,
  `<path class="c-wood" d="M136 142h3v24h-3zM159 142h3v24h-3z"/><path class="c-dark" d="M126 142h46v17h-46z"/><path class="camp-neon" d="M126 142h46v17h-46z"/><text class="c-lit" x="149" y="154" text-anchor="middle" font-size="9.5" font-weight="bold">ARCADE</text>`,
].map((inside, i) => `<g class="camp-prize" data-p="${i}">${inside}</g>`);
const HUT = `<path class="c-wood" d="M-28-28h56V0h-56z"/><path class="c-red" d="M-34-26L0-48 34-26z"/>`;

export const CAMP = svg("0 0 360 170", `
  <path class="c-far" d="M0 46L50 18 100 40 170 10 230 40 300 16 360 40V80H0Z"/>
  <path class="c-pine" d="M0 74l14-44 14 44zM22 76l18-58 18 58zM60 72l12-38 12 38zM140 70l12-36 12 36zM196 70l14-42 14 42zM276 72l13-40 13 40zM308 76l18-60 18 60zM336 74l12-42 12 42z"/>
  <path class="c-hill" d="M0 66Q90 56 180 64T360 62V170H0Z"/>
  <path class="c-sand" d="M112 138q68-26 136 0 4 22-68 24t-68-24z" opacity=".7"/>
  <path class="c-straw" d="M146 100l34-42 34 42z"/><path class="c-dark" d="M170 100l10-26 10 26z"/>
  ${building(0, 48, 104, `<path class="c-wood" d="M-28-30h6V0h-6zM22-30h6V0h-6z"/><path class="c-plank" d="M-34-36L34-28v7l-68-8z"/><g class="c-straw c-edge"><circle cx="-14" cy="-6" r="6"/><circle cx="0" cy="-6" r="6"/><circle cx="14" cy="-6" r="6"/><circle cx="-7" cy="-16" r="6"/><circle cx="7" cy="-16" r="6"/></g>`)}
  ${building(1, 312, 104, `${HUT}<path class="c-lit" d="M-20-20h14v10h-14z"/><path class="c-dark" d="M6-20h14V0H6z"/><path class="c-stone" d="M14-48h9v14h-9z"/><path class="bob-smoke" d="M19-50q-6-6 0-12t0-12"/>`)}
  ${building(2, 52, 158, `<path class="c-plank" d="M-22-34h44V0h-44z"/><path class="c-wood" d="M-28-32L0-46 28-32z"/><path class="c-shadow" d="M-12-34V0h3v-34zM8-34V0h3v-34z"/><path class="c-dark" d="M-7-22h14V0H-7z"/><path class="bob-smoke" d="M0-46q-7-6 0-12t0-10"/>`)}
  ${building(3, 308, 158, `${HUT}<path class="c-dark" d="M-22-20h30V0h-30z"/><path class="c-plank" d="M-22-8h30v3h-30z"/><path class="c-metal" d="M12-20l10 2-2 8-6-4-4 12-3-1 5-12z"/>`)}
  ${PRIZES.join("")}
  <path class="c-stone" d="M164 134q16 10 32 0l-2 6q-14 8-28 0z"/><path class="c-wood" d="M166 132l28 6v4l-28-6zM194 132l-28 6v4l28-6z"/>
  <g class="camp-flame"><path class="c-red" d="M180 108q16 16 8 24h-16q-10-10 8-24z"/><path class="c-lit" d="M180 118q8 10 3 14h-7q-4-6 4-14z"/></g>`);

// --- Someone fishing, with their feet at 0 0 ---------------------------------------------

const ANGLER = `<path class="c-denim" d="M-6 0v-13H6V0H1v-7h-2v7z"/><path class="c-red" d="M-8-11q-1-14 8-14t8 14z"/><path class="c-dark" d="M-8-17h16v2H-8zM-1-25h2v14h-2z"/><path class="c-red c-edge" d="M1-21l12 4-1 4-12-3z"/><circle class="c-skin" cx="13" cy="-15" r="2.4"/><circle class="c-skin" cx="1" cy="-29" r="5.5"/><path class="c-straw" d="M-10-31h22q-2-3-5-3 0-7-6-7t-6 7q-3 0-5 3z"/>`;
const ROWBOAT = `<path class="c-wood" d="M-26-9h62q-4 15-14 15h-34q-10 0-14-15z"/><path class="c-plank" d="M-28-11h66v4h-66z"/>`;

// --- The lake, cut open: 4 spots across and 3 depths down, 90 by 60 each --------------------

const BUBBLES = [[52, 226, 2], [128, 180, 1.6], [214, 236, 2.2], [306, 170, 1.6]];
export const LAKE = svg("0 0 360 272", `
  <defs><clipPath id="bob-line"><path d="M0 19H360V272H0Z"/></clipPath></defs>
  <path class="c-lake" d="M0 0H360V62H0Z"/><path class="bob-glint" d="M96 14h26M196 10h30M150 34h22M300 12h34M190 48h18"/>
  <path class="c-w1" d="M0 60H360V121H0Z"/><path class="c-w2" d="M0 120H360V181H0Z"/><path class="c-w3" d="M0 180H360V272H0Z"/>
  <path class="shop-rays" d="M40 60l-30 180h40l20-180zM150 60l-14 180h50l-6-180zM262 60l26 180h40l-36-180z"/>
  <path class="c-stone" d="M200 74l8-20 12-4 6-14 16-4 10 12 2 10 12 4 6 22-4 20-16 14-20-4-18 6-12-18z"/><path class="c-stone2" d="M226 36l16-4-6 18 6 20-16 10 0-24zM254 54l12 4 6 22-4 20-12-14zM208 54l4 22-10 22-2-24z"/>
  <path class="c-sand" d="M282 62q8-16 40-17t38 6V272H346q-6-90-28-130t-36-80z"/><path class="c-leaf" d="M284 58q12-14 40-14t36 6v6q-40-8-76 2z"/><path class="c-wood" d="M330 47l3-26h4l-1 26z"/><path class="c-pine" d="M334 2l17 24h-10l12 14h-38l12-14h-10z"/>
  <path class="c-wood" d="M10 40h7v220h-7zM56 40h7v212h-7z"/><path class="c-plank" d="M0 38H74V46H0Z"/><path class="c-shadow" d="M0 46H72V49H0ZM18 38v8M36 38v8M54 38v8"/>
  <path class="c-sand" d="M90 62q14-9 44-9t44 9q-10 20-14 40-30 10-60 0-4-20-14-40z" opacity=".45"/><path class="shop-reeds" d="M148 100V34M155 104V24M162 102V38M168 98V28M174 92V42M141 104V44"/><path class="c-wood" d="M153 20h4v13h-4zM166 24h4v13h-4zM146 30h4v12h-4z"/>
  <path class="c-bed" d="M0 252Q40 238 84 250T176 246 268 252 360 240V273H0Z"/><path class="shop-weed" d="M84 252q-6-14 0-26t-2-22M94 252q6-12 1-22M196 250q-6-12 0-24t-2-20M204 250q5-10 1-18M274 252q5-12 0-24"/>
  <path class="c-dark" d="M118 254v-13h7v7q8 0 9 6z"/><path class="c-stone2" d="M228 256q4-9 13-8t11 8z"/>
  ${BUBBLES.map(([x, y, r]) => `<circle class="shop-bubble" cx="${x}" cy="${y}" r="${r}"/>`).join("")}
  <path class="shop-surface" d="M0 61q15-4 30 0t30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0"/>
  <g class="shop-angler"><g class="boat">${ROWBOAT}</g>${ANGLER}<path class="shop-rod" d="M11-13L36-27"/></g>
  <g clip-path="url(#bob-line)"><g class="shop-rig"><path class="shop-line" d="M0 0V-260"/><path class="shop-hook" d="M0 0v7q0 5-4 5t-4-5"/><g class="shop-lure" transform="translate(-15 0) scale(.6)"></g></g></g>`);

// Where the angler stands at each spot, and where the hook hangs.
export const STAND = [[10, 38], [100, 57], [190, 57], [276, 57]];
export const hookAt = (spot, depth) => [STAND[spot][0] + 36, 80 + depth * 60];

// --- The fight, seen from the side ------------------------------------------------------------

export const FIGHT = svg("0 -24 360 234", `
  <path class="c-far" d="M0 14L50-6 90 8 150-14 210 10 270-10 320 6 360-4V30H0Z"/><path class="c-hill" d="M0 20Q60 4 130 18T270 16 360 12V34H0Z"/><path class="c-lake" d="M0 32H360V66H0Z"/><path class="c-pine" d="M210 30l6-18 6 18zM222 30l8-24 8 24zM318 30l8-26 8 26zM332 30l7-19 7 19z"/><path class="bob-glint" d="M130 44h30M210 50h40M300 42h30"/>
  <path class="c-w1" d="M0 64H360V120H0Z"/><path class="c-w2" d="M0 118H360V170H0Z"/><path class="c-w3" d="M0 166H360V210H0Z"/><path class="shop-rays" d="M130 64l-30 146h50l20-146zM270 64l20 146h44l-30-146z"/>
  <path class="c-wood" d="M8 66h9v144H8zM52 66h9v144h-9z"/><path class="c-plank" d="M0 62H72V72H0Z"/><path class="c-shadow" d="M0 72H70V76H0Z"/>
  <path class="c-bed" d="M0 198Q60 186 130 198T270 196 360 190V211H0Z"/><path class="shop-weed" d="M108 198q-6-14 0-26M116 198q6-10 1-20M296 196q-6-14 0-28M304 196q6-10 1-20"/>
  <path class="shop-surface" d="M0 65q15-4 30 0t30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0"/>
  <g transform="translate(34 62) scale(1.25)">${ANGLER}</g>
  <path class="shop-line"/><path class="shop-rod"/>
  <g class="shop-float"><circle class="c-paper" r="6"/><path class="c-red" d="M-6 0a6 6 0 0 1 12 0z"/><path class="c-dark" d="M-1-11h2v5h-2z"/></g>
  <g class="shop-shadow"><path d="M-26 0C-18-15 14-13 28-2L44-13Q38 0 44 13L28 2C14 13-18 15-26 0z"/><circle cx="-15" cy="-3" r="2"/></g>
  <path class="shop-splash" d="M-16 0q-8-8-6-20M-6-2q-4-12 0-24M8-2q6-10 4-22M18 0q10-6 10-18"/>`);

export const REEL = svg("0 0 120 120", `<circle class="c-metal" cx="60" cy="60" r="54"/><circle class="c-dark" cx="60" cy="60" r="45"/>
  <g class="shop-spool"><circle class="c-straw" cx="60" cy="60" r="38"/><path class="shop-wound" d="M60 28a32 32 0 1 0 .1 0M60 35a25 25 0 1 0 .1 0"/><path class="c-metal" d="M54 22h12l3 38-3 38H54l-3-38z"/><circle class="c-red" cx="60" cy="24" r="11"/><circle class="c-red" cx="60" cy="96" r="11"/><circle class="c-dark" cx="60" cy="60" r="7"/></g>`);

// --- What is in the tackle box, and on the wall --------------------------------------------------

export const BAITS = [
  `<path class="shop-worm" d="M8 23q3-13 9-7t8 1 7-9"/>`,
  `<path class="c-leaf" d="M6 26Q4 12 16 8 12 20 20 27zM34 26Q36 12 24 8 28 20 20 27z"/><rect class="c-straw" x="14" y="4" width="12" height="22" rx="6"/><path class="c-seam" d="M18 5v20M22 5v20M14 10h12M14 15h12M14 20h12"/>`,
  `<path class="c-metal" d="M4 17Q14 6 29 15L37 9q-3 7 0 15L29 18Q14 27 4 17z"/><circle class="c-dark" cx="11" cy="15" r="1.7"/><path class="c-seam" d="M16 16h13"/>`,
  `<path class="shop-legs" d="M14 14l-6-5M14 18H6M14 21l-6 5M26 14l6-5M26 18h8M26 21l6 5"/><path class="c-red" d="M15 12q5-5 10 0l1 9-3 9h-6l-3-9zM9 10Q4 2 11 2q0 4 4 3-1 6-6 5zM31 10q5-8-2-8 0 4-4 3 1 6 6 5z"/>`,
  `<circle class="shop-glow" cx="20" cy="22" r="10"/><path class="c-dark" d="M20 5q6 0 6 8H14q0-8 6-8z"/><path class="c-metal" d="M19 11Q6 8 6 18q8 3 13-3zM21 11q13-3 13 7-8 3-13-3z"/><path class="c-lit" d="M15 15h10q1 11-5 13-6-2-5-13z"/>`,
];

export const GEAR = [
  `<path class="shop-rod" d="M8 54L54 6"/><path class="shop-line" d="M54 6q4 18-2 34"/><path class="c-wood" d="M4 54l10-11 5 4L9 59z"/><circle class="c-metal" cx="24" cy="44" r="8"/><circle class="c-dark" cx="24" cy="44" r="3"/><path class="shop-hook" d="M52 40v5q0 5-4 5t-4-4"/>`,
  `<path class="c-plank" d="M4 18h52v8H4zM4 30h52v8H4zM4 42h52v8H4z"/><path class="c-wood" d="M6 14h6v40H6zM48 14h6v40h-6z"/><path class="c-snow" d="M10 18q4-10 12-6 6-7 14 0 10-3 14 6z"/>`,
  `<g transform="translate(26 40) scale(.8)">${ROWBOAT}</g><path class="c-wood" d="M18 12l3-1 14 34-3 2z"/><path class="c-plank" d="M15 4q6-3 8 4l1 6-6 2z"/><path class="shop-surface" d="M0 50q7-4 15 0t15 0 15 0 15 0"/>`,
];

export const LOCK = `<path class="shop-shackle" d="M6 10V7a4 4 0 0 1 8 0v3"/><path class="c-lit" d="M3 9h14v10H3z"/>`;

// --- The signs that lead around town ----------------------------------------------------------

export const SIGNS = {
  lake: `<path d="M4 10q4-7 11-4l5-3q-2 5 0 10l-5-3q-7 4-11 0z"/><path class="wave" d="M2 19q3-3 6 0t6 0 6 0"/>`,
  shop: `<path d="M2 9l2-6h16l2 6q-2 3-5 0-2 3-5 0-3 3-5 0-3 3-5 0zM4 13h3v7H4zM17 13h3v7h-3zM9 13h6v7H9z"/>`,
  book: `<path d="M2 4q6-2 9 1v15q-4-3-9-1zM13 5q3-3 9-1v15q-5-2-9 1z"/>`,
  dungeon: `<path d="M10 22l1-9-6-3-1-6 3 4 4 2V2h2v7l4-3 1-4 1 6-6 5 2 9z"/>`,
  journal: `<path d="M16 2l5 5L9 19l-7 2 2-7zM12 20h9v2h-9z"/>`,
  camp: `<path d="M2 20L12 4l10 16h-7l-3-7-3 7z"/>`,
  token: `<path fill-rule="evenodd" d="M12 2a10 10 0 1 0 .1 0zM12 5l2 4.7 5 .5-3.8 3.3 1.2 5-4.4-2.7-4.4 2.7 1.2-5L5 10.2l5-.5z"/>`,
  trophy: `<path d="M7 3h10v6a5 5 0 0 1-10 0zM3 4h4v2H5q0 3 3 4l-1 2q-4-2-4-6zM21 4h-4v2h2q0 3-3 4l1 2q4-2 4-6zM11 13h2v5h-2zM7 18h10v3H7z"/>`,
};
