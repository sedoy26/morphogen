#!/usr/bin/env python3
"""The emulator page's help (app/web/emu/index.html): there, with a heading for each part; every page and control of
app/app.c's PAGES named in it; and the page without it fm1-base's own page (base/web/emu/index.html), so that
fm1-base's later changes are seen, not lost.   tests/help_check.py [built page]"""
import re, sys

fails = 0
def check(what, ok, detail=""):
    global fails
    print(("  ok   " if ok else "  FAIL ") + what + (f" ({detail})" if detail and not ok else ""))
    fails += not ok

try:
    page = open("app/web/emu/index.html").read()
except OSError:
    page = ""
base = open("base/web/emu/index.html").read()
m = re.search(r'\n<details[^>]*id="help".*?</details>\n', page, re.S)
check("the emulator page has its help section", m is not None)
help_html = m.group(0) if m else ""
text = re.sub(r"<[^>]+>", " ", help_html)
text = re.sub(r"&amp;", "&", text)
heads = [re.sub(r"<[^>]+>", "", h) for h in re.findall(r"<h[23][^>]*>(.*?)</h[23]>", help_html, re.S)]
for want in ["Playing the keys", "The buttons", "The pages", "The scenes", "The visual worlds", "Saving"]:
    check(f'a heading "{want}"', any(want.lower() in h.lower() for h in heads))
check("the page without its help is fm1-base's page", m is not None and page.replace(m.group(0), "\n", 1) == base)

src = open("app/app.c").read()
block = src[src.index("static const page_t PAGES[P_N] = {"):]
block = block[: block.index("\n};")]
names = re.findall(r'\{"([^"]+)", \{\{', block)
labels = re.findall(r'\{"([^"]+)", [01], ', block)
missing = [w for w in names + labels if not re.search(r"(?<![A-Z])" + re.escape(w) + r"(?![A-Z])", text)]
check(f"every page ({len(names)}) and control ({len(labels)}) named in the help", not missing, ", ".join(missing))
worlds = re.findall(r'"([A-Z][A-Z ]+)"', src[src.index("WORLDS[NWORLDS] = {"):src.index("};", src.index("WORLDS[NWORLDS] = {"))])
missing = [w for w in worlds if w not in text]
check(f"every visual world ({len(worlds)}) named", not missing, ", ".join(missing))
perfs = re.findall(r'"([A-Z]+)"', src[src.index("PERF_FX[6] = {"):src.index("};", src.index("PERF_FX[6] = {"))])
missing = [w for w in perfs if w not in text]
check(f"every effect over the mix ({len(perfs)}) named", len(perfs) == 6 and not missing, ", ".join(missing))
fxs = re.findall(r'"([A-Z][A-Z ]+)"', src[src.index("SCREEN_FX[6] = {"):src.index("};", src.index("SCREEN_FX[6] = {"))])
missing = [w for w in fxs if w not in text]
check(f"every screen effect ({len(fxs)}) named", len(fxs) == 6 and not missing, ", ".join(missing))
if len(sys.argv) > 1:
    built = open(sys.argv[1]).read()
    check("the built page carries the help", 'id="help"' in built and "{{" not in built[built.find('id="help"'):][:20000])
print("help: all ok" if not fails else f"help: {fails} FAILED")
sys.exit(1 if fails else 0)
