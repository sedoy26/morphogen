/* tests/zoom_test.c: the notes steer the zoom's speed. Each note played changes the speed by its step from the last
 * note: up, faster in; down, slower, then out (a bigger leap, a bigger change). The speed holds between notes, keys
 * held or let go alike; about 3 s without a note it eases to a stop. morph_get(68): the speed, milli-decades a second.
 * Transport stopped, so only the notes played count. */
#include <stdio.h>
#include "../app/core.h"
static int fails;
static void run(float s) { for (int i = 0; i < (int)(s * 44100 / 256); i++) morph_block(256); }
static float zv(void) { return morph_get(68) / 1000.f; }
static void down(int n) { morph_midi(0x90, n, 100); }
static void up(int n) { morph_midi(0x80, n, 0); }
static void check(const char *what, int ok, float v)
{
    printf("%-52s %6.3f dec/s  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
int main(void)
{
    morph_init(44100);
    morph_scene(0, 0);
    if (morph_get(19)) morph_set(62, 0);
    run(2);
    check("silence: no zoom", zv() > -.005f && zv() < .005f, zv());
    down(60); run(.6f); up(60); run(.3f);
    check("first note: nothing to compare, no zoom", zv() > -.005f && zv() < .005f, zv());
    down(62); run(1.f); float a = zv();
    check("a step up, held: zooming in", a > .05f, a);
    up(62); run(.05f); float b = zv(); run(1.f); float b2 = zv();
    check("let go: the speed does not jump", b > .9f * a && b < 1.1f * a, b);
    check("  nor after a second", b2 > .8f * a, b2);
    down(64); run(.05f); up(64); run(1.f); float c = zv();
    check("another step up (tapped): faster in", c > b2 + .04f, c);
    down(57); run(.05f); up(57); run(1.f); float d = zv();
    check("a 5th down: the speed turns outward", d < -.03f, d);
    down(45); run(.05f); up(45); run(1.f); float e = zv();
    check("an octave down: out much faster", e < d - .3f, e);
    run(11);
    check("then nothing played: eases to a stop", zv() > -.03f && zv() < .03f, zv());
    printf(fails ? "zoom: %d FAILED\n" : "zoom: all ok\n", fails);
    return fails != 0;
}
