/* tests/relay_test.c: the journey fractals (PHOENIX, LYAPUNOV, TRICORN, KALEIDO) never stop at a depth. Pushed in
 * steadily (the notes rising), the picture keeps zooming in: at float precision's floor (or a flat place) a new dive
 * fades in over the old one, both still zooming, and on it goes; pushed out, past the whole set, the same the other way
 * (a deep view fading in, zooming out). Counted: the frames that do not move the way pushed (stuck at a limit).
 * APOLLONIAN (its own camera, worlds.inc) the same, in only: it dives on as long as anything plays.
 * It includes core.c itself, to read the camera. */
#include "../app/core.c"
int printf(const char *, ...);
int snprintf(char *, unsigned long, const char *, ...);
static int fails;
static int tick;
static void check(const char *what, int ok, float v)
{
    printf("%-64s %8.3f  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void push(float v)
{
    for (int k = 0; k < 17; k++) {
        vis_zoomto = vis_zoomv = v;
        vis_zoomhold = 0;
        morph_block(256); /* ~0.1 s */
    }
}
static void draw(int world)
{
    tick++;
    for (int y = 20; y < 200; y++) (void)morph_row(y, world, tick, 60, 50, -1, 0);
}
static void run(int world, const char *name)
{
    char what[96];
    morph_init(44100);
    morph_scene(0, 0);
    cam.world = -1;
    cam.relays = 0;
    tick += 100;
    int stuck = 0, frames = 0, r0;
    for (int fr = 0; fr < 900; fr++) { /* in, 90 s */
        float d0 = cam.depth;
        const float s0 = cam.rs;
        int rl = cam.relays;
        push(.6f);
        draw(world);
        if (fr < 30) continue;
        frames++;
        /* (a new dive holds still behind the old one till it is whole; the old one, shown, goes on) */
        stuck += !(cam.depth > d0 + 1e-4f || cam.relays != rl || (cam.rf > 0 && cam.rs < s0));
    }
    snprintf(what, sizeof what, "%s: pushed in 90 s, frames stuck (share)", name);
    check(what, stuck < frames / 50, (float)stuck / frames);
    snprintf(what, sizeof what, "%s: pushed in, new dives faded in", name);
    check(what, cam.relays >= 2, cam.relays);
    r0 = cam.relays;
    stuck = frames = 0;
    for (int fr = 0; fr < 600; fr++) { /* out, 60 s */
        float d0 = cam.depth;
        const float s0 = cam.rs;
        int rl = cam.relays;
        push(-.6f);
        draw(world);
        if (fr < 30) continue;
        frames++;
        stuck += !(cam.depth < d0 - 1e-4f || cam.relays != rl || (cam.rf > 0 && cam.rs > s0));
    }
    snprintf(what, sizeof what, "%s: pushed out 60 s, frames stuck (share)", name);
    check(what, stuck < frames / 50, (float)stuck / frames);
    snprintf(what, sizeof what, "%s: pushed out, deep views faded in", name);
    check(what, cam.relays > r0, cam.relays - r0);
    snprintf(what, sizeof what, "%s: the camera finite", name);
    check(what, cam.s > 0 && cam.s < 100 && vf(cam.x) + vf(cam.y) < 100, cam.s);
}
static void apollonian(void)
{
    morph_init(44100);
    morph_scene(0, 0);
    tick += 100;
    draw(24);
    apo.relays = 0;
    int stuck = 0, frames = 0;
    float most = 0;
    for (int fr = 0; fr < 900; fr++) {
        float z0 = apo.zoom;
        int rl = apo.relays;
        for (int k = 0; k < 17; k++) {
            vis_activity = .5f;
            morph_block(256);
        }
        draw(24);
        if (fr < 30) continue;
        frames++;
        stuck += !(apo.zoom < z0 * .9999f || apo.relays != rl);
        most = maxf(most, apo.dep);
    }
    check("APOLLONIAN: 90 s playing, frames not zooming in (share)", stuck < frames / 50, (float)stuck / frames);
    check("APOLLONIAN: new dives faded in", apo.relays >= 2, apo.relays);
    check("APOLLONIAN: deep: 2 decades or more", most >= 2, most);
}
int main(void)
{
    apollonian();
    run(14, "PHOENIX");
    run(15, "LYAPUNOV");
    run(16, "TRICORN");
    run(17, "KALEIDO");
    printf(fails ? "relay: %d FAILED\n" : "relay: all ok\n", fails);
    return fails != 0;
}
