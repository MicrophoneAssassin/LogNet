// Who meets whom in the woods: the enemies, in the order of kKindList in
// core/games/dungeon_tables.h, and the three classes. Each brings its own colors
// (a body, b lighter, c detail), except in Night Mode; see dungeon.css.

import { picture } from "./art.js";

const eyes = (x1, x2, y, r = 2.6) => `<g class="glow"><circle cx="${x1}" cy="${y}" r="${r}"/><circle cx="${x2}" cy="${y}" r="${r}"/></g>`;
const bat = (x, y, s) => `<g transform="translate(${x} ${y}) scale(${s})"><path class="a" d="M0-6l3-5 2 5q12-10 24-4-8 2-8 9-6-3-9 3-5-2-8 6H-4q-3-8-8-6-3-6-9-3 0-7-8-9 12-6 24 4l2-5z"/>${eyes(-2.5, 2.5, -1, 1.4)}</g>`;

// [body, lighter, detail, drawing], in a box of 80 by 70.
const BEASTS = [
  ["#6f7a86", "#c9d0d4", "#23272c", `<path class="a" d="M13 6l15 14h24L67 6l3 32-13 18-17 11-17-11-13-18z"/><path class="b" d="M22 40l18-8 18 8-9 16-9 6-9-6z"/><path class="c" d="M33 43h14l-7 7zM18 13l7 9-6 6zM62 13l-7 9 6 6z"/><path class="line" d="M40 50v6m-8 0q8 5 16 0"/><path class="glow" d="M21 31l13 4-9 4zM59 31l-13 4 9 4z"/>`],
  ["#4b3a4f", "#7d6385", "#d9443a", `<path class="leg" d="M28 34L12 18 4 34M27 40L8 36 3 52M28 46L12 52l-3 14M32 50L24 60l1 8M52 34l16-16 8 16M53 40l19-4 5 16M52 46l16 6 3 14M48 50l8 10-1 8"/><ellipse class="a" cx="40" cy="28" rx="17" ry="16"/><path class="c" d="M35 18h10l-4 8 4 8H35l4-8z"/><ellipse class="b" cx="40" cy="48" rx="11" ry="9"/>${eyes(36, 44, 47)}${eyes(32, 48, 44, 1.5)}`],
  ["#d8d2bd", "#f3eedd", "#2b2723", `<path class="b" d="M10 54l8-3 44 13-1 5-6-1L12 58zM70 54l-8-3-44 13 1 5 6-1 43-10z"/><path class="a" d="M18 26a22 20 0 0 1 44 0q0 10-7 15l-2 13H27l-2-13q-7-5-7-15z"/><path class="c" d="M25 26q8-6 12 1-1 9-8 8-5-2-4-9zM55 26q-8-6-12 1 1 9 8 8 5-2 4-9zM37 42l3-6 3 6z"/><path class="line" d="M33 47v7M40 47v7M47 47v7"/>${eyes(31, 49, 29, 2)}`],
  ["#5f7d3a", "#b6c27a", "#27331a", `<path class="a" d="M8 66q-6-10 4-18 2-20 14-24 1-12 10-12 7 0 8 8h-8 8q1-8 8-8 9 0 10 12 12 4 14 24 10 8 4 18z"/><path class="b" d="M20 66q-4-16 20-18 24 2 20 18z"/><circle class="b" cx="30" cy="21" r="6"/><circle class="b" cx="52" cy="21" r="6"/><path class="c" d="M26 20h9v3h-9zM48 20h9v3h-9zM17 38a2 2 0 1 0 4 0 2 2 0 0 0-4 0M62 36a2 2 0 1 0 4 0 2 2 0 0 0-4 0M58 50a2 2 0 1 0 4 0 2 2 0 0 0-4 0"/><path class="line" d="M18 42q22 12 46 0"/>`],
  ["#63c7c0", "#d6fff4", "#1d5a5e", `<path class="a" opacity=".45" d="M40 2q4 14 16 22 14 12 6 28-8 16-22 16T18 52q-7-15 6-26Q38 16 40 2z"/><path class="a" d="M42 14q0 10 9 17 10 9 5 20-5 10-16 10T24 50q-4-10 5-18 11-8 13-18z"/><path class="b" d="M41 32q1 6 6 9 4 5 1 10-3 5-8 5t-8-5q-2-6 3-9 5-4 6-10z"/><circle class="c" cx="35" cy="46" r="2.6"/><circle class="c" cx="45" cy="46" r="2.6"/>`],
  ["#6c4a2c", "#d9a67c", "#2e2016", `<path class="a" d="M12 70q2-20 28-20t28 20z"/><path class="b" d="M27 26h26v14q-3 12-13 12T27 40z"/><path class="c" d="M27 36q4 6 13 4 9 2 13-4v8q-4 12-13 12T27 44z"/><path class="a" d="M10 26q12-4 16-4l3-14q11-6 22 0l3 14q4 0 16 4-14 7-30 7t-30-7z"/><path class="c" d="M27 18h26l1 5H26z"/>${eyes(35, 45, 33, 1.8)}<path class="line" d="M66 30q14 18 0 38M66 30v38"/>`],
  ["#39405c", "#69739a", "#12141f", `<path class="a" d="M40 3q22 2 23 28l6 36-9-6-7 8-7-8-6 8-7-8-7 8-6-8-9 6 6-36Q18 5 40 3z"/><path class="c" d="M40 13q14 2 14 18 0 14-14 14T26 31q0-16 14-18z"/><path class="b" d="M12 44l9-5 3 6-9 6zM68 44l-9-5-3 6 9 6z"/><path class="glow" d="M30 27l8 4-7 3zM50 27l-8 4 7 3z"/>`],
  ["#6e4a38", "#b07f68", "#f2ead2", `<path class="a" d="M8 12l16 6q16-9 32 0l16-6-7 18q5 14-4 24-8 12-21 12t-21-12q-9-10-4-24z"/><path class="line" d="M34 8l2 9M40 6v10M46 8l-2 9"/><ellipse class="b" cx="40" cy="48" rx="14" ry="10"/><path class="hole" d="M33 45h4v7h-4zM43 45h4v7h-4z"/><path class="c" d="M24 58q-8-4-7-18 5 9 11 11zM56 58q8-4 7-18-5 9-11 11z"/>${eyes(28, 52, 32)}`],
  ["#54445f", "#8a7698", "#201824", `${bat(27, 22, 0.95)}${bat(56, 38, 0.8)}${bat(28, 56, 0.85)}`],
  ["#4a3a63", "#a9b98a", "#24192f", `<path class="hair" d="M22 32q-8 18-4 32h44q4-14-4-32z"/><path class="b" d="M27 30h26q2 14-3 22l-10 12-10-12q-5-8-3-22z"/><path class="b" d="M38 42l-3 9 8-2z"/><path class="line" d="M33 57q7-3 13 0"/><path class="a" d="M6 34q16-6 20-6 4-18 22-26-3 8 2 12 3 6 4 14 6 0 20 6-34 8-68 0z"/><path class="c" d="M26 26q14 4 28 0v4q-14 4-28 0z"/>${eyes(34, 46, 39, 2)}`],
  ["#3c2c24", "#6f5444", "#f4edd6", `<path class="twig" d="M20 18L10 4M15 11L6 12M60 18L70 4M65 11l9 1M26 12l-3-11M54 12l3-11"/><circle class="a" cx="17" cy="21" r="10"/><circle class="a" cx="63" cy="21" r="10"/><circle class="b" cx="17" cy="21" r="5"/><circle class="b" cx="63" cy="21" r="5"/><path class="a" d="M12 36Q14 10 40 10t28 26q2 32-28 32T12 36z"/><path class="b" d="M25 42q15-12 30 0 3 22-15 23-18-1-15-23z"/><path class="hole" d="M33 40h14l-7 7zM28 51h24q-2 13-12 13T28 51z"/><path class="c" d="M30 51h5l-2 6zM45 51h5l-3 6zM34 63l2-5 2 6zM46 63l-2-5-2 6z"/><path class="hole" d="M22 26h12v9H22zM46 26h12v9H46z"/>${eyes(28, 52, 31, 3)}`],
];

