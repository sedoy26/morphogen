/* SPDX-License-Identifier: MPL-2.0 */
/* MORPHOGEN: the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "MORPHOGEN"
#define APP_SPLASH                        /* app_splash: the picture at power-on */
#define APP_BLOCK 256u                    /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 40u)        /* drawing in strips: the worlds 12 rows at a time, the bars 20 and 40 */
#define APP_OVERLOAD                      /* app_overload: a render past 90 % of its time sheds voices */
#define APP_HOST_EXPECT                   /* app_expect: the host simulator's checks */
#define APP_HOST_CMD                      /* app_host_cmd: the host's "badstart" */

/* the store: the session (scenes 1 .. 8 and the settings), the platform's panel calibration, scenes 9 .. 16, 17 .. 24 (the
 * objects' numbers kept from release to release: the new one last) */
enum { OBJ_SESSION, OBJ_PANEL, OBJ_BANK2, OBJ_BANK3, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDA000u, 0xD8000u}

void app_splash(void);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_overload(void);
int app_expect(const char *what, int *got);
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
