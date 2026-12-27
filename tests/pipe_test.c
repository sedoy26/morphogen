/* tests/pipe_test.c: the pipeline (core.c morph_render with morph_pipe: the ensemble's block N on the second core
 * after the render of N returns, taken back by the render of N+1). The second core here is a stand-in that runs the
 * job when it is waited for, the latest it could on the device. What the pipeline must give: the sound of the
 * render without it, a block later, to the bit, in every scene and with keys played; its first block silence. */
#define PUL_LOG 1
#include "../app/core.c"
#include <math.h>
#include <stdio.h>
#include <string.h>
static int fails;
static void check(const char *what, int ok, double v)
{
    printf("%-74s %10.4g  %s\n", what, v, ok ? "ok" : "FAIL");
    fails += !ok;
}
static void (*job_fn)(uint32_t);
static uint32_t job_arg;
static int jobs, job_out, eager;
static int fake_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (job_out) return 0; /* (one job at a time, as the device's) */
    job_fn = fn, job_arg = arg, job_out = 1;
    jobs++;
    if (eager) fn(arg); /* (the soonest the second core could: before the first core's share of the block) */
    return 1;
}
static int fake_wait(void)
{
    if (job_out && !eager) job_fn(job_arg);
    job_out = 0;
    return 0;
}
static int fake_busy(void) { return 0; }

#define BLOCKS 1200 /* ~7 s */
static float a[BLOCKS][512], b[BLOCKS][512];
static void run(int scene, int pipe, float (*o)[512], int feedback)
{
    morph_par_run = pipe ? fake_run : 0;
    morph_par_wait = pipe ? fake_wait : 0;
    morph_par_busy = pipe ? fake_busy : 0;
    morph_pipe = pipe;
    morph_init(44100);
    morph_scene(scene, 0);
    pul_logn = 0;
    if (!feedback) morph_set(70 + FX_PLEVEL, 0), morph_set(70 + FX_HOFTEN, 0); /* (no pulse, no phrases) */
    if (!morph_get(RUN)) morph_set(62, 0);
    for (int k = 0; k < BLOCKS; k++) {
        morph_sync(); /* (as app_render: the last block's ensemble back before anything touches the engine) */
        if (k == 300) morph_midi(0x90, 60, 100); /* a key held on the keys' voices, then let go */
        if (k == 500) morph_midi(0x80, 60, 0);
        morph_render(o[k], 256);
    }
    morph_sync();
    morph_par_run = 0, morph_par_wait = 0, morph_par_busy = 0, morph_pipe = 0;
}
int main(void)
{
    morph_master(3, 0); /* (the mastering chain off: tests/master_test.c's) */
    char what[160];
    for (int scene = 0; scene < 32; scene++) {
        eager = scene >= 16;
        run(scene & 15, 0, a, 0);
        jobs = 0;
        run(scene & 15, 1, b, 0);
        int same = 1, first = -1;
        double loud = 0, head = 0;
        for (int k = 1; k < BLOCKS && same; k++)
            if (memcmp(b[k], a[k - 1], sizeof b[k])) same = 0, first = k;
        for (int i = 0; i < 512; i++) head += b[0][i] * b[0][i];
        for (int k = 0; k < BLOCKS; k++)
            for (int i = 0; i < 512; i++) loud += a[k][i] * a[k][i];
        snprintf(what, sizeof what, "scene %d: piped (the job run %s), the same sound a block later, to the bit",
                 (scene & 15) + 1, eager ? "at once" : "as waited for");
        check(what, same && loud > 1, first);
        snprintf(what, sizeof what, "scene %d: piped: its first block silent, every block's ensemble handed over",
                 (scene & 15) + 1);
        check(what, head == 0 && jobs == BLOCKS, jobs);
    }
    /* with the pulse and the phrases: they hear the music's tension and activity, which the ensemble's own notes move,
     * a block later piped (about 6 ms, on values that change over seconds): the same music, not the same bits */
    eager = 1; /* (the device's way: the job from the moment it is handed over) */
    for (int scene = 0; scene < 16; scene++) {
        run(scene, 0, a, 1);
        int sa = pul_logn;
        run(scene, 1, b, 1);
        int sb = pul_logn;
        double ea = 0, eb_ = 0;
        for (int k = 0; k < BLOCKS; k++)
            for (int i = 0; i < 512; i++) ea += a[k][i] * a[k][i], eb_ += b[k][i] * b[k][i];
        double db = 10 * log10((eb_ + 1e-12) / (ea + 1e-12));
        snprintf(what, sizeof what, "scene %d: piped, pulse and phrases: as many strikes (%d, %d), as loud (dB)", scene + 1,
                 sa, sb);
        check(what, (sa > sb ? sa - sb : sb - sa) <= 2 + sa / 10 && fabs(db) < .5, db);
    }
    printf(fails ? "pipe: %d FAILED\n" : "pipe: all ok\n", fails);
    return fails != 0;
}
