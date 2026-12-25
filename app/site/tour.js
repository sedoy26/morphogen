// SPDX-License-Identifier: MPL-2.0
// The first five minutes: a guided start on the emulated FM-1 itself. Each step rings the control it is about and goes
// on by itself once you have used it. tools/site.py adds this file to the emulator's page (fm1-base's, unchanged);
// it shares that page's globals (knobs, buttons, keys, latched, syncButtons, send, node).
//
//   emu/?embed=1     only the FM-1 and the tour (the front page's frame)
//   emu/?scene=12    scene 12 once it is on
//   from the page around it (same origin): postMessage({ morphogen: { scene: 12 } })
"use strict";
(() => {
  const q = new URLSearchParams(location.search);
  if (q.has("embed")) { document.documentElement.classList.add("embed"); document.documentElement.dataset.theme = "dark"; }
  const E = PANEL_ENC, B = PANEL_BTN;
  const K = (l) => knobs[l], Bt = (l) => Object.values(buttons).find((b) => b.bit === B[l]);

  // ------------------------------------------------------------ what the player does, from what the page sends
  let running = false, mask = 0, keyWas = 0, step = -1, count = 0;
  const heldKeys = () => { let n = 0; for (const k of PANEL_WHITE_K) n += (keyWas >>> k) & 1; return n; };
  const plain = send;
  send = function (m) {
    plain(m);
    if (m.type === "buttons") {
      const down = m.mask & ~mask;
      mask = m.mask;
      if (down & (1 << B.PLAY) && !(mask & (1 << B.SEL))) running = !running;
      for (const [l, bit] of Object.entries(B)) if (down & (1 << bit)) did({ press: l });
    } else if (m.type === "keys") {
      const down = m.mask & ~keyWas;
      keyWas = m.mask;
      if (down) did({ white: PANEL_WHITE_K.some((k) => (down >>> k) & 1), black: PANEL_BLACK_K.some((k) => (down >>> k) & 1), held: heldKeys() });
    } else if (m.type === "enc") did({ turn: m.role, n: m.n });
  };

  // ------------------------------------------------------------ the steps
  const white = [0, 2, 4].map((i) => () => keys[PANEL_WHITE_K[i]]);
  const STEPS = [
    { title: "Start it", text: "Press PLAY. That is all it needs: it writes its own music from here.",
      ring: () => [Bt("PLAY")], done: (e) => e.press === "PLAY" || running },
    { title: "Listen", text: "Six voices drift apart, each at its own speed, then meet on the next chord. The picture follows them: drifting apart dives in, meeting rises out.",
      ring: () => [], wait: 12 },
    { title: "Play along", text: "Hold a white key, or a few (right-click keeps one down). Every key is in the scale, so none is wrong. The voices gather round what you hold.",
      ring: () => white.map((f) => f()), done: (e) => e.white },
    { title: "Go somewhere else", text: "Turn PRESETS: drag it up, or scroll on it. There are 24 scenes, from DUB TECHNO to GAMELAN. The new one starts at the next bar.",
      ring: () => [K("PRESETS")], done: (e) => e.turn === E.PRESETS },
    { title: "Hold them together", text: "Turn KNOB 1. On most scenes it is COHERENCE, how together the voices are: all the way up they lock into one chord, low down they wander.",
      ring: () => [K("KNOB1")], done: (e) => e.turn === E.KNOB1 },
    { title: "Add a texture", text: "Press FX four times, to WAVES, then turn KNOB 1: surf, solar wind, a pulsar, whistlers. KNOB 2 is how loud.",
      ring: () => [Bt("FX"), K("KNOB1")], enter: () => { count = 0; },
      done: (e) => { if (e.press === "FX") { count++; note(count < 4 ? `FX: ${count} of 4` : "Now turn KNOB 1."); } return count >= 4 && (e.turn === E.KNOB1 || e.turn === E.KNOB2); } },
    { title: "Change the picture", text: "Hold HOME and turn ALGORITHM. There are 29 worlds, all computed as you listen.",
      ring: () => [Bt("HOME"), K("ALGORITHM")], help: ["Hold HOME for me", () => { latched |= 1 << B.HOME; syncButtons(); }],
      leave: () => { if (latched & (1 << B.HOME)) { latched &= ~(1 << B.HOME); syncButtons(); } },
      done: (e) => e.turn === E.ALGORITHM && (mask & (1 << B.HOME)) },
    { title: "Bend it", text: "Hold a black key. Each one bends the music while it is down: double speed, reverse, freeze, everything into the echo.",
      ring: () => [2, 3, 4, 9].map((i) => keys[PANEL_BLACK_K[i]]), done: (e) => e.black },
  ];

  // ------------------------------------------------------------ the card
  const css = document.createElement("style");
  css.textContent = `
.tour { margin: 1rem 0 0; padding: .9rem 1.1rem 1rem; background: var(--card); border: 1px solid var(--rule); border-radius: 14px; min-height: 8.6rem; }
.tour h2 { font: 600 1.25rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0; }
.tour p { margin: .25rem 0 .7rem; max-width: 62ch; }
.tour .top { display: flex; align-items: baseline; justify-content: space-between; gap: 1rem; }
.tour .top span { color: var(--muted); font-size: .9rem; font-variant-numeric: tabular-nums; white-space: nowrap; }
.tour .row { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem .7rem; }
.tour button, .tour a.go { font: inherit; color: var(--ink); background: transparent; border: 1px solid var(--muted); border-radius: 8px; padding: .3em .9em; min-height: 2.4em; cursor: pointer; text-decoration: none; box-sizing: border-box; display: inline-flex; align-items: center; }
.tour button.main, .tour a.go.main { background: var(--ink); color: var(--ground); border-color: var(--ink); }
.tour .note { color: var(--accent); font-weight: 600; }
.hit.ring::after { content: ""; position: absolute; inset: -7px; border-radius: inherit; border: 3px solid #ffb347; animation: ring 1.4s ease-in-out infinite; pointer-events: none; }
@keyframes ring { 50% { opacity: .25; transform: scale(1.07); } }
@media (prefers-reduced-motion: reduce) { .hit.ring::after { animation: none; } }
.embed body { padding: 0; background: transparent; }
.embed body > header, .embed .speak, .embed #session, .embed #reset, .embed .cpu, .embed .bar .keys { display: none; }
.embed .bar { margin-top: .6rem; }
.embed main { max-width: none; }`;
  document.head.append(css);
  const el = (t, c, x) => { const e = document.createElement(t); if (c) e.className = c; if (x) e.textContent = x; return e; };
  const card = el("section", "tour");
  card.setAttribute("aria-label", "The first five minutes");
  document.querySelector(".devicebox").after(card);
  let ringed = [], timer = 0, noteEl = null;
  const note = (t) => { if (noteEl) noteEl.textContent = t; };
  const tell = () => { if (parent !== window) parent.postMessage({ morphogenHeight: Math.ceil(document.querySelector("main").getBoundingClientRect().height) + 8 }, location.origin); };
  function ring(cs) {
    for (const c of ringed) c.hit.classList.remove("ring");
    ringed = cs;
    for (const c of ringed) c.hit.classList.add("ring");
  }
  function draw(title, text, at, btns) {
    const top = el("div", "top"), h = el("h2", "", title), row = el("div", "row"), body = el("div");
    top.append(h);
    if (at) top.append(el("span", "", at));
    noteEl = el("span", "note");
    noteEl.setAttribute("role", "status");
    for (const [t, f, c] of btns) {
      const b = typeof f === "string" ? el("a", "go " + (c || ""), t) : el("button", c || "", t);
      if (typeof f === "string") { b.href = f; b.target = "_top"; } else { b.type = "button"; b.addEventListener("click", f); }
      row.append(b);
    }
    row.append(noteEl);
    body.setAttribute("aria-live", "polite");
    body.append(top, el("p", "", text));
    card.replaceChildren(body, row);
    tell();
  }
  function go(n) {
    clearTimeout(timer);
    const was = STEPS[step];
    if (was && was.leave) was.leave();
    step = n;
    const s = STEPS[n];
    if (!s) { finish(); return; }
    if (s.enter) s.enter();
    ring(s.ring());
    const next = ["Next", () => go(n + 1)];
    draw(s.title, s.text, `${n + 1} of ${STEPS.length}`, [...(s.help ? [[s.help[0], s.help[1], "main"]] : []), next, ["Stop the tour", stop]]);
    if (s.wait) timer = setTimeout(() => go(n + 1), s.wait * 1000);
    else if (n === 0 && running) go(1);
  }
  let moving = 0;
  function did(e) {
    const s = STEPS[step], n = step;
    if (!s || !s.done || moving || !s.done(e)) return;
    moving = 1;
    ring([]);
    note("That's it.");
    timer = setTimeout(() => { moving = 0; if (step === n) go(n + 1); }, 2600);     // (time to hear what it did)
  }
  function stop() {
    const was = STEPS[step];
    if (was && was.leave) was.leave();
    clearTimeout(timer);
    moving = 0;
    step = -1;
    ring([]);
    draw("It's yours", "Every knob and button works as on the FM-1.", "", [["Start the tour", () => go(0)], ["Manual", "../manual/"]]);
  }
  function finish() {
    step = -1;
    ring([]);
    draw("You know your way round", "The rest is turning things and listening. SAVE keeps what you make.", "",
         [["Put it on an FM-1", "../install/", "main"], ["Read the manual", "../manual/"], ["Again", () => go(0)]]);
  }

  // ------------------------------------------------------------ a scene, from outside
  let want = parseInt(q.get("scene"), 10) || 0;
  async function scene(n) {
    if (!(n >= 1 && n <= 24)) return;
    if (!node) { want = n; return; }
    const { toDevice } = await import("./parts/midi.js");
    for (let ch = 0; ch < 16; ch++) toDevice([0xC0 | ch, n - 1]);        // (whichever channel SETUP has it on)
    if (!running) { holdDown("tour", "btn", B.PLAY); setTimeout(() => letGo("tour"), 80); }
  }
  addEventListener("message", (e) => {
    if (e.origin !== location.origin || !e.data || !e.data.morphogen) return;
    scene(e.data.morphogen.scene | 0);
  });

  // ------------------------------------------------------------ on
  draw("Your first five minutes", "Switch it on. Eight short steps show you what it does, on the instrument itself.", "", []);
  new MutationObserver(() => {
    if (!$("start").hidden) return;
    if (parent !== window) parent.postMessage({ morphogenOn: true }, location.origin);
    if (want) scene(want);
    go(0);
  }).observe($("start"), { attributes: true, attributeFilter: ["hidden"] });
  addEventListener("resize", tell);
  tell();
})();
