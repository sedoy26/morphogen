/* tests/render_world.c: one visual world as PPM images at a few moments, the ensemble playing (for tuning)
 *   cc -O2 app/core.c tests/render_world.c -o rw -lm && ./rw WORLD SCENE OUT_PREFIX */
#include <stdio.h>
#include <stdlib.h>
#include "../app/core.h"
int main(int argc, char **argv)
{
    int world = atoi(argv[1]), scene = atoi(argv[2]);
    morph_init(44100);
    morph_scene(scene, 0);
    morph_set(62, 1);
    for (int shot = 0; shot < 3; shot++) {
        for (int i = 0; i < 44100 * 6 / 256; i++) morph_block(256);
        char path[256];
        snprintf(path, sizeof path, "%s-%d.ppm", argv[3], shot);
        FILE *f = fopen(path, "wb");
        fprintf(f, "P6 240 240 255\n");
        for (int y = 0; y < 240; y++) {
            const uint16_t *r = morph_row(y, world, 400 + shot * 300, 60, 50, 0, 0);
            for (int x = 0; x < 240; x++) {
                unsigned c = r[x];
                fputc((c >> 11) * 255 / 31, f);
                fputc(((c >> 5) & 63) * 255 / 63, f);
                fputc((c & 31) * 255 / 31, f);
            }
        }
        fclose(f);
        printf("%s coherence %d\n", path, morph_get(35));
    }
}
