// Bobtown's pictures, all SVG. Shapes are colored by class, such as c-wood, and
// town.css says what each looks like by day, at night and in Night Mode.

import { el } from "../ui.js";

const svg = (box, inside, more = "") => `<svg viewBox="${box}" aria-hidden="true" ${more}>${inside}</svg>`;

export function picture(className, box, inside) {
  const span = el("span", { className });
  span.innerHTML = svg(box, inside);
  return span;
}

// --- What the scenes are made of --------------------------------------------------

const n = (x) => Math.round(x * 10) / 10;

// A fade between colors of town.css. Each drawing needs ids of its own, as one
// that is on a hidden page may not work.
const fade = (id, ...stops) => `<linearGradient id="${id}" x2="0" y2="1">${stops.map(([at, color, opacity = 1]) => `<stop offset="${at}" style="stop-color:var(--${color});stop-opacity:${opacity}"/>`).join("")}</linearGradient>`;

// Pines, lit from the left. Each is [x, y of its foot, height].
const HALF = [[0, -1], [0.13, -0.7], [0.07, -0.72], [0.2, -0.42], [0.11, -0.45], [0.27, -0.1]];
export function pines(list) {
  const points = (side, [x, y, h]) => HALF.map(([dx, dy]) => `${n(x + side * dx * h)} ${n(y + dy * h)}`);
  const all = (draw) => list.map(draw).join("");
  return `<path class="c-wood" d="${all(([x, y, h]) => `M${n(x - h * 0.03)} ${y}v${n(-h * 0.14)}h${n(h * 0.06)}V${y}z`)}"/>
  <path class="c-pine" d="${all((one) => `M${points(-1, one).join("L")}L${points(1, one).reverse().join("L")}z`)}"/>
  <path class="c-light" d="${all((one) => `M${points(-1, one).join("L")}L${n(one[0] - one[2] * 0.04)} ${n(one[1] - one[2] * 0.14)}z`)}"/>`;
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
  const eyeY = 25 - height * 0.1;
  const finAt = `${46 - 50} ${n(25 - height * 0.42)}`;
  // Rows of scales, and light on the back and shade below that follow the outline.
  const scales = [0.36, 0.44, 0.52, 0.6, 0.68, 0.76, 0.84].flatMap((u) => [0.7, 0.45, 0.2].map((row, j) => { const [x, y] = edge(l, length, height, u + (j % 2) * 0.04); return `M${n(x)} ${n(25 - y * row)}q${n(y * 0.18)} ${n(y * 0.1)} 0 ${n(y * 0.2)}`; })).join("");
  const line = (from, to, at) => [from, 0.3, 0.42, 0.54, 0.66, to].map((u) => { const [x, y] = edge(l, length, height, u); return `${n(x)} ${n(25 + y * at)}`; });
  const band = (from, to, a, b) => `M${line(from, to, a).join("L")}L${line(from, to, b).reverse().join("L")}z`;
  return `<g class="art" style="--a:${back};--b:${belly};--f:${fins}">
    <path class="fin" transform="translate(${finAt})" d="${FINS[fin]}z"/><path class="fin" d="${tails[tail]}M${l + length * 0.55} ${24 + height * 0.36}l9 6 1-8z"/>
    <path class="ray" d="M${r} 25l9-5M${r + 1} 25h8M${r} 25l9 5M${n(l + length * 0.57)} ${n(25 + height * 0.36)}l6 3"/>
    <path class="back" d="M${l} 25${over}V28${under}"/><path class="belly" d="M${l} 25Q${l + length * 0.4} ${26 + height * 0.16} ${r} 26V28${under}"/>
    <path class="shine" d="${band(0.16, 0.8, -0.86, -0.62)}"/><path class="dim" d="${band(0.12, 0.86, 0.94, 0.66)}"/>
    <path class="scales" d="${scales}"/>${markings(kinds, left, length, height)}
    <path class="gill" d="M${l + length * 0.27} ${25 - height * 0.2}q4 ${height * 0.2} 0 ${height * 0.42}M${l + 1} 26q${n(length * 0.05)} 2 ${n(length * 0.09)} 1"/><path class="fin" d="M${l + length * 0.32} 27l11 0q0 5-8 7z"/><path class="ray" d="M${n(l + length * 0.32 + 2)} 28l7 1M${n(l + length * 0.32 + 2)} 28.5l4 3"/>
    <circle class="iris" cx="${eye}" cy="${eyeY}" r="3.2"/><circle class="eye" cx="${eye - 0.3}" cy="${eyeY}" r="2"/><circle class="white" cx="${eye - 1}" cy="${eyeY - 0.9}" r=".8"/></g>`;
}

export const fishPicture = (index, className = "") => picture(`fish ${className}`, "0 0 100 50", fishDrawing(index));

// --- The sky over every page ---------------------------------------------------------

