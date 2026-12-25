/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal (felucca-bsp loader/ldr_screen.c, which this replaces: the panel, the glyphs, the
 * states), the MORPHOGEN authors (the picture) */
/* The update loader's screen, MORPHOGEN's. The picture of the power-on screen (app/boot/dendrite.h) grows as the
 * app is written: it is the progress bar. At 0 % there is the island alone, at 100 % all its branches. Under it
 * "UPDATING" and the percentage, "DO NOT UNPLUG", "DO NOT POWER OFF". Until the host starts, the island's rim breathes
 * (the loader waits, alive). Mid-install, a host silent for 2 s: "USB LOST", "RECONNECT THE CABLE", the picture and the
 * percentage kept; its next frame turns the lines back. At the end "DONE", "RESTARTING", without the power warning, and the FM-1
 * starts with the same picture. Drawn only when something changes.
 * tools/build.py puts this file in the place of felucca-bsp's when it builds the loader; the rest of the loader, all
 * that touches the flash, is felucca-bsp's as it is. The functions loader.c calls are the same five.
 * The picture is drawn a row at a time between the USB polls, only the pixels that change: a row is 0.3 ms at most.
 * Part of loader.c's single unit; every buffer is in RAM (the SPI DMA reads RAM only). */
#ifndef LDR_SCREEN_TEST                             /* (tests/ldr_screen_test.c brings a model of the panel) */
#include "../boards/fm1/fm1_lcd_hw.h"
#endif
#include "../boards/fm1/fm1_lcd_init.h"
#include "dendrite.h"

#define SCR_BG 0x0000u
#define SCR_FG 0xFFFFu
#define SCR_HI 0xFDEBu                              /* amber */
#define SCR_BIG_Y 177u
#define SCR_BIG_X 12u
#define SCR_PC_X 162u
#define SCR_SMALL_Y 203u
#define SCR_POWER_Y 222u
#define SCR_LOST_POLLS 4000u                        /* 2 s of loader.c's 0.5 ms USB polls without a frame */
#define SCR_BREATH_POLLS 100u                       /* before the install, a step of the rim's breath: 50 ms of polls */
#define SCR_BREATH 48u                              /* its deepest, of DEN_FULL */
#define SCR_ROW_POLLS 4u                            /* a row of the picture every 2 ms of polls */
/* the picture, its distances and their costs (114 KB): the RAM between the loader's own (it ends below: tools/build.py checks) and its
 * stacks, which nothing else uses here */
#ifndef LDR_SCREEN_TEST
#define SCR_PIC ((uint16_t *)0x01C20000u)
#else
static uint16_t scr_test_ram[240u * DEN_ROWS + DEN_W * DEN_H * 3u / 2u];
#define SCR_PIC scr_test_ram
#endif
#define SCR_FAR (SCR_PIC + 240u * DEN_ROWS)

static uint16_t scr_strip[240u * 21u];              /* one line of text, byte-swapped (the panel takes MSB first) */
static uint8_t scr_small[14];                       /* 14: a gamma curve (fm1_lcd_init.h) */
static uint16_t scr_was[240];                       /* a row as it stands on the panel */
static uint16_t scr_rows[DEN_ROWS];                 /* each row's level on the panel */
static uint32_t scr_level, scr_next;                /* the level wanted; the row to look at next */
static uint32_t scr_pc;                             /* the percentage drawn */
static uint32_t scr_quiet;                          /* polls since the host's last frame */
static uint32_t scr_wait, scr_breath;               /* polls waiting; the breath's step */
static uint8_t scr_on, scr_armed;                   /* armed: an install has started */
static uint8_t scr_state;                           /* 0 updating, 1 USB lost, 2 done */

