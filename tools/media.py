#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The site's and the documents' pictures, all from the firmware itself (the host simulator runs the FM-1's own code):

  tools/media.py worlds [NAME..]  app/site/img/world-*.mp4 and .jpg: the 36 visual worlds, 5 s each, music playing
  tools/media.py screens   app/docs/img/*.png: the pages the manual shows; docs/card.png: the hub's card
  tools/media.py video     app/site/img/morphogen.mp4 and film.jpg: a minute of it, the FM-1's sound and screen
  tools/media.py readme    docs/worlds.webp: eight worlds, from their clips

It builds its own simulator (app/build/media), as shown() says. Needs Pillow and ffmpeg."""
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
MEDIA = ROOT / "app/build/media"
HOST = MEDIA / "app/build/host/morphogen_host"
SITE = ROOT / "app/site/img"
DOCS = ROOT / "app/docs/img"
# What the FM-1 does, measured on it (music playing, the VISUALS page's readout, 2026-12-25 .. 27): pictures a second,
# and how far apart two dots' colours may be before the dots between them are computed (0: every dot is). A clip shows
# neither more pictures nor finer ones than these; measure a world again when its drawing changes
MEASURED = {
    "TUNNEL": (10, 28), "TERRAIN": (17, 12), "STRUCTURE": (22, 0), "ATTRACTOR": (17, 0), "MATTER": (13, 8), "NEBULA": (16, 14),
    "PLASMA": (21, 11), "RECURSION": (17, 8), "QUASICRYSTAL": (25, 0), "MANDELBROT": (17, 0), "IFS": (14, 18),
    "HYPERBOLIC": (13, 14), "BURNING SHIP": (17, 0), "PHOENIX": (25, 0), "LYAPUNOV": (25, 0), "TRICORN": (25, 0),
    "KALEIDO": (25, 0), "CLIFFORD": (14, 10), "HALOS": (22, 0), "MULTIBROT": (17, 0), "PHYSARUM": (13, 24), "CYCLIC CA": (22, 0),
    "APOLLONIAN": (13, 14), "FLOW": (25, 0), "MOIRE": (25, 0), "FEEDBACK": (22, 0), "HARMONOGRAPH": (25, 0), "REACTION": (16, 23),
    "CHLADNI": (23, 0), "TITAN": (11, 0), "AURORA": (13, 0), "CANYON": (14, 0), "KLEINIAN": (18, 0), "BLACK HOLE": (14, 0),
    "LOG FOLD": (11, 0), "CURRENTS": (9, 0)}


def shown():
    """The simulator has time for every dot, the FM-1 not in every world: this one's detail is the FM-1's (a copy of app/
    with one line of app.c changed)."""
    if sorted(MEASURED) != sorted(worlds()):
        sys.exit(f"MEASURED and app.c's WORLDS differ: {set(MEASURED) ^ set(worlds())}")
    shutil.rmtree(MEDIA, ignore_errors=True)
    shutil.copytree(ROOT / "app", MEDIA / "app", ignore=shutil.ignore_patterns("build", "site"))
    src = MEDIA / "app/app.c"
    text = src.read_text()
    line = "    fs_t[world] = (uint8_t)(T < 0 ? 0 : T > FS_MOST[world] ? FS_MOST[world] : T);\n"
    if text.count(line) != 1:
        sys.exit("app.c's lr_adapt changed: look at shown()")
    slots = re.search(r"WORLDS\[NWORLDS\] = \{(.*?)\};", text, re.S).group(1)
    levels = ", ".join(str(MEASURED[m.group(1)][1]) if m.group(1) else "0" for m in re.finditer(r'"([^"]+)"|\b0\b', slots))
    src.write_text(text.replace(line, f"    static const uint8_t SHOWN[NWORLDS] = {{{levels}}};\n    (void)T, fs_t[world] = SHOWN[world];\n"))
    r = subprocess.run([sys.executable, str(ROOT / "tools/build.py"), str(MEDIA / "app"), "--host"], capture_output=True, text=True)
    if r.returncode or not HOST.exists():
        sys.exit(f"the simulator: {r.stdout[-800:]}{r.stderr[-800:]}")


def frames(rate, secs):
    """The script's lines: a picture every 1/rate s, to the millisecond."""
    at = [k * 1000 // rate for k in range(int(secs * rate) + 1)]
    return "".join(f"wait {b - a}\nshot f{k:03d}.png\n" for k, (a, b) in enumerate(zip(at, at[1:])))


def worlds():
    src = (ROOT / "app/app.c").read_text()
    body = re.search(r"WORLDS\[NWORLDS\] = \{(.*?)\};", src, re.S).group(1)
    names = [m.group(1) for m in re.finditer(r'"([^"]+)"|\b0\b', body)]
    return [n for n in names if n]    # the order SELECT turns through (the empty slots are skipped)


def slug(s):
    return re.sub(r"[^a-z0-9]+", "-", s.lower()).strip("-")


def run(script, d):
    f = Path(d) / "script.txt"
    f.write_text(script)
    r = subprocess.run([str(HOST), str(f), str(d)], capture_output=True, text=True)
    if r.returncode or "FAIL" in r.stdout:
        sys.exit(f"simulator: {r.stdout[-800:]}{r.stderr[-400:]}")


def ff(*a):
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *map(str, a)], check=True)


def to_world(name):
    order = worlds()
    n = (order.index(name) - order.index("MANDELBROT")) % len(order)
    return f"spin SELECT {n}\nwait 60\n" if n else ""


def world_clip(job):
    k, name = job
    with tempfile.TemporaryDirectory() as d:
        scene = {"BURNING SHIP": 10, "FEEDBACK": 15}.get(name, [2, 7, 17, 15, 5, 21][k % 6])
        s = f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(name)}tap PLAY\nwait 9000\nshot at.png\n"
        rate = MEASURED[name][0]
        s += frames(rate, 5)
        run(s, d)
        crop = "crop=240:180:0:20"
        ff("-framerate", rate, "-i", f"{d}/f%03d.png", "-vf", crop + ",scale=480:360:flags=neighbor,format=yuv420p",
           "-c:v", "libx264", "-crf", 30, "-preset", "slow", "-movflags", "+faststart", SITE / f"world-{slug(name)}.mp4")
        Image.open(f"{d}/f{rate * 5 // 2:03d}.png").convert("RGB").crop((0, 20, 240, 200)).save(SITE / f"world-{slug(name)}.jpg", quality=88)
    return name


SCREENS = {                            # a page: how to get there from HOME, PLAY on
    "home": "", "macros": "tap HOME\n", "director": "tap HOME\nwait 60\ntap HOME\n",
    "waves": "tap FX\nwait 60\n" * 4, "effects": "tap FX\n", "timbre": "tap EDIT\n", "visuals": "tap EDIT\nwait 60\ntap EDIT\n",
    "pulse": "tap SEQ\n", "phrases": "tap SEQ\nwait 60\n" * 3, "keys": "tap ENV\nwait 60\ntap ENV\n",
    "harmony": "tap GLO\n", "mixer": "tap SEL\n", "lfo": "tap LFO\nwait 60\ntap LFO\n",
}
SCREEN_AT = {"home": (0, "MANDELBROT"), "macros": (4, "QUASICRYSTAL"), "director": (7, "NEBULA"), "waves": (11, "ATTRACTOR"),
             "effects": (8, "CHLADNI"), "timbre": (17, "HYPERBOLIC"), "visuals": (15, "APOLLONIAN"), "pulse": (10, "MOIRE"),
             "phrases": (18, "HARMONOGRAPH"), "keys": (23, "FLOW"), "harmony": (3, "HALOS"), "mixer": (19, "TUNNEL"),
             "lfo": (21, "STRUCTURE")}


def screen(name):
    scene, world = SCREEN_AT[name]
    with tempfile.TemporaryDirectory() as d:
        run(f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(world)}tap PLAY\nwait 8000\n{SCREENS[name]}wait 1500\nshot s.png\n", d)
        Image.open(f"{d}/s.png").convert("RGB").save(DOCS / f"{name}.png", optimize=True)


# the minute: scene (0..23), world, its line; each its seconds
VIDEO = [(0, "HALOS", 8, "It plays by itself.", "Voices drift apart, and meet on the next chord.", ""),
         (11, "BLACK HOLE", 7, "24 scenes.", "DARK AMBIENT: a drone, and a hall that never ends.", ""),
         (19, "KLEINIAN", 7, "Each its own cast.", "BERLIN SCHOOL: sequences, and a filter that opens.", ""),
         (17, "AURORA", 7, "Textures from space.", "ALIEN SIGNAL: whistlers falling through the hall.", ""),
         (8, "PHOENIX", 9, "Six effects you play.", "FX and a black key. Here: DIVE, then GATE.", "fx"),
         (20, "CANYON", 7, "Its own tunings.", "GAMELAN: struck metal, off the piano's keys.", ""),
         (15, "TITAN", 7, "36 visual worlds.", "Computed as you listen. Your playing steers them.", ""),
         (3, "MANDELBROT", 8, "MORPHOGEN", "Free firmware for the M-VAVE FM-1.", "")]
FPS = 25


def font(size, bold=True):
    for f in (("/System/Library/Fonts/HelveticaNeue.ttc", 1 if bold else 0),
              ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 0)):
        try:
            return ImageFont.truetype(f[0], size, index=f[1])
        except OSError:
            pass
    return ImageFont.load_default()


def wrap(draw, text, f, width):
    out, line = [], ""
    for w in text.split():
        t = (line + " " + w).strip()
        if draw.textlength(t, font=f) > width and line:
            out.append(line)
            line = w
        else:
            line = t
    return out + [line]


def video_part(job):
    k, (scene, world, secs, head, sub, do), d0 = job
    d = Path(d0) / str(k)
    d.mkdir()
    rate, n = MEASURED[world][0], secs * FPS
    shots = frames(rate, secs).split("\nwait ")
    if do == "fx":                    # DIVE for a third of it, a moment without, GATE
        tap = "press FX\nkey {0} down\nwait 40\nkey {0} up\nrelease FX\n"
        for at, key in ((1.2, "b0"), (4.2, "b0"), (5, "b2"), (8, "b2")):
            shots[int(at * rate)] += "\n" + tap.format(key).rstrip("\n")
    run(f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(world)}tap PLAY\nwait 9000\nwav a.wav\n" +
        "\nwait ".join(shots) + "wavstop\n", d)
    big, small = font(58), font(29, False)
    card = Image.new("RGB", (1280, 720), (7, 8, 12))
    dr = ImageDraw.Draw(card)
    lines, subs = wrap(dr, head, big, 470), wrap(dr, sub, small, 460)
    y = 360 - (len(lines) * 64 + 24 + len(subs) * 40) // 2
    for ln in lines:
        dr.text((60, y), ln, font=big, fill=(244, 238, 226))
        y += 64
    y += 24
    for ln in subs:
        dr.text((60, y), ln, font=small, fill=(170, 172, 184))
        y += 40
    card.save(d / "card.png")
    ff("-loop", 1, "-framerate", FPS, "-i", d / "card.png", "-framerate", rate, "-i", d / "f%03d.png", "-i", d / "a.wav", "-filter_complex",
       f"[1]fps={FPS},scale=640:640:flags=neighbor,tpad=stop_mode=clone:stop_duration=1[s];[0][s]overlay=590:40:shortest=1,fade=in:0:8,fade=out:{n - 8}:8,format=yuv420p[v];"
       f"[2]afade=in:d=0.5,afade=out:st={secs - .7}:d=0.7[a]", "-map", "[v]", "-map", "[a]", "-t", secs, "-r", FPS,
       "-c:v", "libx264", "-crf", 30, "-preset", "slow", "-c:a", "pcm_s16le", d / "part.mkv")
    return d / "part.mkv"


def video():
    with tempfile.TemporaryDirectory() as d, ThreadPoolExecutor(4) as ex:
        parts = list(ex.map(video_part, [(k, v, d) for k, v in enumerate(VIDEO)]))
        (Path(d) / "list.txt").write_text("".join(f"file '{p}'\n" for p in parts))
        ff("-f", "concat", "-safe", 0, "-i", f"{d}/list.txt", "-c:v", "copy", "-af", "loudnorm=I=-16:TP=-1.5", "-ar", 44100, "-c:a", "aac",
           "-b:a", "160k", "-movflags", "+faststart", SITE / "morphogen.mp4")
        ff("-ss", sum(v[2] for v in VIDEO[:6]) + 3, "-i", SITE / "morphogen.mp4", "-frames:v", 1, "-q:v", 4, SITE / "film.jpg")


README = ["TITAN", "BLACK HOLE", "KLEINIAN", "HALOS", "PHOENIX", "ATTRACTOR", "MANDELBROT", "TUNNEL"]


def readme():
    """Ten pictures a second, no more than any of them has on the FM-1."""
    with tempfile.TemporaryDirectory() as d:
        for w in README:
            ff("-i", SITE / f"world-{slug(w)}.mp4", "-vf", "fps=10,scale=240:180:flags=area", "-frames:v", 44, f"{d}/{slug(w)}-%03d.png")
        out = []
        for k in range(1, 45):
            im = Image.new("RGB", (4 * 240 + 3 * 6, 2 * 180 + 6), (11, 12, 18))
            for i, w in enumerate(README):
                im.paste(Image.open(f"{d}/{slug(w)}-{k:03d}.png"), (i % 4 * 246, i // 4 * 186))
            out.append(im)
        out[0].save(ROOT / "docs/worlds.webp", save_all=True, append_images=out[1:], duration=100, loop=0, quality=38, method=6)



if __name__ == "__main__":
    what = sys.argv[1:] or ["worlds", "screens", "video", "readme"]
    SITE.mkdir(parents=True, exist_ok=True)
    DOCS.mkdir(parents=True, exist_ok=True)
    if set(what) != {"readme"}:
        shown()
    if "worlds" in what:
        with ThreadPoolExecutor(4) as ex:
            some = [w.replace("-", " ").upper() for w in what if w not in ("worlds", "screens", "video", "readme")]      # (worlds burning-ship: only that one)
            print(len(list(ex.map(world_clip, [(k, w) for k, w in enumerate(worlds()) if not some or w in some]))), "worlds")
    if "screens" in what:
        with ThreadPoolExecutor(4) as ex:
            list(ex.map(screen, SCREENS))
        with tempfile.TemporaryDirectory() as d:      # the hub's card: TITAN, the whole screen
            run(f"wait 500\nspin PRESET 15\nwait 200\n{to_world('TITAN')}tap PLAY\nwait 12000\nshot s.png\n", d)
            Image.open(f"{d}/s.png").convert("RGB").save(ROOT / "docs/card.png", optimize=True)
        print(len(SCREENS), "screens")
    if "video" in what:
        video()
        print("video")
    if "readme" in what:
        readme()
        print("readme")