let skies = 0;
export function sky() {
  const id = `bob-sky${skies++}`;
  return svg("0 0 360 144", `<defs>${fade(id, [0, "cloud", 0], [1, "cloud", 0.6])}${fade(`${id}w`, [0, "glint", 0.45], [0.5, "lake"], [1, "lake"])}</defs>
  <g class="bob-stars"><path d="M24 22h2v2h-2zM70 64h2v2h-2zM118 70h2v2h-2zM150 58h1v1h-1zM196 74h2v2h-2zM238 60h2v2h-2zM284 70h2v2h-2zM334 62h2v2h-2zM12 74h1v1h-1zM310 80h1v1h-1zM52 58h1v1h-1zM98 56h1v1h-1zM172 66h1v1h-1zM218 66h1v1h-1zM264 58h1v1h-1zM352 74h1v1h-1z"/></g>
  <g class="bob-orb"><g class="bob-sun"><circle r="34" opacity=".12"/><circle r="22" opacity=".25"/><circle r="14"/><circle class="c-light" cx="-3" cy="-3" r="9"/></g><g class="bob-moon"><circle r="30" opacity=".07"/><circle r="19" opacity=".14"/><path d="M4-13a13 13 0 1 0 8 19A11 11 0 0 1 4-13z"/></g></g>
  <path class="bob-birds" d="M206 66q4-4 6 0 3-4 6 0M222 60q3-3 5 0 2-3 5 0M196 58q3-3 4 0 2-3 4 0"/>
  <path class="c-far" opacity=".45" d="M0 92L22 76 46 88 64 74 122 90 142 68 170 86 206 64 236 88 288 66 318 84 346 70 360 78V120H0Z"/>
  <g class="bob-clouds"><path d="M20 84h74a11 11 0 0 0-8-19 18 18 0 0 0-33-5 14 14 0 0 0-22 7 9 9 0 0 0-11 17z"/><path d="M226 76h64a9 9 0 0 0-6-15 16 16 0 0 0-30-4 12 12 0 0 0-19 5 8 8 0 0 0-9 14z"/><path d="M134 90h50a8 8 0 0 0-5-14 13 13 0 0 0-24-3 9 9 0 0 0-15 4 7 7 0 0 0-6 13z"/><path class="c-shade" d="M20 84h74a11 11 0 0 0 2-11q-8 6-20 3-14 5-26 0-16 6-32 0-3 4 2 8zM226 76h64a9 9 0 0 0 1-9q-8 5-18 2-10 4-22 0-14 4-26 0-2 4 1 7zM134 90h50a8 8 0 0 0 1-8q-10 4-20 1-16 4-32 0-1 4 1 7z"/></g>
  <path class="c-far" d="M0 104L14 92 30 84 42 92 52 98 70 82 80 78 92 66 104 78 112 84 128 98 146 86 168 78 184 90 206 102 226 84 238 80 250 70 264 82 274 86 292 100 308 90 324 82 340 92 360 102V132H0Z"/>
  <path class="c-shade" d="M30 84L42 92 52 98 44 112 34 100 37 93zM92 66L104 78 112 84 128 98 118 116 104 102 107 92 95 82zM168 78L184 90 206 102 196 114 180 104 182 96 170 90zM250 70L264 82 274 86 292 100 280 114 264 102 266 92 253 84zM324 82L340 92 360 102V114L338 104 340 98 327 92z"/>
  <path class="c-snow" d="M92 66L80 78 83 80 87 77 90 83 95 79 100 85 103 80 108 82 104 78zM250 70L238 80 242 82 246 79 250 86 254 80 259 85 264 82zM168 78l-9 4 3 2 4-2 3 4 3-4 4 1zM324 82l-7 4 4 1 3-1 3 4 3-4z"/>
  <path fill="url(#${id})" d="M0 84H360V122H0Z"/>
  <path class="c-hill" opacity=".7" d="M0 106Q30 100 60 108T140 102 220 108 300 101 360 108V134H0Z"/>
  ${pines([[136, 112, 14], [146, 113, 17], [156, 112, 13], [176, 113, 16], [186, 114, 12], [246, 112, 15], [256, 113, 18], [268, 112, 13]])}
  <path class="c-hill" d="M0 116Q40 102 88 114T190 113 290 114 360 108V134H0Z"/><path class="c-light" d="M0 116Q40 102 88 114T190 113 290 114 360 108v5Q330 112 290 118T190 117 88 118 0 121Z"/>
  ${pines([[8, 131, 30], [104, 130, 24], [118, 131, 32], [91, 131, 18], [222, 130, 22], [234, 131, 16], [288, 131, 28], [302, 132, 36], [318, 131, 26], [334, 132, 33], [350, 133, 40], [24, 133, 38]])}
  <circle class="bob-glow" cx="56" cy="122" r="26"/>
  <path class="bob-smoke" d="M69 98q-5-6 0-11t1-11"/>
  <path class="c-stone" d="M65 97h7v13h-7z"/><path class="c-shade" d="M69 97h3v13h-3z"/><path class="c-wood" d="M40 113h32v19H40z"/><path class="c-seam" d="M40 118h32M40 123h32M40 128h32"/><path class="c-red" d="M35 114l21-16 21 16z"/><path class="c-shade" d="M56 98l21 16H56zM40 114h32v3H40z"/><path class="c-lit" d="M44 119h9v7h-9zM60 119h7v13h-7z"/><path class="c-seam" d="M48.5 119v7M44 122.5h9"/>
  <path fill="url(#${id}w)" d="M0 131H360V145H0Z"/><path class="c-sand" d="M0 130H360v1.5Q300 134 240 132T120 133 0 132z"/>
  <path class="c-shade" d="M36 133h40l-6 8H42zM110 133h16l-5 9zM294 133h16l-6 10zM342 133h16l-6 11zM16 133h16l-7 10zM328 133h12l-6 8z"/><path class="c-plank" d="M78 131h26v2.5H78z"/><path class="c-wood" d="M82 133h2v6h-2zM98 133h2v6h-2z"/>
  <path class="bob-glint" d="M130 136h30M176 140h44M250 136h26M60 141h24M306 140h28M8 139h14M226 137h10"/>
  <path class="bob-rain" d="M20 60l-7 20M56 66l-7 20M94 60l-7 20M132 68l-7 20M168 60l-7 20M206 66l-7 20M244 60l-7 20M282 68l-7 20M320 60l-7 20M352 66l-7 20M38 96l-7 20M112 98l-7 20M186 96l-7 20M262 98l-7 20M338 96l-7 20"/>
  <path class="bob-wind" d="M10 74h100q14 0 12-10t-13-5M150 90h120q14 0 12-10t-13-5M280 66h50"/>
  <path class="bob-fog" d="M-20 96H200M90 108H380M-10 122H280M150 84H370"/>`, 'preserveAspectRatio="xMidYMax slice"');
}