/* 5x7 glyphs, a row a byte (bit 4 = left) */
static const struct { char c; uint8_t rows[7]; } SCR_FONT[] = {
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { '%', { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'N', { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } },
};

static void scr_cmd(uint8_t c)
{
    fm1_lcd_send_cmd(c);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}

static void scr_data(const void *p, uint32_t n)     /* n > 0 */
{
    fm1_lcd_send_data(p, n);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}

static void scr_window(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    scr_small[0] = (uint8_t)(x0 >> 8); scr_small[1] = (uint8_t)x0;
    scr_small[2] = (uint8_t)(x1 >> 8); scr_small[3] = (uint8_t)x1;
    scr_cmd(0x2A);
    scr_data(scr_small, 4);
    scr_small[4] = (uint8_t)(y0 >> 8); scr_small[5] = (uint8_t)y0;
    scr_small[6] = (uint8_t)(y1 >> 8); scr_small[7] = (uint8_t)y1;
    scr_cmd(0x2B);
    scr_data(scr_small + 4, 4);
    scr_cmd(0x2C);
}

static uint16_t scr_swap(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }

static void scr_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, n = w * h, k = 240u * 21u;
    for (i = 0; i < k && i < n; i++)
        scr_strip[i] = scr_swap(c);
    scr_window(x, y, x + w - 1u, y + h - 1u);
    for (; n; n -= k) {
        if (k > n)
            k = n;
        scr_data(scr_strip, k * 2u);
    }
}

/* one line at x0 in a box of cols characters, the box cleared: a shorter line put over a longer one leaves nothing
 * behind; scale <= 3 */
static void scr_text(uint32_t x0, uint32_t y, const char *s, uint32_t scale, uint32_t cols, uint32_t pad, uint16_t c)
{
    uint32_t len = 0, i, r, b, sx, sy, w = cols * 6u * scale - scale;
    while (s[len])
        len++;
    for (i = 0; i < w * 7u * scale; i++)
        scr_strip[i] = scr_swap(SCR_BG);
    for (i = 0; i < len; i++) {
        const uint8_t *g = 0;
        uint32_t f;
        for (f = 0; f < sizeof SCR_FONT / sizeof SCR_FONT[0]; f++)
            if (SCR_FONT[f].c == s[i])
                g = SCR_FONT[f].rows;
        if (!g)
            continue;                               /* a space */
        for (r = 0; r < 7u; r++)
            for (b = 0; b < 5u; b++)
                if (g[r] & (0x10u >> b))
                    for (sy = 0; sy < scale; sy++)
                        for (sx = 0; sx < scale; sx++)
                            scr_strip[(r * scale + sy) * w + pad + (i * 6u + b) * scale + sx] = scr_swap(c);
    }
    scr_window(x0, y, x0 + w - 1u, y + 7u * scale - 1u);
    scr_data(scr_strip, w * 7u * scale * 2u);
}

static void scr_line(uint32_t y, const char *s)     /* a small one, centred: 19 characters at most (227 px) */
{
    uint32_t len = 0;
    while (s[len])
        len++;
    scr_text(6, y, s, 2, 19, (19u - len) * 6u, SCR_FG);
}

/* the big line, the small one, and the power warning under it but at the end */
static void scr_lines(const char *big, const char *small, uint32_t warn)
{
    scr_text(SCR_BIG_X, SCR_BIG_Y, big, 3, 8, 0, SCR_FG);   /* "UPDATING", "USB LOST", "DONE" */
    scr_line(SCR_SMALL_Y, small);                   /* "DO NOT UNPLUG", "RECONNECT THE CABLE", "RESTARTING" */
    scr_line(SCR_POWER_Y, warn ? "DO NOT POWER OFF" : "");
}

static void scr_percent(uint32_t pc)                /* "0%" .. "100%", its end at the right */
{
    char t[5], *p = t;
    if (pc >= 100u)
        *p++ = '1';
    if (pc >= 10u)
        *p++ = (char)('0' + pc / 10u % 10u);
    *p++ = (char)('0' + pc % 10u);
    *p++ = '%';
    *p = 0;
    scr_text(SCR_PC_X, SCR_BIG_Y, t, 3, 4, (4u - (uint32_t)(p - t)) * 18u, SCR_HI);
}

/* the next row that is not at the level yet, its changed pixels; 0: all are */
static int scr_paint(void)
{
    uint32_t n;
    for (n = 0; n < DEN_ROWS; n++) {
        uint32_t y = scr_next, x0 = 0, x1 = 240;
        scr_next = y + 1u < DEN_ROWS ? y + 1u : 0u;
        if (scr_rows[y] == scr_level)
            continue;
        den_line(SCR_PIC, SCR_FAR, y, scr_rows[y], scr_was);
        den_line(SCR_PIC, SCR_FAR, y, scr_level, scr_strip);
        scr_rows[y] = (uint16_t)scr_level;
        while (x0 < x1 && scr_was[x0] == scr_strip[x0])
            x0++;
        while (x1 > x0 && scr_was[x1 - 1u] == scr_strip[x1 - 1u])
            x1--;
        if (x0 < x1) {
            scr_window(x0, y, x1 - 1u, y);
            scr_data(scr_strip + x0, (x1 - x0) * 2u);
        }
        return 1;
    }
    return 0;
}

