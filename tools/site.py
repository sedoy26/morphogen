#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""MORPHOGEN's site: fm1-base's (tools/make_site.py: the installer, the manual, the emulator), with the front page
(app/site/index.html), the cheat sheet and the guided tour in the emulator (app/site/tour.js) put in.

  tools/site.py PACKAGE VERSION OUT_DIR      (the package: tools/build.py app --release VERSION; the emulator: --web)
  python3 -m http.server -d OUT_DIR          then http://localhost:8000"""
import html
import re
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from media import slug, worlds  # noqa: E402

SCENES = [
    "A slow choir over a sixteen-bar journey", "Organ lines that answer each other", "Glass in sixth tones, always changing",
    "A shimmer that climbs for minutes", "A reed walking through the modes", "Breath and rung noise on five notes",
    "Bowed strings, restless, at night", "Deep voices parting and meeting", "Low thump, dub chords, endless echo",
    "A squelching bass that mutates", "Two patterns, 12 against 13", "A drone and a hall that never ends",
    "Rhythms in 7, 11 and 9 that never line up", "Close tones beating against each other", "A swung snare, round bass, soft organ chords",
    "A fast arpeggio, always rising", "A low ticking, a far bell", "Bleeps from somewhere, whistlers falling", "A few bells, each with its shadow",
    "A running sequencer and a slow filter", "Struck metal in pelog, interlocking", "Offbeat bass, chords into the echo",
    "One driven bass note, held", "Soft hammers and quiet chords"]


def main(pkg, version, out):
    out = Path(out)
    subprocess.run([sys.executable, str(ROOT / "base/tools/make_site.py"), str(ROOT / "app"), pkg, version, str(out)], check=True)
    conf = (ROOT / "app/fm1.toml").read_text()
    val = lambda k: re.search(rf'^{k} = "([^"]*)"', conf, re.M).group(1)
    src = (ROOT / "app/presets.inc").read_text()
    names = re.findall(r'^\s+\{"([A-Z][A-Z -]+)", \d', src, re.M)
    if len(names) != 24 or len(SCENES) != 24:
        sys.exit(f"{len(names)} scenes in presets.inc, {len(SCENES)} described here")
    scenes = "".join(f'<li><button type="button" data-scene="{i + 1}" aria-pressed="false"><b>{html.escape(n)}</b><span>{html.escape(t)}</span></button></li>\n'
                     for i, (n, t) in enumerate(zip(names, SCENES)))
    ws = worlds()
    for w in ws:
        if not (out / f"img/world-{slug(w)}.mp4").exists():
            sys.exit(f"no picture of {w}: tools/media.py worlds")
    cells = "".join(f'<figure><video muted loop playsinline preload="none" poster="img/world-{slug(w)}.jpg" src="img/world-{slug(w)}.mp4" '
                    f'aria-label="{w}"></video><figcaption>{w}</figcaption></figure>\n' for w in ws)
    name = next((out / "firmware").glob("morphogen-*.fwsc")).name
    for f in ("index.html", "cheatsheet.html"):
        page = (ROOT / "app/site" / f).read_text()
        for k, v in {"VERSION": version, "PKG": name, "SCENES": scenes, "WORLDS": cells, "REPO": val("repo"), "SITE": val("site")}.items():
            page = page.replace("{{" + k + "}}", v)
        left = re.findall(r"\{\{[A-Z]+\}\}", page)
        if left:
            sys.exit(f"{f}: {left} not filled in")
        (out / f).write_text(page)
    if (ROOT / "app/site/cheatsheet.pdf").exists():
        shutil.copy(ROOT / "app/site/cheatsheet.pdf", out / "cheatsheet.pdf")
    Image.open(ROOT / "app/site/img/world-hyperbolic.jpg").crop((30, 0, 210, 180)).resize((96, 96)).save(out / "img/icon.png")
    shutil.copy(ROOT / "app/site/tour.js", out / "emu/tour.js")
    emu = out / "emu/index.html"
    page = emu.read_text()
    if page.count("</body>") != 1:
        sys.exit("the emulator's page changed: no single </body>")
    emu.write_text(page.replace("</body>", '<script src="tour.js"></script>\n</body>'))
    print(f"site: the front page, the cheat sheet, the tour; {sum(f.stat().st_size for f in out.rglob('*') if f.is_file()) / 1e6:.1f} MB")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
