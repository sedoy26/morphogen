#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The site's and the documents' pictures, all from the firmware itself (the host simulator runs the FM-1's own code):

  tools/media.py worlds [NAME..]  app/site/img/world-*.mp4 and .jpg: the 29 visual worlds, 5 s each, music playing
  tools/media.py screens   app/docs/img/*.png: the pages the manual shows; docs/card.png: the hub's card
  tools/media.py video     app/site/img/morphogen.mp4: a minute of it, the FM-1's sound and screen

First: base/.venv/bin/python base/tools/build.py app --host. Needs Pillow and ffmpeg."""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "app/build/host/morphogen_host"
SITE = ROOT / "app/site/img"
DOCS = ROOT / "app/docs/img"
FIRST_WORLD = 9                       # MANDELBROT, out of the box


def worlds():
    src = (ROOT / "app/app.c").read_text()
    body = re.search(r"WORLDS\[NWORLDS\] = \{(.*?)\};", src, re.S).group(1)
    names = [m.group(1) for m in re.finditer(r'"([^"]+)"|\b0\b', body)]
    return [n for n in names if n]    # the order ALGORITHM turns through (the empty slots are skipped)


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
    return f"press HOME\nspin ALGO {n}\nwait 60\nrelease HOME\n" if n else ""


def world_clip(job):
    k, name = job
    with tempfile.TemporaryDirectory() as d:
        scene = {"BURNING SHIP": 7, "FEEDBACK": 15}.get(name, [2, 7, 17, 15, 5, 21][k % 6])
        s = f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(name)}tap PLAY\nwait 9000\nshot at.png\n"
        s += "".join(f"wait 50\nshot f{i:03d}.png\n" for i in range(100))
        run(s, d)
        crop = "crop=240:180:0:20"
        ff("-framerate", 20, "-i", f"{d}/f%03d.png", "-vf", crop + ",scale=480:360:flags=neighbor,format=yuv420p",
           "-c:v", "libx264", "-crf", 30, "-preset", "slow", "-movflags", "+faststart", SITE / f"world-{slug(name)}.mp4")
        Image.open(f"{d}/f050.png").convert("RGB").crop((0, 20, 240, 200)).save(SITE / f"world-{slug(name)}.jpg", quality=88)
    return name


SCREENS = {                            # a page: how to get there from HOME, PLAY on
    "home": "", "macros": "tap HOME\n", "director": "tap HOME\nwait 60\ntap HOME\n",
    "waves": "tap FX\nwait 60\n" * 4, "effects": "tap FX\n", "timbre": "tap EDIT\n", "visuals": "tap EDIT\nwait 60\ntap EDIT\n",
    "pulse": "tap SEQ\n", "phrases": "tap SEQ\nwait 60\n" * 3, "keys": "tap ENV\nwait 60\ntap ENV\n",
    "harmony": "tap GLO\n", "mixer": "tap SEL\n", "lfo": "tap LFO\nwait 60\ntap LFO\n",
}
SCREEN_AT = {"home": (0, "MANDELBROT"), "macros": (4, "QUASICRYSTAL"), "director": (7, "NEBULA"), "waves": (11, "ATTRACTOR"),
             "effects": (8, "CHLADNI"), "timbre": (17, "HYPERBOLIC"), "visuals": (15, "APOLLONIAN"), "pulse": (10, "MOIRE"),
             "phrases": (18, "HARMONOGRAPH"), "keys": (23, "FLOW"), "harmony": (3, "CHORD JULIA"), "mixer": (19, "TUNNEL"),
             "lfo": (21, "STRUCTURE")}


def screen(name):
    scene, world = SCREEN_AT[name]
    with tempfile.TemporaryDirectory() as d:
        run(f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(world)}tap PLAY\nwait 8000\n{SCREENS[name]}wait 1500\nshot s.png\n", d)
        Image.open(f"{d}/s.png").convert("RGB").save(DOCS / f"{name}.png", optimize=True)


# the minute: scene (0..23), world, its line; each its seconds
VIDEO = [(0, "MANDELBROT", 9, "It plays by itself.", "Voices drift apart, and meet on the next chord."),
         (11, "NEBULA", 8, "24 scenes.", "DARK AMBIENT: a drone, and a hall that never ends."),
         (19, "TUNNEL", 8, "Each its own music.", "BERLIN SCHOOL: sequences, and a filter that opens."),
         (17, "CHORD JULIA", 8, "Textures from space.", "ALIEN SIGNAL: whistlers falling through the hall."),
         (20, "HYPERBOLIC", 8, "Its own tunings.", "GAMELAN: struck metal, off the piano's keys."),
         (15, "STRUCTURE", 8, "29 visual worlds.", "Computed as you listen. Your playing steers them."),
         (3, "APOLLONIAN", 9, "MORPHOGEN", "Free firmware for the M-VAVE FM-1.")]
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
    k, (scene, world, secs, head, sub), d0 = job
    d = Path(d0) / str(k)
    d.mkdir()
    n = secs * FPS
    run(f"wait 500\nspin PRESET {scene}\nwait 200\n{to_world(world)}tap PLAY\nwait 9000\nwav a.wav\n" +
        "".join(f"wait {1000 // FPS}\nshot s{i:03d}.png\n" for i in range(n)) + "wavstop\n", d)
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
    ff("-loop", 1, "-framerate", FPS, "-i", d / "card.png", "-framerate", FPS, "-i", d / "s%03d.png", "-i", d / "a.wav", "-filter_complex",
       f"[1]scale=640:640:flags=neighbor[s];[0][s]overlay=590:40:shortest=1,fade=in:0:8,fade=out:{n - 8}:8,format=yuv420p[v];"
       f"[2]afade=in:d=0.5,afade=out:st={secs - .7}:d=0.7[a]", "-map", "[v]", "-map", "[a]", "-t", secs, "-r", FPS,
       "-c:v", "libx264", "-crf", 30, "-preset", "slow", "-c:a", "pcm_s16le", d / "part.mkv")
    return d / "part.mkv"


def video():
    with tempfile.TemporaryDirectory() as d, ThreadPoolExecutor(4) as ex:
        parts = list(ex.map(video_part, [(k, v, d) for k, v in enumerate(VIDEO)]))
        (Path(d) / "list.txt").write_text("".join(f"file '{p}'\n" for p in parts))
        ff("-f", "concat", "-safe", 0, "-i", f"{d}/list.txt", "-c:v", "copy", "-af", "loudnorm=I=-16:TP=-1.5", "-ar", 44100, "-c:a", "aac",
           "-b:a", "160k", "-movflags", "+faststart", SITE / "morphogen.mp4")


if __name__ == "__main__":
    what = sys.argv[1:] or ["worlds", "screens", "video"]
    SITE.mkdir(parents=True, exist_ok=True)
    DOCS.mkdir(parents=True, exist_ok=True)
    if "worlds" in what:
        with ThreadPoolExecutor(4) as ex:
            some = [w.replace("-", " ").upper() for w in what if w != "worlds"]      # (worlds burning-ship: only that one)
            print(len(list(ex.map(world_clip, [(k, w) for k, w in enumerate(worlds()) if not some or w in some]))), "worlds")
    if "screens" in what:
        with ThreadPoolExecutor(4) as ex:
            list(ex.map(screen, SCREENS))
        Image.open(DOCS / "home.png").save(ROOT / "docs/card.png", optimize=True)
        print(len(SCREENS), "screens")
    if "video" in what:
        video()
        print("video")
