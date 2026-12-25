/* SPDX-License-Identifier: MPL-2.0 */
/* The update loader's screen (app/loader/ldr_screen.c) on a model of the panel, after felucca-bsp's own test of its
 * screen (hdavid): the lines read back off the frame, the light's height, "USB LOST" after 2 s of silence and never
 * before an install, the light and the percentage kept, nothing sent when nothing changes, nothing drawn outside the
 * panel. With a folder as argument it leaves its frames there as PPM. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint16_t frame[240][240];
static uint32_t win[4], wx, wy, sent, outside;
static uint8_t cmd;
static void fm1_lcd_hw_init(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_lcd_wait(void) {}
static void fm1_lcd_deselect(void) {}
static void fm1_lcd_send_cmd(uint8_t c)
{
    cmd = c, sent++;
    if (c == 0x2C) wx = win[0], wy = win[2];
}
static void fm1_lcd_send_data(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    sent += n;
    if (cmd == 0x2A || cmd == 0x2B) {
        uint32_t *w = win + (cmd == 0x2B ? 2 : 0);
        w[0] = (uint32_t)b[0] << 8 | b[1], w[1] = (uint32_t)b[2] << 8 | b[3];
        return;
    }
    if (cmd != 0x2C) return;
    for (uint32_t i = 0; i + 1 < n; i += 2) {
        if (wx < 240 && wy < 240 && wy <= win[3]) frame[wy][wx] = (uint16_t)(b[i] << 8 | b[i + 1]);
        else outside++;
        if (++wx > win[1]) wx = win[0], wy++;
    }
}
#define LDR_SCREEN_TEST 1
#include "../app/loader/ldr_screen.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int text_at(uint32_t x0, uint32_t y, uint32_t cols, uint32_t pad, const char *s, uint32_t k, uint16_t c)
{
    static uint16_t want[21][240];
    uint32_t w = cols * 6 * k - k, i, f, r, x;
    memset(want, 0, sizeof want);
    for (i = 0; s[i]; i++) {
        const uint8_t *g = 0;
        for (f = 0; f < sizeof SCR_FONT / sizeof *SCR_FONT; f++) if (SCR_FONT[f].c == s[i]) g = SCR_FONT[f].rows;
        if (!g && s[i] != ' ') { printf("  no glyph %c\n", s[i]); return 0; }
        for (r = 0; g && r < 7 * k; r++)
            for (x = 0; x < 5 * k; x++)
                if (g[r / k] & (0x10u >> x / k)) want[r][pad + i * 6 * k + x] = c;
    }
    for (r = 0; r < 7 * k; r++)
        for (x = 0; x < w; x++) if (frame[y + r][x0 + x] != want[r][x]) return 0;
    return 1;
}
static uint32_t lit_rows(void)                      /* fully lit rows from the foot, by the fine rows themselves */
{
    uint16_t row[240];
    uint32_t k = 0, x;
    for (; k < DEN_ROWS; k++) {
        den_row(DEN_ROWS - 1 - k, 256, 1, row);
        for (x = 0; x < 240; x++) if (frame[DEN_ROWS - 1 - k][x] != (uint16_t)(row[x] >> 8 | row[x] << 8)) return k;
    }
    return k;
}
static int dark_from(uint32_t k)                    /* every row from k up still dark */
{
    uint16_t row[240];
    for (; k < DEN_ROWS; k++) {
        den_row(DEN_ROWS - 1 - k, SCR_DIM, 0, row);
        for (uint32_t x = 0; x < 240; x++) if (frame[DEN_ROWS - 1 - k][x] != (uint16_t)(row[x] >> 8 | row[x] << 8)) return 0;
    }
    return 1;
}
static void screen(const char *big, const char *small, uint32_t pc, uint32_t rows, int line)
{
    char t[8];
    int n = snprintf(t, sizeof t, "%u%%", pc);
    CHECK(text_at(SCR_BIG_X, SCR_BIG_Y, 8, 0, big, 3, SCR_FG), "(%d) big line not %s", line, big);
    CHECK(text_at(SCR_PC_X, SCR_BIG_Y, 4, (4 - (uint32_t)n) * 18, t, 3, SCR_HI), "(%d) not %s", line, t);
    CHECK(text_at(6, SCR_SMALL_Y, 19, (19 - (uint32_t)strlen(small)) * 6, small, 2, SCR_FG), "(%d) not %s", line, small);
    const char *w = strcmp(big, "DONE") ? "DO NOT POWER OFF" : "";
    CHECK(text_at(6, SCR_POWER_Y, 19, (19 - (uint32_t)strlen(w)) * 6, w, 2, SCR_FG), "(%d) power line", line);
    CHECK(lit_rows() == rows && dark_from(rows), "(%d) lit %u rows, not %u, or the rest not dark", line, lit_rows(), rows);
}
static void ticks(uint32_t n) { while (n--) ldr_screen_tick(); }
static const char *dir;
static void ppm(const char *name)
{
    char p[512];
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = frame[i / 240][i % 240];
        fputc((c >> 11) * 255 / 31, f), fputc((c >> 5 & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
int main(int argc, char **argv)
{
    dir = argc > 1 ? argv[1] : 0;
    memset(frame, 0xAA, sizeof frame);
    ldr_screen_init();
    screen("UPDATING", "DO NOT UNPLUG", 0, 0, __LINE__);
    sent = 0, ticks(SCR_BAND_POLLS - 1);
    CHECK(!sent, "drawn before the band's first step");
    ticks(SCR_BAND_POLLS * 70);
    CHECK(!dark_from(0) && dark_from(70), "the band did not climb");
    ppm("wait");
    ticks(SCR_BAND_POLLS * 3 * (DEN_ROWS + SCR_BAND_H));   /* round and round: never "USB LOST" before an install */
    CHECK(text_at(SCR_BIG_X, SCR_BIG_Y, 8, 0, "UPDATING", 3, SCR_FG), "waiting shown as something else");
    for (uint32_t s = 0; s < DEN_ROWS + SCR_BAND_H; s++) {  /* the install may start at any step: no light left behind */
        ticks(SCR_BAND_POLLS);
        uint32_t keep = scr_band;
        scr_band_clear();
        CHECK(dark_from(0), "the band at %u left light", keep);
        for (uint32_t k = keep > SCR_BAND_H ? keep - SCR_BAND_H : 0; k < keep && k < DEN_ROWS; k++) scr_row(k, 256, 0);
        scr_band = keep;
    }
    ldr_screen_progress(0, 1);
    screen("UPDATING", "DO NOT UNPLUG", 0, 0, __LINE__);
    ldr_screen_heard();
    ldr_screen_progress(42, 100);
    screen("UPDATING", "DO NOT UNPLUG", 42, 42 * DEN_ROWS / 100, __LINE__);
    ppm("half");
    sent = 0;
    ldr_screen_progress(42, 100), ldr_screen_progress(4201, 10000), ldr_screen_progress(10, 100);
    for (int i = 0; i < 10; i++) ticks(SCR_LOST_POLLS - 1), ldr_screen_heard();
    ticks(SCR_LOST_POLLS - 1);
    CHECK(!sent, "%u bytes sent for no change", sent);
    ticks(1);
    screen("USB LOST", "RECONNECT THE CABLE", 42, 42 * DEN_ROWS / 100, __LINE__);
    ppm("lost");
    sent = 0, ticks(10 * SCR_LOST_POLLS);
    CHECK(!sent, "lost: drawn again");
    ldr_screen_heard();
    screen("UPDATING", "DO NOT UNPLUG", 42, 42 * DEN_ROWS / 100, __LINE__);
    for (uint32_t pc = 43; pc <= 100; pc++) ldr_screen_progress(pc, 100), screen("UPDATING", "DO NOT UNPLUG", pc, pc * DEN_ROWS / 100, __LINE__);
    ldr_screen_done();
    screen("DONE", "RESTARTING", 100, DEN_ROWS, __LINE__);
    ppm("done");
    sent = 0, ticks(3 * SCR_LOST_POLLS), ldr_screen_heard();
    CHECK(!sent, "drawn after done");
    CHECK(!outside, "%u pixels outside the panel or their window", outside);
    printf("%s: ldr_screen_test\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
