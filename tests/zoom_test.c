/* tests/zoom_test.c: the zoom is the melody. Played notes (MIDI) set the zoom's speed from their step from the last
 * note: up zooms in, down out, a bigger leap faster; nothing played, no zoom. Measures morph_get(68), the zoom speed
 * in milli-decades a second, and checks each rule. Stopped transport so only played notes count. */
#include <stdio.h>
#include "../app/core.h"
static int fails;
static void run(float s) { for (int i = 0; i < (int)(s * 44100 / 256); i++) morph_block(256); }
static float zv(void) { return morph_get(68) / 1000.f; }
static void play(int n) { morph_midi(0x90, n, 100); run(.05f); morph_midi(0x80, n, 0); }
static void check(const char *what, int ok, float v)
{
    printf("%-44s %6.3f dec/s  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
int main(void)
{
    morph_init(44100);
    morph_scene(0, 0);
    if (morph_get(19)) morph_set(62, 0); /* transport stopped */
    printf("running: %d\n", morph_get(19));
    run(2);
    check("silence: no zoom", zv() > -.005f && zv() < .005f, zv());
    play(60); run(.2f);
    check("first note: nothing to compare, no zoom", zv() > -.005f && zv() < .005f, zv());
    play(62); run(.2f); float up2 = zv();
    check("a step up (2nd): zooming in", up2 > .05f, up2);
    run(3);
    check("then nothing played: dies away", zv() < .02f && zv() > -.02f, zv());
    play(67); run(.2f); float up5 = zv();
    check("a 5th up: faster in than the 2nd", up5 > 2 * up2, up5);
    play(65); run(.2f); float dn2 = zv();
    check("a step down: zooming out", dn2 < -.05f, dn2);
    play(53); run(.2f); float dn12 = zv();
    check("an octave down: out much faster", dn12 < 4 * dn2, dn12);
    run(4);
    check("silence again: still", zv() > -.005f && zv() < .005f, zv());
    printf(fails ? "zoom: %d FAILED\n" : "zoom: all ok\n", fails);
    return fails != 0;
}