// --- The camp: a clearing by the lake, with four plots around the fire ----------------------------------------------

// What materials from the woods add to each building.
const TRIMS = [
  `<path class="c-lit" d="M-32-28l9 1-5 7zM-20-27l9 1-5 7zM-8-25l9 1-5 7zM4-24l9 1-5 7zM16-22l9 1-5 7z"/><path class="camp-antler" d="M0-32v-6M0-36q-8 0-9-9M0-36q8 0 9-9M-6-39l-6-1M6-39l6-1"/>`,
  `<path class="camp-edging" d="M-33-25L0-47 33-25"/><path class="c-snow" d="M2-39a6 6 0 1 0 3 9 7 7 0 0 1-3-9z"/><path class="c-dark" d="M-3 -20h6v2h-6zM-3 -11h6v2h-6z"/><path class="c-lit" d="M-2.5 -18h5v7h-5z"/>`,
  `<path class="camp-edging" d="M-27-31L0-45 27-31"/><path class="camp-antler" d="M0-34v7M0-29q-6 0-7-6M0-29q6 0 7-6"/><path class="c-dark" d="M-20 -26h6v2h-6zM-20 -17h6v2h-6z"/><path class="c-lit" d="M-19.5 -24h5v7h-5z"/><path class="c-dark" d="M14 -26h6v2h-6zM14 -17h6v2h-6z"/><path class="c-lit" d="M14.5 -24h5v7h-5z"/>`,
  `<path class="camp-edging" d="M-33-25L0-47 33-25"/><path class="c-lit" d="M0-41l2 4.5 5 .5-4 3 1 5-4-2.5-4 2.5 1-5-4-3 5-.5z"/><path class="c-dark" d="M21 -24h6v2h-6zM21 -15h6v2h-6z"/><path class="c-lit" d="M21.5 -22h5v7h-5z"/>`,
];
// A building's plot, its frame while going up, and itself, with its feet at x, y.
const building = (index, x, y, inside) => `<g data-b="${index}" transform="translate(${x} ${y}) scale(1.25)">
  <path class="camp-plot" d="M-30 0V-22H30V0Z"/><path class="camp-frame" d="M-26 0V-30M26 0V-30M-30-30H30M-30-30L0-48 30-30"/><g class="camp-built"><ellipse class="c-shade" cx="3" rx="38" ry="5"/>${inside}<g class="camp-trim">${TRIMS[index]}</g></g></g>`;
// How far each prize is moved from where it was drawn.
const PRIZE_AT = ["6 6", "10 62", "-20 62", "0 0", "-1 10", "-14 -128", "16 -2", "31 70"];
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
].map((inside, i) => `<g class="camp-prize" data-p="${i}" transform="translate(${PRIZE_AT[i]})">${inside}</g>`);
const HUT = `<path class="c-wood" d="M-28-28h56V0h-56z"/><path class="c-seam" d="M-28-21h56M-28-14h56M-28-7h56"/><path class="c-light" d="M-28-28h4V0h-4z"/><path class="c-shade" d="M24-28h4V0h-4zM-28-28h56v5h-56z"/><path class="c-red" d="M-34-26L0-48 34-26z"/><path class="c-shade" d="M0-48L34-26H0z"/><path class="c-seam" d="M-10-41.5h20M-19-36h38M-27-31h54"/><path class="c-light" d="M-34-26L0-48v3l-29 19z"/>`;
const PANE = `<path class="c-lit" d="M-21-20h13v10h-13z"/><path class="c-seam" d="M-14.5-20v10M-21-15h13"/><path class="c-plank" d="M-23-10h17v2h-17z"/>`;
const tufts = [[20, 134], [104, 74], [136, 140], [238, 130], [246, 86], [98, 206], [264, 232], [20, 232], [146, 226], [344, 126], [92, 166], [268, 176]];
const flowers = [[26, 130], [110, 150], [252, 142], [134, 228], [340, 232], [230, 226], [92, 90], [270, 128]];

