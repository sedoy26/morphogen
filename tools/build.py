#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""fm1-base's build (base/tools/build.py, its arguments) with MORPHOGEN's own screen in the update loader:
app/loader/ldr_screen.c in the place of felucca-bsp's loader/ldr_screen.c. Everything else of the loader is
felucca-bsp's, file by file. ./build.sh runs this."""
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / "base/tools"))
sys.modules.pop("build", None)
import importlib.util  # noqa: E402

spec = importlib.util.spec_from_file_location("fm1_build", HERE / "base/tools/build.py")
b = importlib.util.module_from_spec(spec)
sys.modules["fm1_build"] = b
spec.loader.exec_module(b)

# what the firmware already on an FM-1 can stage: felucca-bsp chip/ota.c refuses a longer loader (OTA_AREA_LEN - 0x200)
STAGE_MAX = 0x5000 - 0x200 + 0x20

plain_tc_all, plain_loader = b.tc_all, b.build_loader


def build_loader():
    theirs, ours = b.BSP / "loader", b.LDR / "src"
    shutil.rmtree(ours, ignore_errors=True)
    ours.mkdir(parents=True)
    for f in theirs.glob("*.[ch]"):
        shutil.copy(f, ours)
    shutil.copy(HERE / "app/loader/ldr_screen.c", ours)
    shutil.copy(HERE / "app/boot/dendrite.h", ours)
    swapped = []

    def tc_all(*cmds):
        out = []
        for c in cmds:
            if theirs / "loader.c" in c:
                c = tuple(ours / "loader.c" if a == theirs / "loader.c" else a for a in c)
                swapped.append(c)
            out.append(c)
        return plain_tc_all(*out)

    b.tc_all = tc_all
    try:
        ota = plain_loader()
    finally:
        b.tc_all = plain_tc_all
    if len(swapped) != 1:
        raise SystemExit("tools/build.py: fm1-base builds its loader another way now: app/loader is not in it")
    if len(ota) > STAGE_MAX:
        raise SystemExit(f"loader: {len(ota)} B packed, over the {STAGE_MAX} B an installed firmware stages")
    syms = plain_tc_all(("common/bin/objdump", "-t", b.LDR / "loader.elf"))[0]
    end = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    if len(end) != 1 or end[0] > 0x01C20000:
        raise SystemExit("loader: its RAM runs into the picture's (app/loader/ldr_screen.c SCR_PIC)")
    print(f"loader: MORPHOGEN's screen; {STAGE_MAX - len(ota)} B under what an installed firmware stages")
    return ota


b.build_loader = build_loader

if __name__ == "__main__":
    sys.exit(b.main())
