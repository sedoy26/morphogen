/* SPDX-License-Identifier: MPL-2.0 */
/* tools/voices.c: the six voices' pitches as an SVG, from the engine itself (the site's and the README's picture)
 *   cc -O2 -w tools/voices.c -o app/build/voices -lm && app/build/voices SCENE > app/site/img/voices.svg */
#include "../app/core.c"
int printf(const char *, ...);
int atoi(const char *);
#define N 440
int main(int argc, char **argv)
{
    static const char *const ink[6] = {"#f0a63c", "#e8705a", "#c77dba", "#7f8ff0", "#4fb8c9", "#8cc97a"};
    static float p[6][N], together[N];
    morph_init(44100);
    morph_scene(argc > 1 ? atoi(argv[1]) - 1 : 0, 0);
    morph_set(62, 0);
    for (int b = 0; b < 172 * 12; b++) morph_block(256);
    float lo = 999, hi = 0;
    for (int i = 0; i < N; i++) {
        for (int b = 0; b < 14; b++) morph_block(256); /* (81 ms a point: 36 s in all) */
        for (int k = 0; k < 6; k++) {
            p[k][i] = morph_get(38 + k) * .01f;
            lo = minf(lo, p[k][i]), hi = maxf(hi, p[k][i]);
        }
        together[i] = morph_get(35) * .001f;
    }
    printf("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1100 420\" role=\"img\" aria-label=\"The pitches of six voices "
           "over 36 seconds: they wander apart and come together on each chord\">\n<rect width=\"1100\" height=\"420\" fill=\"#0b0c12\"/>\n");
    for (int i = 0; i < N; i++) /* where they are together: a column of light */
        if (together[i] > .6f)
            printf("<rect x=\"%.1f\" width=\"2.6\" height=\"420\" fill=\"#f4eee2\" opacity=\"%.3f\"/>\n", i * 2.5f, (together[i] - .6f) * .28f);
    for (int k = 0; k < 6; k++) {
        printf("<path fill=\"none\" stroke=\"%s\" stroke-width=\"3\" stroke-linejoin=\"round\" d=\"", ink[k]);
        for (int i = 0; i < N; i++) printf("%c%.1f %.1f", i ? 'L' : 'M', i * 2.5f + 1, 392 - (p[k][i] - lo) / (hi - lo) * 364);
        printf("\"/>\n");
    }
    printf("</svg>\n");
}