export const CAMP = svg("0 0 360 242", `
  <defs>${fade("camp-grass", [0, "light"], [0.35, "light", 0], [1, "shade"])}<radialGradient id="camp-fire"><stop offset="0" style="stop-color:var(--lit);stop-opacity:.55"/><stop offset="1" style="stop-color:var(--lit);stop-opacity:0"/></radialGradient></defs>
  <path class="c-lake" d="M0 0H360V40H0Z"/><path class="bob-glint" d="M40 8h30M150 6h36M286 9h26"/>
  <path class="c-sand" d="M0 16Q50 8 110 18T230 20 360 12V60H0Z"/><path class="c-light" d="M0 16Q50 8 110 18T230 20 360 12v3Q300 20 230 23T110 21 0 19z"/>
  <path class="c-hill" d="M0 26Q60 16 120 28T240 30 360 20V242H0Z"/><path fill="url(#camp-grass)" d="M0 26Q60 16 120 28T240 30 360 20V242H0Z"/>
  <path class="c-sand" opacity=".75" d="M160 116h40q0 24 26 34 34 12 30 34-4 20-46 26 0 16 14 32h-88q14-16 14-32-42-6-46-26-4-22 30-34 26-10 26-34z"/><path class="c-sand" opacity=".45" d="M84 114q26 2 46 42l-10 8Q104 126 78 122zM276 114q-26 2-46 42l10 8q16-38 42-42zM84 216q20 0 36-12l-6-10q-14 12-32 14zM276 216q-20 0-36-12l6-10q14 12 32 14z"/>
  ${pines([[14, 66, 50], [34, 58, 40], [74, 56, 36], [98, 60, 42], [262, 58, 40], [288, 54, 34], [326, 58, 42], [348, 66, 52]])}
  <path class="shop-blades" d="${tufts.map(([x, y]) => `M${x} ${y}l-3-6M${x} ${y}v-8M${x} ${y}l3-6`).join("")}"/>${flowers.map(([x, y], i) => `<circle class="${i % 2 ? "c-snow" : "c-lit"}" cx="${x}" cy="${y}" r="1.8"/>`).join("")}
  <ellipse class="c-shade" cx="184" cy="118" rx="50" ry="6"/><path class="c-seam" d="M144 116l-12 6M222 116l12 6"/><path class="c-straw" d="M138 118l40-56 44 56z"/><path class="c-shade" d="M178 62l44 56h-20z"/><path class="c-light" d="M138 118l40-56 1 3-33 53z"/><path class="c-dark" d="M156 118l22-46 16 46z"/><path class="c-straw" d="M156 118l22-46-8 46zM194 118l-16-46 9 46z"/><path class="c-wood" d="M177 56h2.5v8H177z"/><path class="c-red" d="M179.5 56l9 3-9 3z"/>
  ${PRIZES[3]}${PRIZES[5]}
  ${building(0, 48, 114, `<path class="c-shade" d="M-24-28h48V0h-48z"/><path class="c-wood" d="M-28-30h6V0h-6zM22-30h6V0h-6z"/><path class="c-light" d="M-28-30h2V0h-2zM22-30h2V0h-2z"/><path class="c-plank" d="M-34-36L34-28v7l-68-8z"/><path class="c-light" d="M-34-36L34-28v2l-68-8z"/><path class="c-seam" d="M-18-34v7M-1-32v7M16-30v7"/><g class="c-straw c-edge"><circle cx="-14" cy="-6" r="6"/><circle cx="0" cy="-6" r="6"/><circle cx="14" cy="-6" r="6"/><circle cx="-7" cy="-16" r="6"/><circle cx="7" cy="-16" r="6"/></g><g class="c-seam"><circle cx="-14" cy="-6" r="3"/><circle cx="0" cy="-6" r="3"/><circle cx="14" cy="-6" r="3"/><circle cx="-7" cy="-16" r="3"/><circle cx="7" cy="-16" r="3"/></g>`)}
  ${building(1, 312, 114, `<path class="c-stone" d="M14-50h9v18h-9z"/><path class="c-shade" d="M19-50h4v18h-4z"/>${HUT}<circle class="bob-glow" cx="-14" cy="-14" r="17"/>${PANE}<path class="c-dark" d="M6-20h14V0H6z"/><path class="c-plank" d="M8-18h10V0H8z"/><circle class="c-lit" cx="16" cy="-9" r="1.2"/><path class="bob-smoke" d="M19-52q-6-6 0-12t0-12"/>`)}
  ${building(2, 48, 220, `<path class="c-plank" d="M-22-34h44V0h-44z"/><path class="c-seam" d="M-16-32V0M-10-32V0M10-32V0M16-32V0"/><path class="c-light" d="M-22-34h4V0h-4z"/><path class="c-wood" d="M-28-32L0-46 28-32z"/><path class="c-shade" d="M0-46L28-32H0zM-22-32h44v4h-44zM17-32h5V0h-5z"/><path class="c-dark" d="M-7-22h14V0H-7z"/><path class="shop-line" d="M-5-20H5M-3-20v4M3-20v4"/><path class="c-metal" d="M-4.5-16h3l-.5 8h-2zM1.5-16h3l-.5 8h-2z"/><path class="bob-smoke" d="M0-46q-7-6 0-12t0-10M-9-42q-5-6 0-11"/>`)}
  ${building(3, 312, 220, `${HUT}<path class="c-dark" d="M-22-20h30V0h-30z"/><path class="c-lit" opacity=".25" d="M-22-20h30V0h-30z"/><path class="c-plank" d="M-24-9h34v3h-34zM-20-6h3v6h-3zM3-6h3v6H3z"/><path class="c-metal" d="M-14-13h9v4h-9zM12-20l10 2-2 8-6-4-4 12-3-1 5-12z"/><path class="c-wood" d="M-11-17h3v4h-3z"/>`)}
  ${PRIZES.filter((_, i) => i !== 3 && i !== 5).join("")}
  <ellipse class="camp-light" cx="180" cy="178" rx="84" ry="42" fill="url(#camp-fire)"/>
  <path class="c-wood" d="M118 170l24-6 2 6-24 7zM242 170l-24-6-2 6 24 7z"/><path class="c-light" d="M118 170l24-6 .5 2-24 6zM242 170l-24-6-.5 2 24 6z"/><ellipse class="c-plank" cx="119" cy="173.5" rx="2.5" ry="3.5"/><ellipse class="c-plank" cx="241" cy="173.5" rx="2.5" ry="3.5"/>
  <ellipse class="c-dark" cx="180" cy="181" rx="19" ry="7" opacity=".6"/><g class="camp-crew-here"></g>
  <path class="c-wood" d="M164 177l30 6v4l-30-6zM196 177l-30 6v4l30-6z"/>
  <g class="camp-flame"><path class="c-red" d="M180 148q20 20 10 34h-20q-13-13 10-34zM167 166q-2 8 3 12l4-4z"/><path class="c-straw" d="M181 158q12 14 5 24h-13q-7-9 8-24z"/><path class="c-lit" d="M180 168q7 8 3 14h-7q-4-6 4-14z"/></g>
  <g class="c-stone c-edge">${[[161, 183], [168, 187], [176, 189], [185, 189], [193, 187], [199, 183]].map(([x, y]) => `<ellipse cx="${x}" cy="${y}" rx="4.5" ry="3.5"/>`).join("")}</g>`);