const colored = ([a, b, c, inside]) => `<g style="--a:${a};--b:${b};--c:${c}">${inside}</g>`;
export const beast = (kind) => picture("beast", "0 0 80 70", colored(BEASTS[kind]));

// The classes, in a box of 48: fighter, scout and mage.
const FACES = [
  ["#8f9aa3", "#c9d1d6", "#b23a24", `<path class="c" d="M22 2q12-2 16 10-8-4-14 0z"/><path class="a" d="M9 24Q9 8 24 8t15 16v12L30 44H18L9 36z"/><path class="hole" d="M13 22h22v6h-8v12h-6V28h-8z"/><path class="b" d="M9 20Q10 8 24 8v4q-10 0-11 8z"/>`],
  ["#3f7048", "#e0aa80", "#d9a13a", `<path class="c" d="M33 12Q46 4 45 1 34 1 29 9z"/><path class="a" d="M24 4q17 2 17 24l4 16H3l4-16Q7 6 24 4z"/><path class="b" d="M24 14q10 1 10 13 0 11-10 12-10-1-10-12 0-12 10-13z"/><path class="hole" d="M18 25h4v3h-4zM26 25h4v3h-4z"/><path class="line" d="M20 33q4 2 8 0"/>`],
  ["#4456a0", "#ecd0ae", "#f3d25a", `<path class="hair" d="M13 24h22l-2 14-9 9-9-9z"/><path class="b" d="M15 22h18v8q-3 6-9 6t-9-6z"/><path class="hole" d="M19 25h3v3h-3zM26 25h3v3h-3z"/><path class="a" d="M2 24q8-4 11-4Q15 6 28 1q-1 6 2 9l5 10q3 0 11 4-22 6-44 0z"/><path class="c" d="M23 8l1.5 3.4 3.6.3-2.8 2.4 1 3.6-3.3-2-3.2 2 1-3.6-2.8-2.4 3.6-.3z"/>`],
];
export const face = (cls) => picture("beast face", "0 0 48 48", colored(FACES[cls]));

// The path through the woods, behind whatever is on it.
export const WOODS = `<svg viewBox="0 0 360 220" preserveAspectRatio="xMidYMax slice" aria-hidden="true">
  <path class="w-far" d="M0 0h16l-3 150H0zM42 0h13l4 150H40zM96 0h12l-2 150H94zM150 0h9l2 140h-12zM204 0h10l-3 140h-9zM252 0h12l3 150h-14zM306 0h13l-3 150h-12zM344 0h16v150h-12z"/>
  <path class="w-ground" d="M0 146q90-14 180-10t180 8v76H0z"/><path class="w-path" d="M160 136h40q8 40 90 84H60q88-42 100-84z"/>
  <path class="w-near" d="M0 0h34q-8 60-4 110l12 60H0zM30 40l34-26 4 5-38 36zM360 0h-32q7 60 2 112l-14 58h44zM330 52l-36-22 3-5 35 14z"/>
</svg>`;
