// SPDX-License-Identifier: MPL-2.0
// MORPHOGEN in fm1-base's browser emulator (app/build/emu, built with --web), under node: the wasm boots, PLAY sounds,
// every scene plays and draws, an MPC's clock is followed, a save comes back on the next load. No browser, no audio.
//   node tests/emu_test.mjs [app/build/emu]
import { startEmu, check, done } from "../base/tests/emu_harness.mjs";
import { writeFileSync, readFileSync, mkdirSync } from "node:fs";
import { execFileSync } from "node:child_process";

const B = { FX: 0, SEL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11 };
const E = { SELECT: 0, ALGO: 1, PRESET: 2, K1: 3 };
const dir = process.argv[2] || "app/build/emu";
const reload = process.argv[3];             // a store saved by the first run: this run starts from it (a node process
                                            // takes one emulator: the worklet registers itself once)
if (reload) {
  const store = Object.fromEntries(Object.entries(JSON.parse(readFileSync(reload, "utf8")))
    .map(([o, b]) => [o, Uint8Array.from(Buffer.from(b, "base64"))]));
  const again = await startEmu(dir, { store });
  again.run(1000);
  again.send({ type: "buttons", mask: 1 << B.PLAY });
  again.run(40);
  again.send({ type: "buttons", mask: 0 });
  again.run(2000);
  const s2 = again.record(2000);
  let a = 0;
  for (const v of s2) a += v * v;
  check(Math.sqrt(a / s2.length) > 0.005, "a new start from the saved store plays");
  done();
  process.exit(0);
}
const emu = await startEmu(dir);
const tap = (b) => { emu.send({ type: "buttons", mask: 1 << b }); emu.run(40); emu.send({ type: "buttons", mask: 0 }); emu.run(40); };
const midi = (d) => emu.send({ type: "app", part: "midi", data: Uint8Array.from(d) });
const rms = (ms) => { const s = emu.record(ms); let a = 0; for (const v of s) a += v * v; return Math.sqrt(a / s.length); };
const frame = () => { const f = emu.take("frame"); return f.reverse().find((m) => m.fb); };

emu.run(1000);
check(!!frame(), "boots and draws");
const quiet = emu.run(300);
check(quiet < 1e-4, `silent while stopped (peak ${quiet.toExponential(2)})`);

tap(B.PLAY);
emu.run(1000);
const lit = emu.take("frame").pop();
check(lit && (lit.buttons >> B.PLAY & 1), "PLAY lit while running");
for (let s = 0; s < 8; s++) {
  const r = rms(3000);
  const peak = emu.run(500);
  const fb = frame();
  check(r > 0.005 && peak < 1.0 && Number.isFinite(r), `scene ${s + 1}: plays (rms ${r.toFixed(3)}, peak ${peak.toFixed(3)})`);
  check(!!fb, `scene ${s + 1}: draws`);
  if (s === 7 && fb) {                      // a PNG-free dump of the last frame: RGB565 raw, for a look
    mkdirSync("tests/out", { recursive: true });
    writeFileSync("tests/out/emu-scene8.rgb565", Buffer.from(fb.fb.buffer));
  }
  emu.send({ type: "enc", role: E.PRESET, n: 1 });
  emu.run(2500);                            // queued to the next bar
}
const playing = emu.run(1500);
tap(B.PLAY);
emu.run(2500);                              // (an echo and a hall that are heard ring a little longer)
const stopped = emu.run(1500);
check(stopped < 0.2 * playing, `PLAY stops; the tails fade (peak ${stopped.toFixed(4)}, of ${playing.toFixed(3)})`);

// an MPC: Start, clock at 120 BPM, Stop
midi([0xfa]);
for (let i = 0; i < 96 * 2; i++) { midi([0xf8]); emu.run(1000 / 48); }
const synced = emu.take("frame").pop();
check(synced && (synced.buttons >> B.PLAY & 1), "a Start and the clock run it (PLAY lit)");
midi([0xfc]);
emu.run(300);
check(!(emu.take("frame").pop().buttons >> B.PLAY & 1), "Stop stops it");

// a save while stopped, then a new emulator with that store
emu.send({ type: "enc", role: E.K1, n: 5 });
emu.run(200);
tap(B.SAVE);
emu.run(500);
const st = emu.msgs.filter((m) => m.store).pop();
check(st && st.store[0] && st.store[0].length > 2000, `SAVE writes the session (${st && st.store[0] ? st.store[0].length : 0} B)`);
if (st) {
  mkdirSync("tests/out", { recursive: true });
  writeFileSync("tests/out/emu-store.json", JSON.stringify(Object.fromEntries(
    Object.entries(st.store).map(([o, b]) => [o, Buffer.from(b).toString("base64")]))));
  const out = execFileSync(process.execPath, [process.argv[1], dir, "tests/out/emu-store.json"], { encoding: "utf8" });
  process.stdout.write(out);
  check(!/FAIL/.test(out), "the reload run passed");
}
done();