// Everyone's campers, where their jobs take them. Told apart by the list below
// the drawing; only this phone's own has a mark over it.
const SHIRTS = ["red", "denim", "straw", "paper", "stone", "plank"];
const TOOLS = [
  `<g class="camp-swing"><path class="c-wood" d="M7-30h2v17H7z"/><path class="c-metal" d="M8-31h7l-1 7-6-2z"/></g><path class="c-wood" d="M12-7h9v7h-9z"/><ellipse class="c-plank" cx="16.5" cy="-7" rx="4.5" ry="1.8"/>`,
  `<path class="c-plank" d="M5-13h12l-2 8H7z"/><path class="c-seam" d="M6-13q5-9 10 0M6-10h10"/><circle class="c-red" cx="9" cy="-14" r="1.8"/><circle class="c-red" cx="13" cy="-14" r="1.8"/>`,
  `<g class="camp-swing"><path class="c-wood" d="M7-26h2v13H7z"/><path class="c-metal" d="M4-29h9v4H4z"/></g>`,
  `<path class="c-straw" d="M6-2q-3-9 4-12 8 3 5 12z"/><path class="c-seam" d="M7-13h6"/>`,
];
const SPOTS = [
  [[90, 128], [108, 136], [92, 146]],
  [[124, 46], [146, 42], [232, 46], [108, 50]],
  null,
  [[140, 190], [220, 190], [126, 200], [234, 200], [154, 206], [206, 206]],
];
const SITES = [[102, 122], [258, 122], [102, 228], [258, 228]];
const person = ({ mine }, i, tool, [x, y], left) => `<g transform="translate(${x} ${y}) scale(${left ? "-" : ""}.95 .95)"><ellipse class="c-shade" rx="9" ry="2.5"/>
  <path class="c-denim" d="M-5-1v-10H5v10H1v-6h-2v6z"/><path class="c-dark" d="M-6-2h5v2h-5zM1-2h6v2H1z"/><path class="c-${SHIRTS[i % SHIRTS.length]} c-edge" d="M-7-9q-1-12 7-12t7 12z"/>${tool}<path class="c-${SHIRTS[i % SHIRTS.length]} c-edge" d="M0-19l8 4-1 3.5-8-2z"/><circle class="c-skin" cx="8.5" cy="-13" r="2"/>
  <circle class="c-skin" cx="1" cy="-25" r="5"/><path class="c-${i % 2 ? "wood" : "dark"}" d="M-5-25q0-6 6-6 5 0 5 4-5-1-7 0l-1 4z"/><circle class="c-dark" cx="3.5" cy="-25" r=".7"/>${mine ? '<path class="camp-mine" d="M-4-41h10l-5 7z"/>' : ""}</g>`;
