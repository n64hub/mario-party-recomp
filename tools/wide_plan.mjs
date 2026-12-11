// Prints a plan that plays the minigames it is given, by their overlays, and takes ten shots of each: what the
// Widescreen column of docs/minigames.md is read from.
//   node tools/wide_plan.mjs 0x0A 0x25 > plan.txt
// N64Recomp-browser's tools/frame_dump.mjs plays it on the Linux build, through tools/remote_frame_dump.sh, at the
// widest window the column speaks of, 32:9 (the shots are <overlay>-<seconds>.png):
//   tools/remote_frame_dump.sh <game dir> MarioPartyRecompiled marioparty.n64.us.1.0 <rom> plan.txt <out> \
//     --window 1704x480 --no-dump
// Computer players play all four. The log's peek before each shot gives the overlay the game was on: a short minigame's
// later shots can be of the scene after it. Where the picture ends short, N is twice the distance from the window's
// middle to that end, over the window's height. A scene that patches/widescreen.c holds at 4:3 or caps shows no more
// than that: to see where its picture ends, take it off its list in a build to look at.
//
// Each minigame is opened as a board opens it, by its instructions screen (0x6F, tools/survey.js's minigame()): a new
// save's way out of the village goes there instead of the rules' board, and from then on each minigame's way out does.
// The minigame's number (GwSystem's) and each player's side are set as the screen loads, since the game sets its own.
import fs from 'node:fs';

const { sections } = JSON.parse(fs.readFileSync(new URL('shader_plan.json', import.meta.url), 'utf8'));
// A minigame's overlay, its number and its players' sides, from the sections that record its shaders.
const minigames = sections.flatMap((s) => {
  const text = s.steps.map(String).join('\n');
  const open = text.match(/minigame\((0x\w+), ([\d, ]+)\)/);
  const plays = [...text.matchAll(/overlay\(\) === (0x\w+)/g)].pop();
  return open && plays ? [{ overlay: +plays[1], number: +open[1], sides: open[2].split(',').map(Number) }] : [];
});

const picked = process.argv.slice(2).map((arg) => {
  const minigame = minigames.find((m) => m.overlay === Number(arg));
  const known = minigames.map((m) => hex(m.overlay)).join(' ');
  if (!minigame) throw new Error(`${arg}: no minigame's overlay. They are: ${known}`);
  return minigame;
});
if (!picked.length) throw new Error('usage: node tools/wide_plan.mjs <overlay>... > plan.txt');

function hex(n) { return '0x' + (n >>> 0).toString(16).toUpperCase().padStart(2, '0'); }

// The overlay the game is on.
const OVERLAY = '0x800F09F4';
const plan = ['0 find survey 0x4D505254,0x53525659 90'];
let t = 0.5;
const line = (text) => plan.push(`${t.toFixed(2)} ${text}`);
const until = (overlay, seconds, key, every) =>
  line(`until ${OVERLAY} 0xFFFFFFFF ${hex(overlay)} ${seconds} ${key} 150 ${every}`);
// Word 8 is what asks, so it is written last.
const survey = (words) => {
  const offsets = Object.keys(words).map(Number).sort((a, b) => (a === 8) - (b === 8) || a - b);
  for (const at of offsets) line(`poke survey+${hex(at)} ${hex(words[at])}`);
};
// The next minigame is asked for early in this one, whose way out takes it, however soon it ends.
const shots = (m, next) => {
  const start = t;
  for (const seconds of [1, 2, 4, 6, 9, 12, 16, 20, 25, 30]) {
    t = start + seconds;
    line(`peek ${OVERLAY}`);
    line(`shot ${hex(m.overlay)}-${String(seconds).padStart(2, '0')}`);
    if (seconds === 4 && next) ask(next, -1);
  }
  t += 0.5;
};
const setUp = (m) => {
  m.sides.forEach((side, player) => line(`poke ${hex(0x800F32B0 + player * 0x30)} ${hex(side << 24)} 0xFF000000`));
  line(`poke 0x800ED5DC ${hex(m.number)} 0x0000FFFF`);
};
const ask = (m, from) => {
  if (from === -1) setUp(m);
  survey({ 0x0C: from, 0x10: 0x6F, 0x14: 0, 0x18: 0x94, 0x08: 1 });
};

until(0x69, 150, 'Enter', 2.5);
t += 3;
picked.forEach((m, i) => {
  if (i === 0) {
    ask(m, 0x3E);
    until(0x35, 90, 'Space', 1.5);
    for (let n = 0; n < 15; n++, t += 0.04) setUp(m);
  }
  until(0x6F, 300, 'Space', 1.5);
  t += 3;
  until(m.overlay, 60, 'Enter', 1.5);
  shots(m, picked[i + 1]);
});
line('end');
console.log(plan.join('\n'));
