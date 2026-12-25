// SPDX-License-Identifier: MPL-2.0
// The picture never holds up the sound, in fm1-base's browser emulator under node: every visual world, 10 s of
// keys played, each 128-frame audio quantum timed (the browser asks for one every 2.9 ms; a quantum that takes
// longer is a gap in the sound). No browser, no audio.
//   node tests/emu_vis_test.mjs [app/build/emu] [first world] [last world]
import { startEmu, check, done } from "../base/tests/emu_harness.mjs";

const B = { HOME: 6, PLAY: 10 };
const ALGO = 1;
const dir = process.argv[2] || "app/build/emu";
const emu = await startEmu(dir);
const tap = (b) => { emu.send({ type: "buttons", mask: 1 << b }); emu.run(40); emu.send({ type: "buttons", mask: 0 }); emu.run(40); };
const hello = () => emu.send({ type: "sysex", bytes: [0x7D, 0x53, 0x52, 0x01, 0x01] });
const said = () => emu.take("frame").filter((m) => m.said).map((m) => Buffer.from(m.said).toString("latin1"))
  .join(" ").replace(/[^\x20-\x7e]+/g, " ");
const W = [0, 2, 4, 7, 9, 12, 14, 16, 19, 21, 23, 24];

emu.run(500);
hello();
emu.run(500);
tap(B.PLAY);
emu.run(1000);
said();
let world = 0, names = [];
const fps = [], soft = [];
// how much of a picture is a smaller one scaled up: of the pixels at odd x, even y between two that differ, the share
// that are just the two's mean (each channel to a step or two). A picture scaled up from 120 x 90: nearly all
const softness = (fb) => {
  const ch = (v) => { v = (v >> 8 | v << 8) & 0xffff; return [v >> 11, v >> 5 & 63, v & 31]; };
  let n = 0, mean = 0;
  for (let y = 24; y < 196; y += 2) for (let x = 1; x < 238; x += 2) {
    const a = ch(fb[y * 240 + x - 1]), m = ch(fb[y * 240 + x]), b = ch(fb[y * 240 + x + 1]);
    if (Math.max(2 * Math.abs(a[0] - b[0]), Math.abs(a[1] - b[1]), 2 * Math.abs(a[2] - b[2])) < 12) continue;
    n++;
    if ([0, 1, 2].every((i) => Math.abs(m[i] - (a[i] + b[i]) / 2) <= (i === 1 ? 2 : 1))) mean++;
  }
  return n < 100 ? 0 : mean / n;
};
const first = +(process.argv[3] || 0), last = process.argv[4] !== undefined ? +process.argv[4] : 99;
for (let w = 0; w <= last; w++) {
  {                                                // HOME + ALGORITHM: the next world
    hello();
    emu.run(100);
    said();
    emu.send({ type: "buttons", mask: 1 << B.HOME });
    emu.run(40);
    emu.send({ type: "enc", role: ALGO, n: 1 });
    emu.run(100);
    emu.send({ type: "buttons", mask: 0 });
    emu.run(100);
    const s = said();
    const m = s.match(/WORLD\s+([A-Z ]+?)(?:\s{2,}|$|\s[^A-Z])/);
    const name = m ? m[1].trim() : "?";
    if (names.includes(name)) break;               // round again: every world seen
    names.push(name);
  }
  if (w < first) continue;
  // a noodle of 14 notes, each quantum timed; the worst but one (one quantum may meet the computer's own hiccup: a
  // collection, another program) and the 99th percentile (1.3 ms: the Julia sets and the like, 15 pictures a second,
  // cost ~1.2 ms) under the 2.9 ms a quantum lasts, with room. A world over
  // is measured once more: an overrun of the picture's own comes again, the computer's hiccups don't.
  const measure = (try_) => {
    let seed = 3 + w + 100 * try_, k = 5;
    const rnd = () => (seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296;
    const times = [];
    const q = (n) => { for (let i = 0; i < n; i++) { const a = performance.now(); emu.quantum(); times.push(performance.now() - a); } };
    for (let s = 0; s < 14; s++) {
      k = Math.max(0, Math.min(11, k + Math.round((rnd() - .5) * 6)));
      emu.send({ type: "keys", mask: 1 << W[k] }); q(Math.floor(44100 * .4 / 128));
      emu.send({ type: "keys", mask: 0 }); q(Math.floor(44100 * .3 / 128));
    }
    times.sort((a, b) => a - b);
    return { max: times[times.length - 2], p99: times[Math.floor(times.length * .99)] };
  };
  let r = measure(0), again = "";
  if (!(r.max <= 2.6 && r.p99 <= 1.3)) {
    again = ` (first try ${r.max.toFixed(2)} / ${r.p99.toFixed(2)} ms)`;
    r = measure(1);
  }
  const { max, p99 } = r;
  // pictures a second: a strip of 12 rows changes once a picture; three of them (a curve may not reach the last one),
  // the busiest; 2 s of the page's time
  emu.take("frame");
  {
    const from = [32, 104, 188], last = ["", "", ""], pics = [0, 0, 0];
    let fb = null;
    for (let i = 0; i < 2000 / 10; i++) {
      emu.run(10);
      for (const f of emu.take("frame")) {
        if (!f.fb) continue;
        fb = f.fb;
        from.forEach((y, n) => {
          let h = 0;
          for (let k = y * 240; k < (y + 12) * 240; k += 7) h = (h * 31 + f.fb[k]) | 0;
          const key = String(h);
          if (key !== last[n]) pics[n]++, last[n] = key;
        });
      }
    }
    fps.push([w, names[names.length - 1], Math.max(...pics) / 2]);
    soft.push([w, names[names.length - 1], fb ? softness(fb) : 1]);
  }
  check(max <= 2.6 && p99 <= 1.3, `world ${w} ${names[names.length - 1]}: quantum worst ${max.toFixed(2)} ms, p99 ${p99.toFixed(2)} ms${again}`);
  world = w;
}
if (last === 99) check(names.length >= 28, `worlds stepped through: ${names.length}`);
// at least 15 pictures a second, every world (the spec)
for (const [w, name, n] of fps) check(n >= 15, `world ${w} ${name}: ${n.toFixed(1)} pictures a second`);
// its own detail at the screen's resolution, every world (scaled up from 120 x 90: 100 %; PHYSARUM's trails
// and REACTION's cells are soft of themselves: they live on grids of 120 x 90 and 80 x 60)
for (const [w, name, s] of soft) check(s <= .8 || name === "PHYSARUM" || name === "REACTION", `world ${w} ${name}: ${(s * 100).toFixed(0)}% of its edges blended`);
done();