export function crew(campers) {
  const taken = {};
  return campers.map((camper, i) => {
    const { job, done, build } = camper;
    const at = job === undefined || done ? 3 : job;
    const key = at === 2 ? `b${build}` : at;
    const turn = (taken[key] = (taken[key] ?? -1) + 1);
    const spots = SPOTS[at];
    // More campers than spots stand a little to the side.
    const [x, y] = spots ? spots[turn % spots.length] : SITES[build];
    const right = at === 2 ? build % 2 : at === 3 && x < 180;
    const more = spots ? Math.floor(turn / spots.length) * 9 : turn * 15;
    return [y, person(camper, i, at === 3 && !done ? "" : TOOLS[at], [x + (x < 180 ? more : -more), y], at === 0 || at === 2 ? !right : !right && at === 3)];
  }).sort(([a], [b]) => a - b).map(([, drawing]) => drawing).join("");
}

// --- Someone fishing, with their feet at 0 0 ---------------------------------------------

const ANGLER = `<path class="c-denim" d="M-6-2v-12H6v12H1v-6h-2v6z"/><path class="c-dark" d="M-7-3h6v3h-7q0-2 1-3zM1-3h6q2 1 2 3H1z"/><path class="c-red" d="M-8-11q-1-14 8-14t8 14z"/><path class="c-shade" d="M-8-11q-1-14 8-14-5 5-4 14z"/><path class="c-denim" d="M-6-13h12v3H-6zM-5-24h2.5l1 12H-5zM3-24h2l1 12H2z"/><path class="c-red c-edge" d="M1-21l12 4-1 4-12-3z"/><circle class="c-skin" cx="13" cy="-15" r="2.4"/><circle class="c-skin" cx="1" cy="-29" r="5.5"/><path class="c-wood" d="M-4-29q3 2 5 1 3-1 5 0 0 6-4 7-6-1-6-8z"/><circle class="c-skin" cx="6.5" cy="-29.5" r="1.5"/><circle class="c-dark" cx="4" cy="-30.5" r=".8"/><path class="c-straw" d="M-10-31h22q-2-3-5-3 0-7-6-7t-6 7q-3 0-5 3z"/><path class="c-red" d="M-5-35H7v2H-5z"/><path class="c-light" d="M-4-35q0-5 4-5-2 2-2 5z"/>`;
const ROWBOAT = `<path class="c-wood" d="M-26-9h62q-4 15-14 15h-34q-10 0-14-15z"/><path class="c-seam" d="M-24-4h58M-21 1h52"/><path class="c-shade" d="M-18 2h46q-3 4-6 4h-34q-4 0-6-4z"/><path class="c-plank" d="M-28-11h66v4h-66z"/><path class="c-light" d="M-28-11h66v1.5h-66z"/>`;

// --- The lake, cut open: 4 spots across and 3 depths down, 90 by 60 each --------------------

