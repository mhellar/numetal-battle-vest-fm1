/* SPDX-License-Identifier: GPL-3.0-only */
/* The BATTLE VEST core: NU//METAL SKRATCHMASTER: BATTLE VEST EDITION by Mark Hellar, unmodified (cores/BattleVest), in
 * its host mode over battlevest_host.c and the Dinghy family glue (dinghy_pre.h, dinghy_glue.h).
 *   audio in   ain1 -> the firmware's USB audio in: what GRAB and REC take, and what passes through to the output.
 *              The host gives a block before each audio(); the firmware renders 256 frames at a time, so a ring sits
 *              between them (256 frames before it starts)
 *   the jog    SELECT: 4 transitions a detent, stamped with the pass's ms, as the firmware's own host mode
 *   settings   the device's sector; flash_sync presses nothing: the main loop saves when silent, as on the FM-1
 *   SysEx      in: ota.c's identity (FM-1_995). Not here: the screen mirror (the host has the screen), the TRS jack */
#define DINGHY_HOST 1
#include "dinghy_pre.h"

#include "dinghy.c"

#include "exit_end.h"

#define FM1CORE_BV_RING 8192u
static int16_t fm1core_bv_ring[FM1CORE_BV_RING][2];
static uint32_t fm1core_bv_w, fm1core_bv_r;
static uint8_t fm1core_bv_on;
void fm1core_audio_in(const int16_t *stereo, uint32_t frames)
{
    uint32_t i;
    for (i = 0; i < frames; i++, fm1core_bv_w++) {
        fm1core_bv_ring[fm1core_bv_w % FM1CORE_BV_RING][0] = stereo[2u * i];
        fm1core_bv_ring[fm1core_bv_w % FM1CORE_BV_RING][1] = stereo[2u * i + 1u];
    }
    if (fm1core_bv_w - fm1core_bv_r > FM1CORE_BV_RING)   /* (nobody rendered: the oldest goes) */
        fm1core_bv_r = fm1core_bv_w - FM1CORE_BV_RING;
}
void fm1core_audio_in_info(uint32_t state, uint32_t latency_frames)
{
    (void)latency_frames;
    if (!state) {
        fm1core_bv_r = fm1core_bv_w;
        fm1core_bv_on = 0;
    }
}
static void fm1core_bv_render(int32_t *o, uint32_t frames, int32_t q12)
{
    const uint32_t have = fm1core_bv_w - fm1core_bv_r;
    uint32_t i;
    if (!fm1core_bv_on && have >= frames + 128u) fm1core_bv_on = 1;
    if (have < frames) fm1core_bv_on = 0;
    usb_in_live = fm1core_bv_on;
    if (fm1core_bv_on)
        for (i = 0; i < frames; i++, fm1core_bv_r++) {
            usb_in_buf[2u * i] = fm1core_bv_ring[fm1core_bv_r % FM1CORE_BV_RING][0];
            usb_in_buf[2u * i + 1u] = fm1core_bv_ring[fm1core_bv_r % FM1CORE_BV_RING][1];
        }
    else
        memset(usb_in_buf, 0, sizeof usb_in_buf);
    memset(o, 0, (size_t)frames * 2u * sizeof *o);
    app_audio(o, frames);
    for (i = 0; i < 2u * frames; i++) {
        const int32_t v = (int32_t)(((int64_t)o[i] * q12) >> 12);
        o[i] = v > 32767 ? 32767 : v < -32767 ? -32767 : v;
    }
}
#define FM1CORE_DG_RENDER(o, frames, q12) fm1core_bv_render((o), (frames), (q12))

static void fm1core_dg_hal_in(uint32_t notes, uint32_t held, uint32_t down, uint32_t up, const int32_t *enc)
{
    uint32_t i;
    fm1_in.notes = notes;
    fm1_in.buttons = held;
    host_edges |= down;
    host_rel |= up;
    for (i = 0; i < 7u; i++)
        host_enc[i] += enc[i];
    if (enc[ENC_SELECT])
        host_jog(4 * enc[ENC_SELECT]);
}
static uint8_t fm1core_dg_led_level(uint32_t id) { return id < 64u && (host_leds >> id & 1u) ? FM1P_LED_LIT : FM1P_LED_OFF; }
static int fm1core_dg_midi_put(uint8_t st, uint8_t d1, uint8_t d2)
{
    if (mq_w - mq_r >= 64u)
        return 0;
    mq[mq_w % 64u][0] = st;
    mq[mq_w % 64u][1] = d1;
    mq[mq_w % 64u][2] = d2;
    mq_w++;
    return 1;
}
static void fm1core_dg_stores_load(void) {}     /* (the settings are the NOR image itself) */
static void fm1core_dg_stores_poll(void) {}
static int fm1core_dg_sync(void) { return 1; }  /* (app_main's settings are its own locals: saved by its loop, or SAVE) */
static void fm1core_dg_info(char *buf, uint32_t n)
{
    static const char *const ST[] = {"empty", "recording", "playing", "overdub", "stopped"};
    uint32_t st;
    if (!lp.dsp) {
        snprintf(buf, n, "booting");
        return;
    }
    st = (uint32_t)pd_looper_state(lp.state);
    snprintf(buf, n, "loop %s %u frames, demo %u, input %s", st < 5u ? ST[st] : "?", (unsigned)pd_looper_length(lp.state),
             (unsigned)p_demo, usb_in_live ? "live" : "none");
}
#define FELUCCA_ID "FM-1_995"                   /* tools/build.py PRODUCT */
#define FM1CORE_DG_OTA_C "../../cores/BattleVest/firmware/src/ota.c"
#define FM1CORE_DG_SYSEX_IN(p, n) fm1core_dg_ota_frame((p), (n))
/* the glue compares the whole screen only after a draw (it did every ms: three quarters of the run) */
static int fm1core_bv_drawn(void) { const int d = host_drawn; host_drawn = 0; return d; }
#define FM1CORE_DG_FB_DRAWN() fm1core_bv_drawn()
#include "dinghy_glue.h"
