/* tests/link_test.c: how tightly the picture follows the sound. Build with -DCAMDEBUG -include stdio.h; run with a
 * scene digit, stderr to a file; tests/link_analyse.py FILE prints the loudness/zoom-pulse correlation by lag. */
#include <stdio.h>
#include <math.h>
#include "core.h"
int main(int argc, char **argv)
{
    int scene = argc > 1 ? argv[1][0] - 48 : 0;
    morph_init(44100);
    morph_scene(scene, 0);
    morph_set(62, 1);
    int tick = 0;
    for (int i = 0; i < 44100 * 25 / 256; i++) {
        morph_block(256);
        float *a = morph_audio(), l = 0;
        for (int k = 0; k < 512; k++) l += fabsf(a[k]);
        if (i % 4 == 0) {
            tick++;
            fprintf(stderr, "AUD %.5f\n", l / 512);
            (void)morph_row(20, 9, tick, 60, 50, 0, 0);
        }
    }
}