const BUBBLES = [[52, 226, 2], [128, 180, 1.6], [214, 236, 2.2], [306, 170, 1.6]];
const REEDS = [[141, 44], [148, 34], [155, 24], [162, 38], [168, 28], [174, 42], [134, 50]];
// Round stones on the lake's bed, each with light on top: [x, y, size].
const stones = (list) => list.map(([x, y, r]) => `<ellipse class="c-stone2" cx="${x}" cy="${y}" rx="${r}" ry="${r * 0.6}"/><ellipse class="c-light" cx="${x - r * 0.2}" cy="${y - r * 0.2}" rx="${r * 0.6}" ry="${r * 0.25}"/>`).join("");
// Water that darkens on the way down, and light that fades with it.
const water = (id) => `${fade(id, [0, "w1"], [0.45, "w2"], [1, "w3"])}${fade(`${id}r`, [0, "glint", 0.28], [1, "glint", 0])}`;
export const LAKE = svg("0 0 360 272", `
  <defs>${water("bob-lake")}${fade("bob-top", [0, "lake"], [1, "glint", 0.8])}<clipPath id="bob-line"><path d="M0 19H360V272H0Z"/></clipPath></defs>
  <path class="c-lake" d="M0 0H360V62H0Z"/><path fill="url(#bob-top)" opacity=".5" d="M0 0H360V62H0Z"/><path class="bob-glint" d="M96 14h26M196 10h30M150 34h22M300 12h34M190 48h18M84 28h12M250 26h16M108 50h16M268 40h10"/>
  <path fill="url(#bob-lake)" d="M0 60H360V272H0Z"/>
  <path fill="url(#bob-laker)" d="M40 60l-30 180h40l20-180zM96 60l-16 180h26l6-180zM150 60l-14 180h50l-6-180zM262 60l26 180h40l-36-180z"/>
  <path class="c-stone2" opacity=".6" d="M206 100l-6 60 6 40-12 56h84l-8-52 4-44-12-60z"/><path class="c-shade" d="M206 118l58-8 6 50-14 40 10 56h-26l-8-60 6-40z"/>
  <path class="c-stone" d="M200 74l8-20 12-4 6-14 16-4 10 12 2 10 12 4 6 22-4 20-16 14-20-4-18 6-12-18z"/><path class="c-stone2" d="M226 36l16-4-6 18 6 20-16 10 0-24zM254 54l12 4 6 22-4 20-12-14zM208 54l4 22-10 22-2-24z"/><path class="c-light" d="M220 50l6-14 16-4-6 6-8 4-2 10zM200 74l8-20 5-2-4 16zM254 54l12 4 2 8-8-5z"/><path class="c-shade" d="M202 98l12 18 18-6 20 4 16-14 2-10-14 8-18-4-18 6-14-8z"/><path class="c-seam" d="M232 62l6 10-4 12M214 82l8 6M256 84l6-6"/><path class="shop-moss" d="M203 66q3 6 6-6 3 5 6-7M243 34q3 8 5 3M262 58q2 7 5 2"/>
  <path class="c-sand" d="M282 62q8-16 40-17t38 6V272H346q-6-90-28-130t-36-80z"/><path class="c-shade" d="M282 62q18 34 36 80t28 130h8q-6-100-28-140T300 62z"/><path class="shop-roots" d="M334 60q-2 20-12 32M340 62q4 18-2 40 0 10 6 18M352 64q0 14 6 22"/>${stones([[334, 160, 6], [350, 190, 7], [344, 132, 4], [354, 236, 6]])}<path class="c-leaf" d="M284 58q12-14 40-14t36 6v6q-40-8-76 2z"/><path class="c-light" d="M290 53q12-9 34-9t36 6v2q-36-9-70 1z"/>${pines([[356, 48, 34], [336, 48, 46], [318, 47, 26]])}
  <path class="c-wood" d="M10 40h7v220h-7zM56 40h7v212h-7z"/><path class="c-light" d="M10 46h2v210h-2zM56 46h2v204h-2z"/><path class="c-shade" d="M14 46h3v214h-3zM60 46h3v206h-3z"/><path class="shop-moss" d="M11 66v14M14 64v22M58 64v18M61 66v10"/><path class="c-wood" d="M17 56l39 34v5L17 61z"/>
  <path class="c-plank" d="M0 38H76V46H0Z"/><path class="c-light" d="M0 38H76v2H0z"/><path class="c-shade" d="M0 46H72V50H0Z"/><path class="c-seam" d="M18 38v8M36 38v8M54 38v8M4 43h8M24 42h8M42 44h8M60 42h9"/>
  <path class="c-bed" opacity=".55" d="M84 256q22-40 32-104 6-48 22-54 24-6 40 4 12 50 28 154z"/><path class="c-light" opacity=".5" d="M116 152q6-48 22-54 24-6 40 4l1 5q-20-8-38-3-14 10-20 48z"/><path class="shop-reeds" d="${REEDS.map(([x, y]) => `M${x} 104Q${x + 2} 70 ${x} ${y}`).join("")}"/><path class="shop-blades" d="M144 102q-2-30-14-44M158 104q4-30 16-46M151 102q0-24-10-34M170 100q4-20 12-28"/><path class="c-wood" d="M153 18h4v14h-4zM166 22h4v14h-4zM146 28h4v13h-4zM172 36h4v11h-4z"/><path class="c-seam" d="M155 18v-5M168 22v-5M148 28v-4"/>
  <path class="c-leaf" d="M100 60a10 3 0 0 1 20-1l-9 1 8 1.5a10 3 0 0 1-19-1.5zM122 57a7 2 0 0 1 14 0 7 2 0 0 1-14 0z"/><path class="c-snow" d="M126 56l-2-4 4 2 1-4 2 4 4-2-3 4z"/>
  <path class="c-bed" d="M0 252Q40 238 84 250T176 246 268 252 360 240V273H0Z"/><path class="c-light" d="M0 252Q40 238 84 250T176 246 268 252 360 240v3Q310 252 268 255T176 249 84 253 0 256z"/><path class="c-shade" d="M0 264Q60 256 120 263T240 262 360 256V273H0Z"/>${stones([[36, 254, 6], [48, 256, 4], [168, 254, 5], [262, 258, 7], [276, 259, 4], [148, 257, 3], [98, 260, 4]])}
  <g class="shop-minnows"><path d="M108 212l8-3 6 3 4-3v6l-4-3-6 3zM122 222l8-3 6 3 4-3v6l-4-3-6 3zM100 224l7-2 5 2 3-2v5l-3-3-5 3z"/></g>
  <path class="shop-weed" d="M84 252q-6-14 0-26t-2-22M94 252q6-12 1-22M196 250q-6-12 0-24t-2-20M204 250q5-10 1-18M274 252q5-12 0-24M30 250q-4-10 0-18M188 250q-5-8-3-16M282 252q5-8 3-14"/><path class="shop-leaves" d="M83 238l-7-5M84 226l7-5M83 216l-6-5M96 242l6-4M195 238l-7-5M197 226l7-5M194 214l-6-4M206 242l6-4M276 242l6-4"/>
  <path class="c-dark" d="M118 254v-13h7v7q8 0 9 6z"/><path class="c-light" d="M118 241h7v2h-7z"/><path class="c-wood" d="M216 256l34-9 3 6-32 8z"/><ellipse class="c-plank" cx="251" cy="250" rx="2.5" ry="3.5"/><path class="c-seam" d="M224 256l18-5"/>
  ${BUBBLES.map(([x, y, r]) => `<circle class="shop-bubble" cx="${x}" cy="${y}" r="${r}"/>`).join("")}
  <path class="shop-surface" d="M0 61q15-4 30 0t30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0 30 0"/>
  <g class="shop-angler"><g class="boat">${ROWBOAT}</g>${ANGLER}<path class="shop-rod" d="M11-13L36-27"/></g>
  <g clip-path="url(#bob-line)"><g class="shop-rig"><path class="shop-line" d="M0 0V-260"/><path class="shop-hook" d="M0 0v7q0 5-4 5t-4-5"/><g class="shop-lure" transform="translate(-15 0) scale(.6)"></g></g></g>`);

