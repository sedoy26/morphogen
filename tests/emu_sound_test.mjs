// SPDX-License-Identifier: MPL-2.0
// The new timbres and the illusions through the FM-1's own controls, in fm1-base's browser emulator under node: the
// TIMBRE page (EDIT on the ensemble) steps through all sixteen, each named and sounding; the FX button reaches the
// ILLUSION pages, each control named, the ensemble sounding with all of them up; the sound fabric's pages (SENDS,
// KEYS, PULSE, FIGURE, PHRASES) and ARP reached and named, the sound running throughout. No browser, no audio.
//   node tests/emu_sound_test.mjs [app/build/emu]
import { startEmu, check, done } from "../base/tests/emu_harness.mjs";

const B = { FX: 0, ENV: 2, EDIT: 4, ARP: 8, SEQ: 9, PLAY: 10 };
const K1 = 3;
const dir = process.argv[2] || "app/build/emu";
const emu = await startEmu(dir);
const tap = (b) => { emu.send({ type: "buttons", mask: 1 << b }); emu.run(40); emu.send({ type: "buttons", mask: 0 }); emu.run(40); };
const hello = () => emu.send({ type: "sysex", bytes: [0x7D, 0x53, 0x52, 0x01, 0x01] }); // a screen reader's HELLO
const said = () => emu.take("frame").filter((m) => m.said).map((m) => Buffer.from(m.said).toString("latin1"))
  .join(" ").replace(/[^\x20-\x7e]+/g, " ");
const listen = (ms) => {
  const s = emu.record(ms);
  let a = 0, bad = 0;
  for (const v of s) { a += v * v; if (!Number.isFinite(v)) bad++; }
  return { rms: Math.sqrt(a / s.length), bad };
};

emu.run(500);
hello();                                       // the app says what it does to a screen reader (it lets go of a silent one)
emu.run(500);
tap(B.PLAY);
emu.run(2000);
said();
tap(B.EDIT);                                   // scene 1 focuses its ensemble: EDIT is the TIMBRE page
emu.run(200);
const NAMES = ["CHOIR", "GLASS", "ORGAN", "BOWED", "VAPOR", "SHIMMER", "REED", "ABYSS",
               "GRAIN", "STRING", "TUBE", "TABLE", "PARTIALS", "XENAKIS", "FOLD", "FM6"];
for (let t = 1; t < 16; t++) {
  hello();
  emu.run(100);
  said();
  emu.send({ type: "enc", role: K1, n: 1 });
  emu.run(300);
  const s = said();
  const l = listen(2500);
  check(s.includes("TIMBRE") && s.includes(NAMES[t]) && l.rms > 0.003 && !l.bad,
        `TIMBRE ${NAMES[t]}: named, sounds (rms ${l.rms.toFixed(4)})`);
}
hello();
emu.run(100);
said();
emu.send({ type: "enc", role: K1, n: 1 });     // past the last: stays FM6
emu.run(300);
check(said().includes("FM6"), "TIMBRE stops at FM6");

for (let k = 0; k < 5; k++) tap(B.FX);         // FX, HALL, ECHO, WAVES, ILLUSION
const names = [["HAAS", "TARTINI", "DEUTSCH", "DOPPLER"], ["WAVES", "DENSITY", "TENSION", "SPREAD"]];
for (let page = 0; page < 2; page++) {
  if (page) tap(B.FX);
  for (let k = 0; k < 4; k++) {
    hello();
    emu.run(100);
    said();
    emu.send({ type: "enc", role: K1 + k, n: 50 });
    emu.run(300);
    const s = said();
    check(s.includes(names[page][k]) && s.includes("100"), `${names[page][k]}: on the ILLUSION${page ? " 2" : ""} page, up to 100`);
  }
}
const l = listen(6000);
check(l.rms > 0.003 && !l.bad, `all the illusions up, FM6: sounds, finite (rms ${l.rms.toFixed(4)})`);

// the sound fabric's pages: each reached by its button, its first control named as it turns
const fabric = [[[B.FX], 0, "PULSE ECHO"], [[B.ENV, B.ENV], 0, "ATTACK"], [[B.SEQ], 1, "NOTES"],
                [[B.SEQ], 0, "DOWN"], [[B.SEQ], 0, "OFTEN"]];
const PAGE = ["SENDS", "KEYS", "PULSE", "FIGURE", "PHRASES"];
for (let i = 0; i < fabric.length; i++) {
  const [buttons, k, word] = fabric[i];
  for (const b of buttons) tap(b);
  hello();
  emu.run(100);
  said();
  emu.send({ type: "enc", role: K1 + k, n: 1 });
  emu.run(300);
  const s = said();
  const m = listen(1500);
  check(s.includes(word) && m.rms > 0.003 && !m.bad, `${PAGE[i]}: reached, "${word}" said, sounding (rms ${m.rms.toFixed(4)})`);
}
hello();
emu.run(100);
said();
tap(B.ARP);
emu.run(300);
check(/ARP\s+ON/.test(said()), "ARP: says ARP ON");
const a = listen(3000);
check(a.rms > 0.003 && !a.bad, `after paging: still sounding, finite (rms ${a.rms.toFixed(4)})`);
done();
