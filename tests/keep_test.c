/* tests/keep_test.c: PHOENIX, LYAPUNOV, TRICORN, KALEIDO (app/keep.inc) as the FM-1 has time for them: 25 pictures a second, a little
 * under half the steps a picture may take at most. In eight scenes, 24 s each:
 *   - sharp: a line shown lies within half a dot of its place, on the mean, and few pictures have lines far off;
 *   - no faster than that: the view goes under 2.5 dots a picture, but for one in a hundred;
 *   - the kept lines stay in order, each shown one its own place;
 *   - a new dive, or scene, comes in whole: nothing shown while it is coarse. */
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
static int fails;
static void check(const char *name, const char *what, int ok, double v)
{
    printf("%-8s %-60s %8.3f  %s\n", name, what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void one(int world, const char *name)
{
    static uint16_t out[240];
    int n = 0, far = 0, fast = 0, order = 0, coarse = 0, dives = 0, tick = 1000;
    double off = 0;
    morph_init(44100);
    for (int sc = 0; sc < 24; sc += 3) {
        morph_scene(sc, 0);
        if (!morph_get(RUN)) morph_set(62, 0);
        if (!sc) cachew = -1;
        float lx = 0, ly = 0, ls = 1, was = 0;
        int cur = -1;
        double acc = 0;
        for (int f = 0; f < 600; f++) {
            for (acc += 44100 / 25.; acc >= 256; acc -= 256) morph_block(256);
            morph_budget = 120;
            morph_direct_begin(world, tick++, 60, 50);
            while (morph_direct_work(world)) {
            }
            for (int y = 0; y < 180; y += 60) morph_direct_row(y, world, out);
            const KeepView *w = &kp.w[kp.cur];
            int r = 0, a = 0;
            float sum = 0;
            (void)keep_worst(w, &r, &a, &sum);
            sum /= KP_X + KP_Y;
            for (int i = 1; i < KP_X; i++) order += w->a[w->ca[i]] < w->a[w->ca[i - 1]];
            for (int i = 1; i < KP_Y; i++) order += w->b[w->cb[i]] < w->b[w->cb[i - 1]];
            if (cam.rf < was && was == 1) coarse += sum > .5f, dives++; /* (it starts to show) */
            was = cam.rf;
            if (cur == kp.cur && f > 75 && !keep_busy) { /* (the world entered: refined in its first seconds) */
                const float d = 80 * fabsf(logf(w->s / ls)) + 120 * hypotf(w->x - lx, w->y - ly) / w->s;
                n++, off += sum, far += sum > .8f, fast += d > 2.5f;
            }
            lx = w->x, ly = w->y, ls = w->s, cur = kp.cur;
        }
    }
    check(name, "a line's distance from its place, dots, mean", off / n < .45, off / n);
    check(name, "pictures with lines .8 off on the mean, share", far < .01 * n, (double)far / n);
    check(name, "moves of over 2.5 dots a picture, share", fast < .01 * n, (double)fast / n);
    check(name, "kept lines out of order", !order, order);
    check(name, "new dives and scenes faded in", dives >= 7, dives);
    check(name, "... shown before they were whole", !coarse, coarse);
}
int main(void)
{
    one(14, "PHOENIX");
    one(15, "LYAPUNOV");
    one(16, "TRICORN");
    one(17, "KALEIDO");
    printf(fails ? "keep: %d FAILED\n" : "keep: all ok\n", fails);
    return fails != 0;
}
