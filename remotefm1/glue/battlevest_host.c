/* SPDX-License-Identifier: GPL-3.0-only */
/* BATTLE VEST's fake FM-1 for core_battlevest.c, in place of its tests/host.c (mapped here with -ivfsoverlay: the
 * firmware tree stays unmodified). The shape is that file's (Dinghy's, zvenson; Mark Hellar's), minus the script, the
 * files and main(), with the panel, the settings (the device's "DNGY" sector at 0xFC000), the MIDI and the audio
 * input the glue drives. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef APP_NAME
#define APP_NAME "BATTLE VEST"
#endif
#ifndef APP_VER
#define APP_VER "0.0"
#endif
#define FS 44100u
#define HALF_FRAMES 256u
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")

static volatile uint32_t fm1_ms;
static struct { uint32_t notes, buttons; } fm1_in;
static uint32_t host_edges, host_rel;
static uint32_t fm1_input_edges(uint32_t *released) { uint32_t b = host_edges; host_edges = 0; *released = host_rel; host_rel = 0; return b; }
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t host_enc[8];
#define FM1_JOG_N 64u
static struct { uint32_t t; int32_t d; } fm1_jog[FM1_JOG_N];
static uint32_t fm1_jog_w;
static void host_jog(int32_t d)
{
    const int32_t s = d < 0 ? -1 : 1;
    for (; d; d -= s, fm1_jog_w++) { fm1_jog[fm1_jog_w % FM1_JOG_N].t = fm1_ms; fm1_jog[fm1_jog_w % FM1_JOG_N].d = s; }
}
static int32_t fm1_enc_take(uint32_t e) { int32_t v = host_enc[e & 7u]; host_enc[e & 7u] = 0; return v; }
static uint64_t host_leds;                      /* bit id: 0..13 buttons, 14..40 keys */
static void fm1_led_key(uint32_t id, int on) { if (id < 64u) { if (on) host_leds |= (uint64_t)1 << id; else host_leds &= ~((uint64_t)1 << id); } }

static uint16_t fb[240 * 240];
static uint8_t host_drawn = 1;                   /* something was drawn since the glue last looked */
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    host_drawn = 1;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    host_drawn = 1;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
}
#define CV_MAX (240u * 64u)
#include "gfx.c"

#define SETTINGS_AT 0x000FC000u                 /* platform.c */
static int settings_load(void *p, uint32_t n) { return fm1core_dg_sector_load(SETTINGS_AT, p, n); }
static int settings_save(const void *p, uint32_t n) { return fm1core_dg_sector_save(SETTINGS_AT, p, n); }

static uint8_t midi_trs;                        /* (all MIDI is the host's: USB) */
static uint8_t mq[64][3];
static uint32_t mq_w, mq_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2];
    mq_r++;
    return 1;
}
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2) { fm1core_dg_midi_out(st, d1, d2); }

/* the computer's audio, a render's worth (usb.c's names); core_battlevest.c fills it from the host's input */
static int32_t usb_in_buf[2u * HALF_FRAMES];
static volatile uint32_t usb_in_live;

static void app_audio(int32_t *out, uint32_t n);
static void app_main(void);
static void platform_poll(void) { fm1core_dg_poll(); }