// Where the angler stands at each spot, and where the hook hangs.
export const STAND = [[10, 38], [100, 57], [190, 57], [276, 57]];
export const hookAt = (spot, depth) => [STAND[spot][0] + 36, 80 + depth * 60];

// --- The fight, seen from the side ------------------------------------------------------------

export const FIGHT = svg("0 -24 360 234", `<defs>${water("bob-fight")}</defs>
  <path class="c-far" d="M0 14L50-6 90 8 150-14 210 10 270-10 320 6 360-4V30H0Z"/><path class="c-shade" d="M50-6L90 8 78 24 56 8zM150-14L210 10 190 26 158 6zM270-10L320 6 300 24 276 6z"/><path class="c-snow" d="M150-14l-14 5 6 3 6-4 5 6 5-5 6 1zM270-10l-12 4 6 3 5-3 5 5 4-5 4 1z"/>
  <path class="c-hill" d="M0 20Q60 4 130 18T270 16 360 12V34H0Z"/><path class="c-light" d="M0 20Q60 4 130 18T270 16 360 12v4Q310 18 270 20T130 22 0 24z"/>${pines([[108, 32, 20], [122, 32, 26], [204, 31, 18], [216, 32, 26], [230, 32, 34], [316, 32, 30], [330, 32, 24], [346, 33, 38]])}
  <path class="c-lake" d="M0 32H360V66H0Z"/><path class="c-shade" d="M116 33h12l-6 10zM222 33h16l-8 14zM308 33h16l-8 11zM336 33h20l-10 15z"/><path class="bob-glint" d="M130 44h30M210 52h40M286 42h20M160 56h16M330 56h20"/>
  <path fill="url(#bob-fight)" d="M0 64H360V210H0Z"/><path fill="url(#bob-fightr)" d="M130 64l-30 146h50l20-146zM200 64l-6 146h22l2-146zM270 64l20 146h44l-30-146z"/>
  <path class="c-wood" d="M8 66h9v144H8zM52 66h9v144h-9z"/><path class="c-light" d="M8 72h3v138H8zM52 72h3v138h-3z"/><path class="c-shade" d="M13 72h4v138h-4zM57 72h4v138h-4z"/><path class="shop-moss" d="M10 90v14M15 88v22M54 88v18M59 90v10"/>
  <path class="c-plank" d="M0 62H72V72H0Z"/><path class="c-light" d="M0 62H72v2H0z"/><path class="c-shade" d="M0 72H70V77H0Z"/><path class="c-seam" d="M20 62v10M40 62v10M58 62v10"/>
  <path class="c-bed" d="M0 198Q60 186 130 198T270 196 360 190V211H0Z"/><path class="c-light" d="M0 198Q60 186 130 198T270 196 360 190v3Q310 198 270 199T130 201 0 201z"/>${stones([[86, 200, 6], [150, 203, 5], [238, 203, 8], [252, 205, 4], [340, 200, 6]])}<path class="shop-weed" d="M108 198q-6-14 0-26M116 198q6-10 1-20M296 196q-6-14 0-28M304 196q6-10 1-20"/><path class="shop-leaves" d="M107 186l-7-5M108 176l6-5M119 188l6-4M295 184l-7-5M296 172l6-5"/>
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