static void ldr_screen_init(void)
{
    uint32_t i, k;
    fm1_lcd_hw_init();                              /* pins, backlight on, SPI1 */
    fm1_delay_ms(20);
    for (i = 0; i < sizeof FM1_LCD_INIT; i += 2u + FM1_LCD_INIT[i + 1u]) {   /* the panel's setup */
        const uint8_t *c = &FM1_LCD_INIT[i];
        if (c[0] == FM1_LCD_INIT_WAIT) {
            fm1_delay_ms(c[2]);
            continue;
        }
        scr_cmd(c[0]);
        for (k = 0; k < c[1]; k++)                  /* to RAM first: the SPI DMA reads RAM only */
            scr_small[k] = c[2u + k];
        if (c[1])
            scr_data(scr_small, c[1]);
    }
    scr_fill(0, 0, 240, 240, SCR_BG);
    den_make(SCR_PIC, SCR_FAR, (uint8_t *)(SCR_FAR + DEN_W * DEN_H), 0);
    for (i = 0; i < DEN_ROWS; i++) {
        den_line(SCR_PIC, SCR_FAR, i, 0, scr_strip);
        scr_rows[i] = 0;
        scr_window(0, i, 239, i);
        scr_data(scr_strip, 480);
    }
    scr_lines("UPDATING", "DO NOT UNPLUG", 1);
    scr_percent(0);
    scr_cmd(0x29);                                  /* DISPON */
    scr_on = 1;
}

/* the picture and the percentage only grow: a resumed install starts below what is shown and keeps it */
static void ldr_screen_progress(uint32_t done, uint32_t total)
{
    uint32_t level, pc, i;
    if (!scr_on || !total)
        return;
    if (!scr_armed)                                 /* the install starts: the breath ends */
        scr_level = 0;
    scr_armed = 1;
    level = done >= total ? DEN_FULL : done / 16u * DEN_FULL / (total / 16u + 1u);     /* < 2^32: total <= 2 MiB */
    pc = done >= total ? 100u : done * 100u / total;
    if (level > scr_level)
        scr_level = level;
    for (i = 0; i < 12u && scr_paint(); i++)     /* (4 ms at most, by a sector that takes 50 or more) */
        ;
    if (pc > scr_pc) {
        scr_percent(pc);
        scr_pc = pc;
    }
}

/* a frame from the host (cheap: called for each one) */
static void ldr_screen_heard(void)
{
    scr_quiet = 0;
    if (scr_state == 1u) {
        scr_state = 0;
        scr_lines("UPDATING", "DO NOT UNPLUG", 1);
    }
}

/* one USB poll (0.5 ms) without a frame: before the install the rim breathes; an install whose host stays silent 2 s is
 * shown lost, once */
static void ldr_screen_tick(void)
{
    if (!scr_on)
        return;
    if (!scr_armed) {
        if (++scr_wait % SCR_BREATH_POLLS == 0u) {
            scr_breath = scr_breath < 47u ? scr_breath + 1u : 0u;
            scr_level = (scr_breath < 24u ? scr_breath : 48u - scr_breath) * SCR_BREATH / 24u;
        }
        if (scr_wait % SCR_ROW_POLLS == 0u)
            scr_paint();
        return;
    }
    if (++scr_wait % SCR_ROW_POLLS == 0u)
        scr_paint();
    if (scr_state || ++scr_quiet < SCR_LOST_POLLS)
        return;
    scr_state = 1;
    scr_lines("USB LOST", "RECONNECT THE CABLE", 1);
}

/* written and verified: the app starts next */
static void ldr_screen_done(void)
{
    if (!scr_on)
        return;
    ldr_screen_progress(1, 1);
    while (scr_paint())
        ;
    scr_state = 2;
    scr_lines("DONE", "RESTARTING", 0);
}
