/* SPDX-License-Identifier: GPL-3.0-only */
/* NU//METAL SKRATCHMASTER: TOUGH GUY VEST EDITION: SKRATCHMASTER distilled to one real record. For the M-VAVE FM-1, on Dinghy.
 * What the computer plays over USB rolls onto a tape all the time (44.1 kHz, 4-bit ADPCM, 13 s); GRAB makes the last
 * bars of it the loop, and the loop is the record: cut on the keys, scratched, frozen, spun back, always back on the
 * beat. The tape and the deck are NIGHTSHADE's (Pendel's pd_looper and pd_deck, src/pd/); the knobs' effects, the
 * technique scores and the look come from NU//METAL. No voice, no drums, no 8-bit words. Integer only: no FPU.
 *
 *   KEYS       1..16   the loop's slices, cut at its hits: tap = play it, HOLD = scratch it (the technique)
 *              17..21  held: FREEZE REVERSE HALF CHOP RISER
 *              22..27  held, a technique where the needle is: CHIRP TRANSFORM FLARE ORBIT CRAB SCRIBBLE
 *              (stop the loop with GLO and the slices play alone)
 *
 *   encoder    turn                               HOME held + turn: SETTINGS
 *   SELECT     JOG: the hand on the record        BPM (no clock, no loop)
 *   ALGORITHM  TECHNIQUE (17 + COMBO)             REACH
 *   KNOB1      FILTER (low-pass .. open .. high)  IN (the computer in the mix)
 *   KNOB2      ECHO                               TAPE (the loop's level)
 *   KNOB3      CRUSH                              HAND (the scratch's level over the loop)
 *   KNOB4      VERB                               JOG: 100 % = the record's own 33 1/3 rpm
 *   PRESETS    GRAB LENGTH, 1 beat .. 4 bars      TORQUE
 *   EDIT held + KNOB1 TECHNIQUE, KNOB2 CUT (ms, where a GRAB cuts), KNOB3 GRAB LENGTH, KNOB4 IN (a big wheel on SELECT
 *   covers the knobs beside it)
 *
 *   button     tap / hold                         EDIT held +
 *   PLAY       GRAB (lit: sound is coming in)     AUTO LEVEL: every source as loud, the loop as loud as the source
 *   REC        record, close, overdub, play       DEMO BEAT (something to grab with no computer)
 *   GLO        loop stop / play; held 2 s: clear  DROP: GRID (back on the beat) / FREE (from where the hand left it)
 *   ARP        BACKSPIN                           -
 *   SEQ        BRAKE (again: power on)            -
 *   ENV        CLOUD on / off (the jog walks it)  WEAR: the tape wears as it plays
 *   LFO        held: CUT, the fader on 32nds      EVOLVE: slices drift about
 *   SEL        held: RATCHET, 1/16 then 1/32      HAMSTER
 *   FX         tap, or held: PUNCH (below)        DRY, while held
 *   OCT- OCT+  the deck's pitch                   GRAB LENGTH
 *   HOME       held: SETTINGS; tap: pitch 0
 *   SAVE       save now                           SYNC: FOLLOW / OFF
 *
 *   PUNCH      16 effects on the whole mix, the computer too, while a key is down; the WHEEL turns the one held last
 *              1 STUTTER  2 BUILD   3 REVERSE  4 STOP      (time: 1..6, the newest wins; the rest stack)
 *              5 SCRATCH  6 PITCH   7 GATE     8 PUMP      SCRATCH: the wheel scratches the mix itself, no GRAB
 *              9 LOWPASS 10 HIPASS 11 COMB    12 RING
 *             13 CRUSH   14 FOLD   15 ECHO    16 SPACE     ECHO, SPACE: the tail rings on after
 *              + EDIT: what is held stays (tap its key: off).  REC: MOTION, the punches written into the loop, over and
 *              over; again: it plays them; held: clear
 *
 *   GRAB       with no clock it hears the beat (the tempo shows as HEARD) and cuts on the one nearest the press
 *
 *   MIDI       clock in (USB, TRS) sets the tempo; Start the bar. A GRAB then takes whole bars, REC starts on the bar.
 *              Notes 48..74 = the keys, 80..95 = PUNCH. CC 118 = GRAB, CC 119 = asks the load; CC 20 21 22 out: the deck, for visuals.
 *
 * Built on Dinghy / Felucca / SLOOP and Pendel, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hugelton Instruments. */
#define APP_NAME "TOUGH GUY VEST"
#include "platform.c"
#include "pd/pd_dsp.h"
#include "pd/pd_looper.h"
#include "pd/pd_deck.h"

#define POOL __attribute__((section(".pool")))
#define CLIP(x) ((x) > 32767 ? 32767 : (x) < -32767 ? -32767 : (x))
#define CLAMP16(x) ((x) > 65535 ? 65535 : (x) < -65535 ? -65535 : (x))
#define CLAMP17(x) ((x) > 120000 ? 120000 : (x) < -120000 ? -120000 : (x))
#ifdef DINGHY_HOST
#define irq_save() 0u
#define irq_restore(f) (void)(f)
#define UO_TGT 0u
#endif

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t soft(int32_t x)                  /* clamp, then a cubic: round at the top */
{
    int32_t x3;
    x = CLIP(x);
    x3 = (((x * x) >> 15) * x) >> 15;
    return (3 * x - x3) >> 1;
}

/* =========================================================================== the tape and the deck */
#define ARENA (292u * 1024u)                    /* the 13 s tape (295,612 B) and the two states */
static uint8_t arena_mem[ARENA] POOL __attribute__((aligned(8)));
static pd_node lp, dk;                          /* PD_LOOPER, PD_DECK */

/* the time, in frames since power-on, as the audio counts it; clk_now() is where it is between two renders */
static volatile uint32_t clock_s, blk_s, blk_tick;   /* clock_s: the tape's count; blk_s, blk_tick: the last render's start */
static uint32_t clk_now(void)
{
#ifdef DINGHY_HOST
    return fm1_ms * 441u / 10u;
#else
    uint32_t f = irq_save(), s = blk_s, t = blk_tick, us;
    irq_restore(f);
    us = (fm1_ticks() - t) / FM1_TICKS_PER_US;
    return s + (us > 20000u ? 20000u : us) * 22059u / 500000u;
#endif
}

#define IN_LAG UO_TGT                            /* a sound from the computer is on the tape this long after its tick */

/* how far t is past the bar b0, round m. The bar may be ahead of the tape's count (a tick just came): signed */
static uint32_t since(uint32_t t, uint32_t b0, uint32_t m)
{
    const int32_t d = (int32_t)(t - b0) % (int32_t)m;
    return (uint32_t)(d < 0 ? d + (int32_t)m : d);
}

/* the app -> the audio */
static volatile uint32_t p_filt = 7, p_echo, p_crush, p_verb, p_beat = 22050, p_demo;
static volatile int32_t p_in = 32767, p_level = 4096;
static volatile uint32_t p_ext, p_bar0, p_locked;    /* a clock leads: where its bar began; the loop was cut on it */
/* the audio -> the app */
static volatile uint32_t load_v, in_peak, resyncs;
static volatile uint32_t p_alevel = 1, p_nojog;

/* AUTO LEVEL: one slow gain on what comes in, before the tape and the way out: YouTube, a DAW, a quiet file all sit at
 * the same loudness, and the loop is exactly as loud as what it was cut from. It rests in silence. */
static int32_t al_gain = 4096;                  /* Q12 */
static void auto_level(const int32_t *u, uint32_t n)   /* a render's worth: loudness (the lows count less), the gain it asks */
{
    static int32_t hp, want = 4096;
    static uint32_t avg, cnt, quiet, top;
    uint32_t i, ms = 0, pk = 0;
    for (i = 0; i < n; i++) {
        const int32_t x = (u[2u * i] + u[2u * i + 1u]) >> 1, ax = x < 0 ? -x : x;
        int32_t h;
        hp += (x - hp) >> 6;                    /* ~110 Hz */
        h = (x - hp) >> 2;
        ms += (uint32_t)(h * h) >> 8;
        if ((uint32_t)ax > pk) pk = (uint32_t)ax;
    }
    ms /= n;
    if (pk > top) top = pk; else top -= top >> 11;
    if (ms < 2u || ms < avg >> 12) { if (++quiet > 170u) cnt = 0; }   /* (a second of nothing: the next sound is a new source) */
    else {
        quiet = 0;
        if (cnt < 400u) cnt++;                  /* quick at first, then ~2.3 s */
        avg = cnt == 1u ? ms << 6 : ms << 6 > avg ? avg + ((ms << 6) - avg) / cnt : avg - (avg - (ms << 6)) / cnt;
        want = 5200 * 512 / (int32_t)(pd_isqrt(avg) + 1u);   /* -16 dBFS; the root is rms / 8, the gain Q12 */
        if (top > 256u && want > (int32_t)(31000u * 4096u / top)) want = (int32_t)(31000u * 4096u / top);
        want = clampi(want, 1024, 32768);       /* -12 .. +18 dB */
    }
    {
        const int32_t t = p_alevel ? want : 4096;
        const int32_t st = cnt < 60u ? 5 : 8;   /* a new source: in place in a moment; then so slow it is not heard */
        al_gain += (t - al_gain) / (1 << st);
        if (p_alevel && pk > 256u && al_gain > (int32_t)(31000u * 4096u / pk)) {   /* a loud one after a quiet one: down at */
            al_gain = (int32_t)(31000u * 4096u / pk);                              /* once, before it is heard, and measured anew */
            if (want > 2 * al_gain) cnt = 0;
        }
    }
}

/* the beat, heard: how much louder each 128 frames is than the last (the lows twice), ~6 s of it */
#define ON_HOP 128u
#define ON_N 2048u
static uint16_t on_buf[ON_N];
static volatile uint32_t on_w;                  /* hops written; hop k is on_buf[k % ON_N], its sound at on_t0 + k * ON_HOP */
static volatile uint32_t on_t0;
static void onset(const int32_t *x, uint32_t n)
{
    static uint32_t c, lo, hi, plo, phi;
    static int32_t lp1;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t l, h;
        lp1 += (x[i] - lp1) >> 5;               /* ~220 Hz */
        l = lp1 >> 4; h = (x[i] - lp1) >> 4;
        lo += (uint32_t)(l * l); hi += (uint32_t)(h * h);
        if (++c == ON_HOP) {
            const uint32_t a = pd_isqrt(lo), b = pd_isqrt(hi), w = on_w;
            uint32_t v = (a > plo ? 2u * (a - plo) : 0u) + (b > phi ? b - phi : 0u);
            plo = a; phi = b; c = lo = hi = 0;
            on_buf[w % ON_N] = (uint16_t)(v > 60000u ? 60000u : v);
            on_t0 = clock_s + i + 1u - (w + 1u) * ON_HOP;
            RING_PUBLISH();
            on_w = w + 1u;
        }
    }
}
/* the tempo: the onsets against themselves, a few lags a pass (no stall), the beat that also holds over 2 and 4 of it */
#define LAG_LO 118u                             /* 175 BPM */
#define LAG_HI 295u                             /* 70 BPM */
#define LAG_MAX (4u * LAG_HI + 3u)
static int16_t on_wk[ON_N];
static int32_t on_r[LAG_MAX + 1u];
static uint32_t auto_beat, on_lag, on_ran;      /* auto_beat: frames a beat, 0 = not sure */
static uint32_t on_snap(void)                   /* the onsets in time order into on_wk, level and clipped; where they end */
{
    const uint32_t w = on_w;
    uint32_t i, sum = 0;
    for (i = 0; i < ON_N; i++) sum += on_buf[(w + i) % ON_N];
    sum = sum / ON_N + 1u;
    for (i = 0; i < ON_N; i++) {
        const uint32_t v = on_buf[(w + i) % ON_N] * 64u / sum;
        on_wk[i] = (int16_t)((int32_t)(v > 511u ? 511u : v) - 64);
    }
    return w;
}
static int32_t on_peak(uint32_t l, uint32_t r)  /* the best lag within r of l */
{
    uint32_t k, b = l;
    for (k = l - r; k <= l + r; k++) if (on_r[k] > on_r[b]) b = k;
    return (int32_t)b;
}
static void tempo_run(uint32_t now)
{
    uint32_t k, i;
    if (!on_lag) {
        if (on_w < ON_N || now - on_ran < 400u) return;
        on_ran = now;
        on_snap();
        on_lag = LAG_LO - 2u;
        for (on_r[0] = 0, i = 0; i < ON_N; i++) on_r[0] += on_wk[i] * on_wk[i];
        on_r[0] /= (int32_t)ON_N;
    }
    for (k = 0; k < 40u && on_lag <= LAG_MAX; k++, on_lag++) {
        int32_t s = 0;
        for (i = on_lag; i < ON_N; i++) s += on_wk[i] * on_wk[i - on_lag];
        on_r[on_lag] = s / (int32_t)(ON_N - on_lag);
    }
    if (on_lag > LAG_MAX) {
        int32_t best = 0, y0, y1, y2, d;
        uint32_t bl = 0, l2, l4, nb;
        on_lag = 0;
        for (k = LAG_LO; k <= LAG_HI; k++) {    /* a beat holds over 1, 2 and 4 of itself; near 120 BPM a little likelier */
            const int32_t w = 256 - (k > 172u ? (int32_t)(k - 172u) / 2 : (int32_t)(172u - k));
            const int32_t v = (on_r[k] + on_r[on_peak(2u * k, 1)] + on_r[on_peak(4u * k, 2)]) / 4 * w / 256;
            if (v > best) { best = v; bl = k; }
        }
        if (!bl || best < on_r[0] / 8) { auto_beat = 0; return; }   /* no beat to speak of */
        l2 = (uint32_t)on_peak(2u * bl, 1); l4 = (uint32_t)on_peak(2u * l2, 2);
        if (l4 >= LAG_MAX) l4 = LAG_MAX - 1u;
        y0 = on_r[l4 - 1u]; y1 = on_r[l4]; y2 = on_r[l4 + 1u];
        d = y0 - 2 * y1 + y2;                   /* between the lags: a parabola through the top */
        d = d < 0 ? clampi((y0 - y2) * 16 / d, -16, 16) : 0;
        nb = l4 * 32u + (uint32_t)d;            /* (128 frames a lag, 4 beats) */
        auto_beat = auto_beat && nb > auto_beat - auto_beat / 200u && nb < auto_beat + auto_beat / 200u ? (3u * auto_beat + nb + 2u) / 4u : nb;
    }
}
/* the beat nearest a press at t (up to 0.3 beat ago, or 0.2 to come), by the 8 beats before it */
static uint32_t beat_near(uint32_t t, uint32_t beat)
{
    const uint32_t w = on_snap(), end = on_t0 + w * ON_HOP;   /* on_wk[ON_N] would be at end */
    int32_t e, best = -(1 << 30);
    uint32_t at = t;
    for (e = -(int32_t)(beat * 3u / 10u); e <= (int32_t)(beat / 5u); e += 64) {
        int32_t s = 0, k;
        for (k = 1; k <= 8; k++) {
            const int32_t ago = (int32_t)(end - t) - e + k * (int32_t)beat, i = (int32_t)ON_N - 1 - (ago - 1) / (int32_t)ON_HOP;
            if (ago > 0 && i >= 1 && i < (int32_t)ON_N) s += 2 * on_wk[i] + on_wk[i - 1];
        }
        if (s > best) { best = s; at = t + (uint32_t)e; }
    }
    return at - 64u;                            /* a hair early: the hit whole */
}

/* =========================================================================== the demo beat (NIGHTSHADE's) */
static struct { uint32_t left, step, kph, kinc, rng, sph; int32_t kenv, senv, henv, hp; } dm = {.rng = 0x13579BDFu};
static int32_t demo_tick(void)                  /* a boom bap as if it came in: kick, snare, hat, 16 steps */
{
    static const uint8_t PAT[16] = {5, 4, 4, 1, 6, 4, 5, 4, 4, 5, 1, 12, 6, 4, 4, 5};   /* 1 kick 2 snare 4 hat 8 open */
    int32_t s = 0, n, he;
    if (!dm.left) {
        const uint32_t p = PAT[dm.step & 15u];
        dm.left = p_beat / 4u;
        if (p & 1u) { dm.kenv = 32767; dm.kinc = 15000000u; dm.kph = 0; }
        if (p & 2u) dm.senv = 30000;
        if (p & 4u) dm.henv = p & 8u ? -26000 : dm.step & 1u ? 9000 : 15000;
        dm.step++;
    }
    dm.left--;
    dm.rng = dm.rng * 1664525u + 1013904223u;
    n = (int32_t)(dm.rng >> 17) - 16384;
    if (dm.kenv > 40) {
        s += (pd_sine(dm.kph) * dm.kenv) >> 15;
        dm.kph += dm.kinc;
        dm.kinc -= dm.kinc >> 10;
        if (dm.kinc < 4700000u) dm.kinc = 4700000u;
        dm.kenv -= (dm.kenv >> 12) + 1;
    }
    if (dm.senv > 40) {
        dm.sph += 17500000u;
        s += ((n * 2 + (pd_sine(dm.sph) >> 1)) >> 1) * (dm.senv >> 1) >> 14;
        dm.senv -= (dm.senv >> 10) + 1;
    }
    he = dm.henv < 0 ? -dm.henv : dm.henv;
    if (he > 40) {
        s += ((n - dm.hp) * (he >> 1)) >> 15;
        dm.hp = n;
        he -= (he >> (dm.henv < 0 ? 11 : 8)) + 1;
        dm.henv = dm.henv < 0 ? -he : he;
    }
    return s * 7 / 16;
}

static char *put(char *d, const char *s);
static char *put_u(char *d, uint32_t u);
static char *put_s(char *d, int32_t v);
#include "pd/pd_adpcm.h"
#include "punch.h"
static volatile int32_t p_hand = 794;           /* the platter: samples of record a transition */

/* where the music is: samples into the loop while it plays, else into the clock's bar, else since the punches began */
static uint32_t pu_grid(uint32_t *len)
{
    static uint32_t fr;
    const uint32_t bar = p_beat * 4u;
    pd_loop_view v;
    const int st = pd_looper_state(lp.state);
    pd_looper_view(lp.state, &v);
    *len = bar;
    if (v.len > PD_BLOCK && (st == PD_LOOP_PLAY || st == PD_LOOP_OVERDUB) && !pd_looper_grabbing(lp.state)) {
        *len = v.len;
        return (v.pos + v.len - PD_BLOCK) % v.len;   /* (the block being mixed: it has moved on already) */
    }
    if (p_ext) return since(clock_s, p_bar0, bar);
    fr = !pu_on && !pu_pat_any ? 0u : (fr + PD_BLOCK) % bar;
    return fr;
}

/* =========================================================================== the effects (NU//METAL's), the mix */
#define ECHO_N 12288u                           /* at 22050 Hz: 0.55 s */
static int16_t echo_buf[ECHO_N];
static int32_t ec_read(uint32_t w, int32_t d)   /* the echo's head: d (Q8 samples) behind w, between samples */
{
    const uint32_t p = (w << 8) + (ECHO_N << 8) - (uint32_t)d, a = (p >> 8) % ECHO_N, b = (a + 1u) % ECHO_N;
    return echo_buf[a] + (((echo_buf[b] - echo_buf[a]) * (int32_t)(p & 255u)) >> 8);
}
/* the DJ filter's cutoffs, 2 sin(pi fc / 44100) in Q15: 0..6 low-pass 180 Hz .. 5 kHz, 7..8 open, 9..15 high-pass 120 Hz .. 4 kHz */
static const uint16_t FILT_F[16] = {840, 1400, 2427, 4201, 7457, 12999, 22862, 22862, 560, 560, 1027, 1867, 3268, 5598, 10230, 18424};
static const uint32_t RV_LEN[4] = {1063u, 1277u, 1489u, 1759u};   /* the plate's lines at 22050 Hz: 48..80 ms */
static int16_t rv_line[4][1760] POOL, ap_a[211], ap_b[337];

static void fx_mix(const int32_t *wet, const int32_t *usb, int32_t *out, uint32_t n, int32_t mv)   /* wet: mono; usb, out: stereo */
{
    static int32_t fl, fb, ff = 22862, fmix, crush_v, eL, eR, eL0, eR0, ed = 11025 << 8, e_lp1, e_lp2, e_hp, rvl, rvr;
    static int32_t mdc, mslp, menv, mg = 32767, lim_l[64], lim_r[64], lpk, lgain = 32768, dmp[4], tgain = 4096;
    static int32_t etail, vtail, vdep, vg, duck = 256, bus[2u * PD_BLOCK];
    const uint32_t thr = pu_on >> PU_ECHO & 1u, spc = pu_on >> PU_SPACE & 1u;
    static uint32_t fhp, crush_h, ecph, ew, ai, bi, li[4], lw, lhold;
    const uint32_t filt = p_filt, crush = p_crush, beat = p_beat;
    int32_t echo, verb, send, keep, vkeep;
    const int32_t in_g = p_in, open = filt == 7u || filt == 8u;
    uint32_t i, k;
    int32_t want;
    /* ECHO and SPACE punched: the whole mix goes in while held, and the tail rings on after (its feedback fades by itself) */
    if (thr) etail = (9 + pu_dep[PU_ECHO] * 6 / 127) << 12; else etail -= (etail >> 11) + (etail != 0);
    if (spc) { vtail = 24000; vdep = pu_dep[PU_SPACE] * 60; } else vtail -= (vtail >> 11) + (vtail != 0);
    send = thr ? 14 : (int32_t)p_echo;
    echo = (int32_t)p_echo > etail >> 12 ? (int32_t)p_echo : etail >> 12;
    verb = (int32_t)p_verb * 1400 > vtail ? (int32_t)p_verb * 1400 : vtail;
    keep = 24000 + (vtail > 64 ? vdep : 0); vkeep = spc || p_verb || vtail <= 64;
    want = (int32_t)(beat * 3u / 8u);   /* a dotted 8th, at 22050 Hz */
    while (want > (int32_t)ECHO_N - 64) want >>= 1;
    want <<= 8;
    if (!open) fhp = filt > 8u;
    {                                           /* the bus: 3:1 over -6 dB */
        const int32_t t = menv > 16000 ? ((16000 + (menv - 16000) / 3) * 16384 / menv) << 1 : 32767;
        mg += (t - mg) >> 3;
    }
    for (i = 0; i < n; i++) {
        int32_t x, l, r, eoL, eoR;
        tgain += (p_level > tgain) - (p_level < tgain);
        x = CLAMP17(wet[i]);
        x = CLAMP16(((x >> 2) * tgain) >> 10);
        {                                       /* FILTER: the DJ filter, resonant, slewed */
            int32_t h, y;
            ff += ((int32_t)FILT_F[filt & 15u] - ff) >> 9;
            fmix += ((open ? 0 : 32767) - fmix) >> 8;
            fl += (ff * fb) >> 15;
            fl = CLAMP17(fl);
            h = x - fl - ((fb * 18200) >> 15);
            h = CLAMP16(h);
            fb += (ff * h) >> 15;
            fb = CLAMP16(fb);
            y = fhp ? h : fl;
            y = soft((CLAMP16(y) * 15400) >> 15);
            if (fmix > 255) x += ((y - x) * (fmix >> 2)) >> 13;
        }
        if (crush) {                            /* CRUSH: fewer bits, a lower rate */
            const uint32_t keep = 12u - (crush * 9u >> 4), hold = 1u + (crush >> 1);
            if (++crush_h >= hold) { crush_h = 0; crush_v = x & ~(int32_t)((1u << (16u - keep)) - 1u); }
            x = crush_v;
        }
        if ((ecph ^= 1u) != 0u) {               /* at 22050 Hz: the echo (two heads, answering across), the plate */
            const int32_t lv = (((usb[2u * i] + usb[2u * i + 1u]) >> 1) * in_g) >> 15;
            int32_t y, v, in, d0, d1, d2, d3, s1, s2, s3, s4;
            eL0 = eL; eR0 = eR;
            ed += (want - ed) >> 10;            /* a new tempo: the tape glides there */
            eL = ec_read(ew, ed);
            eR = ec_read(ew, ed - ed / 3);
            e_lp1 += ((eL - e_lp1) * 23650) >> 15;
            e_lp2 += ((e_lp1 - e_lp2) * 23650) >> 15;
            e_hp += ((e_lp2 - e_hp) * 2300) >> 15;
            y = soft((((e_lp2 - e_hp) * (echo * 1950)) >> 15) * 2 / 3);
            y += (soft(((CLAMP16(x + (thr ? lv : 0)) * send) >> 4) * 2) * 14000) >> 15;
            echo_buf[ew] = (int16_t)CLIP(y);
            ew = (ew + 1u) % ECHO_N;

            in = ((CLIP(vkeep ? x + (spc ? lv : 0) : 0) * 9000) >> 15) + ((((eL + eR) >> 1) * 8000) >> 15);
            y = ap_a[ai]; v = in - ((y * 19660) >> 15); ap_a[ai] = (int16_t)CLIP(v); in = y + ((v * 19660) >> 15);
            if (++ai >= sizeof ap_a / 2u) ai = 0;
            y = ap_b[bi]; v = in - ((y * 19660) >> 15); ap_b[bi] = (int16_t)CLIP(v); in = y + ((v * 19660) >> 15);
            if (++bi >= sizeof ap_b / 2u) bi = 0;
            for (k = 0; k < 4u; k++) dmp[k] += ((rv_line[k][li[k]] - dmp[k]) * 22000) >> 15;
            d0 = dmp[0]; d1 = dmp[1]; d2 = dmp[2]; d3 = dmp[3];
            s1 = d0 + d1; s2 = d0 - d1; s3 = d2 + d3; s4 = d2 - d3;   /* Hadamard: every line feeds every line */
            rv_line[0][li[0]] = (int16_t)CLIP(in + ((((s1 + s3) >> 1) * keep) >> 15));
            rv_line[1][li[1]] = (int16_t)CLIP(in + ((((s2 + s4) >> 1) * keep) >> 15));
            rv_line[2][li[2]] = (int16_t)CLIP(in + ((((s1 - s3) >> 1) * keep) >> 15));
            rv_line[3][li[3]] = (int16_t)CLIP(in + ((((s2 - s4) >> 1) * keep) >> 15));
            for (k = 0; k < 4u; k++) if (++li[k] >= RV_LEN[k]) li[k] = 0;
            vg += verb == (int32_t)p_verb * 1400 && !vtail ? verb - vg : (verb - vg) >> 7;
            rvl = (CLAMP16(d0 + (d2 >> 1)) * vg) >> 15;
            rvr = (CLAMP16(d1 + (d3 >> 1)) * vg) >> 15;
            eoL = (eL0 + eL) >> 1; eoR = (eR0 + eR) >> 1;
        } else { eoL = eL; eoR = eR; }
        duck += spc ? (duck > 110) * -1 : duck < 256;   /* SPACE: the dry steps back */
        if (duck != 256) x = (x * duck) >> 8;
        l = x + rvl + ((eoL * 3) >> 2); r = x + rvr + ((eoR * 3) >> 2);
        l = ((CLAMP16(l) * 25000) >> 15) + ((((((usb[2u * i] * in_g) >> 15) * duck) >> 8) * 25000) >> 15);
        r = ((CLAMP16(r) * 25000) >> 15) + ((((((usb[2u * i + 1u] * in_g) >> 15) * duck) >> 8) * 25000) >> 15);
        bus[2u * i] = l; bus[2u * i + 1u] = r;
    }
    {                                           /* PUNCH, on all of it */
        uint32_t glen;
        const uint32_t g = pu_grid(&glen);
        pu_process(bus, n, g, glen, beat, mv, p_hand);
    }
    for (i = 0; i < n; i++) {
        int32_t l = bus[2u * i], r = bus[2u * i + 1u];
        {                                       /* THE MASTER: the lows in mono for the PA, nothing subsonic */
            int32_t mm = (l + r) >> 1, ss = (l - r) >> 1;
            mdc += ((mm << 8) - mdc) >> 8;
            mm -= mdc >> 8;
            mslp += ((ss << 8) - mslp) >> 6;
            ss -= mslp >> 8;
            l = CLAMP16(mm + ss); r = CLAMP16(mm - ss);
        }
        {
            const int32_t al = l < 0 ? -l : l, ar = r < 0 ? -r : r, a = al > ar ? al : ar;
            menv += a > menv ? (a - menv) >> 5 : -(menv >> 13);
            l = (l * mg) >> 15; r = (r * mg) >> 15;
        }
        {                                       /* THE LIMITER: 1.5 ms ahead, a ceiling at -0.8 dBFS */
            int32_t al, ar, pk, gt, ol, or_;
            l = (l * 5360) >> 12; r = (r * 5360) >> 12;   /* (x 25000 / 32768: unity) */
            al = l < 0 ? -l : l; ar = r < 0 ? -r : r; pk = al > ar ? al : ar;
            if (pk >= lpk) { lpk = pk; lhold = 64u; }
            else if (lhold) lhold--;
            else lpk -= (lpk >> 12) + 1;
            gt = lpk > 30000 ? (int32_t)((30000u * 32768u) / (uint32_t)lpk) : 32768;
            lgain += (gt - lgain) >> 3;
            ol = lim_l[lw]; or_ = lim_r[lw];
            lim_l[lw] = CLAMP16(l); lim_r[lw] = CLAMP16(r);
            lw = (lw + 1u) & 63u;
            out[2u * i] = CLIP((ol * (lgain >> 1)) >> 14);
            out[2u * i + 1u] = CLIP((or_ * (lgain >> 1)) >> 14);
        }
    }
}

/* the loop held to the clock: at the loop's seam (it fades there anyway) the playhead goes where the bar says, when it
 * is off by more than 4 ms. The MIDI clock's tempo is only so exact: without this a long set drifts off the grid. */
static void resync(void)
{
    pd_loop_view v;
    int32_t e;
    const uint32_t beat = p_beat;
    if (!p_ext || !p_locked) return;
    pd_looper_view(lp.state, &v);
    if (!v.len || v.pos >= PD_BLOCK || pd_looper_state(lp.state) != PD_LOOP_PLAY || pd_looper_grabbing(lp.state)) return;
    e = (int32_t)since(clock_s + PD_BLOCK, p_bar0, beat) - (int32_t)v.pos;   /* > 0: the loop is late */
    if (e > (int32_t)(beat / 2u)) e -= (int32_t)beat;
    if ((e > 176 || e < -176) && e < (int32_t)(beat / 8u) && e > -(int32_t)(beat / 8u)) {
        pd_looper_seek(lp.state, e > 0 ? v.pos + (uint32_t)e : v.len - (uint32_t)-e);
        resyncs++;
    }
}

static void app_audio(int32_t *out, uint32_t n)
{
    static int32_t al_g = 4096;
    static int32_t in[PD_BLOCK], buf[PD_BLOCK], src[2u * PD_BLOCK];
    uint32_t off, i;
    int32_t pk = (int32_t)in_peak;
#ifndef DINGHY_HOST
    const uint32_t t_in = fm1_ticks();
    const uint32_t t_jog = t_in;
#define JOG_FR(dt) ((int32_t)(dt) / 544)        /* 24 MHz ticks -> frames */
    blk_tick = t_in;
#else
    const uint32_t t_jog = fm1_ms;
#define JOG_FR(dt) ((int32_t)(dt) * 441 / 10)
#endif
    blk_s = clock_s;
    if (!lp.dsp) return;                        /* (before app_main has made them) */
    auto_level(usb_in_buf, n);
    for (off = 0; off < n; off += PD_BLOCK) {
        const int32_t *u = usb_in_buf + 2u * off;
        const uint32_t demo = p_demo;
        int32_t jmv;
        {                                       /* the jog: each transition at its own moment, one render later (read once a */
            static uint32_t jr;                 /* render, they would come in lumps: a waver in the pitch) */
            const uint32_t w = fm1_jog_w;
            int32_t mv = 0;
            RING_PUBLISH();
            if (w - jr > FM1_JOG_N / 2u) jr = w - FM1_JOG_N / 2u;
            while (jr != w && JOG_FR(t_jog - fm1_jog[jr % FM1_JOG_N].t) >= (int32_t)(n - off)) mv += fm1_jog[jr++ % FM1_JOG_N].d;
            if (!p_nojog) pd_deck_hand(dk.state, mv);
            jmv = mv;
        }
        for (i = 0; i < PD_BLOCK; i++) {
            const int32_t d = demo ? demo_tick() : 0;
            int32_t a;
            const int32_t l = (u[2u * i] * al_g) >> 12, r = (u[2u * i + 1u] * al_g) >> 12;
            al_g += al_gain > al_g ? 1 : al_gain < al_g ? -(((al_g - al_gain) >> 5) + 1) : 0;
            src[2u * i] = CLIP(l + d); src[2u * i + 1u] = CLIP(r + d);
            in[i] = (src[2u * i] + src[2u * i + 1u]) >> 1;
            a = in[i] < 0 ? -in[i] : in[i];
            if (a > pk) pk = a;
        }
        onset(in, PD_BLOCK);
        lp.dsp->process(lp.state, in, buf, PD_BLOCK);
        resync();
        dk.dsp->process(dk.state, buf, buf, PD_BLOCK);
        for (i = 0; i < PD_BLOCK; i++) buf[i] -= in[i];   /* the record alone: what comes in has its own way out */
        fx_mix(buf, src, out + 2u * off, PD_BLOCK, jmv);
        clock_s += PD_BLOCK;
    }
    in_peak = (uint32_t)pk;
#ifndef DINGHY_HOST
    {                                           /* the audio load: this half's render time / its length, peak held */
        static uint32_t calls;
        const uint32_t pc = (fm1_ticks() - t_in) * 100u / (HALF_FRAMES * 1000000u / FS * FM1_TICKS_PER_US);
        if (pc > load_v) load_v = pc;
        else if (!(++calls & 63u) && load_v) load_v--;
    }
#endif
}

/* =========================================================================== the screen */
#define C_ACC  RGB(216, 84, 255)                /* NIGHTSHADE's violet */
#define C_TOX  RGB(150, 255, 0)                 /* NU//METAL's green: the needle, what is live */
#define C_GRY  RGB(120, 104, 140)
#define C_TXT  RGB(228, 210, 255)
#define C_DEEP RGB(40, 12, 70)
#define C_MID  RGB(100, 40, 160)
#define C_YEL  RGB(255, 220, 0)
#define C_RED  RGB(255, 50, 70)

static char *put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *put_u(char *d, uint32_t u)
{
    char t[10];
    uint32_t i = 0;
    do t[i++] = (char)('0' + u % 10u); while (u /= 10u);
    while (i) *d++ = t[--i];
    *d = 0;
    return d;
}
static char *put_s(char *d, int32_t v) { *d++ = v < 0 ? '-' : '+'; return put_u(d, (uint32_t)(v < 0 ? -v : v)); }

static void draw_top(const char *now, uint16_t c)
{
    cv_begin(240, 20, C_BLACK);
    cv_text(4, 2, &FONT_S, "TOUGH GUY VEST", C_ACC);
    cv_text(236 - text_w(&FONT_S, now), 2, &FONT_S, now, c);
    cv_rect(0, 19, 240, 1, C_DEEP);
    cv_blit(0, 0);
}
static void draw_big(const char *s, uint16_t c)
{
    if (text_w(&FONT_L, s) <= 236) draw_text_box(0, 22, 240, &FONT_L, s, c, 1);
    else { lcd_fill(0, 22, 240, 36, C_BLACK); draw_text_box(0, 30, 240, &FONT_S, s, c, 1); }
}

static int8_t ring_x[48], ring_y[48];
static void platter(int32_t cx, int32_t cy, uint32_t rot, uint32_t on, uint32_t fader)
{
    uint32_t k;
    for (k = 0; k < 48u; k++) {
        cv_pset(cx + ring_x[k], cy + ring_y[k], C_GRY);
        if (k & 1u) cv_pset(cx + ring_x[k] * 3 / 4, cy + ring_y[k] * 3 / 4, C_DEEP);
        if (!(k % 3u)) cv_pset(cx + ring_x[k] / 2, cy + ring_y[k] / 2, C_MID);
    }
    cv_rect(cx - 6, cy - 6, 13, 13, on ? C_ACC : C_DEEP);
    cv_rect(cx - 1, cy - 1, 3, 3, C_BLACK);
    cv_line(cx, cy, cx + ((pd_sine(rot) * 27) >> 15), cy - ((pd_sine(rot + 0x40000000u) * 27) >> 15), fader > 16000u ? C_TOX : C_GRY);
    cv_line(cx + 30, cy - 30, cx + 22, cy - 6, C_GRY);
    cv_rect(cx + 20, cy - 8, 4, 5, on ? C_TXT : C_GRY);
}

static void score(int32_t x0, int32_t wd, uint32_t t, int32_t head, int ham)   /* a technique: time across, the record up */
{
    const uint32_t cyc = pd_deck_tech_beats(t) << 16;
    int32_t x, py = -1;
    for (x = 0; x < wd; x++) {
        const uint32_t ph = (uint32_t)x * (cyc / (uint32_t)wd);
        const int32_t y = 54 - pd_deck_tech_pos(t, ph) * 46 / 32767;
        const unsigned open = pd_deck_tech_open(t, ph, ham);
        if (py >= 0) cv_line(x0 + x - 1, py, x0 + x, y, open ? (x < head ? C_TXT : C_ACC) : C_DEEP);
        cv_rect(x0 + x, 60, 1, 3, open ? C_ACC : C_DEEP);
        py = y;
    }
    if (head >= 0 && head < wd) cv_rect(x0 + head, 0, 1, 58, C_TOX);
}

/* the middle: the platter and the tape (its peaks as the looper keeps them, the slices marked), or the score */
static uint32_t slice_pt[PD_DECK_SLICES], slice_cnt, wave_max = 255;
static void draw_deck(void)
{
    pd_deck_info di;
    uint32_t len, pos, cap, span, k, head;
    const uint8_t *pk = pd_looper_peek(lp.state, &len, &pos, &cap);
    const int st = pd_looper_state(lp.state);
    const uint32_t rec = st == PD_LOOP_RECORD;
    pd_deck_get_info(dk.state, &di);
    cv_begin(240, 64, C_BLACK);
    platter(34, 32, di.angle, st == PD_LOOP_PLAY || st == PD_LOOP_OVERDUB || di.mode != PD_DK_OFF, di.mode == PD_DK_OFF ? 32767u : di.fader);
    if (di.mode == PD_DK_SCR && di.tech < PD_TECH_COMBO) {
        score(78, 158, di.tech, (int32_t)((di.tech_ph >> 6) * 158u / (pd_deck_tech_beats(di.tech) << 10)), di.hamster);
        cv_text(236 - text_w(&FONT_S, PD_TECH_NAME[di.tech]), 0, &FONT_S, PD_TECH_NAME[di.tech], C_YEL);
        cv_blit(0, 60);
        return;
    }
    span = rec ? cap : len;
    if (st == PD_LOOP_EMPTY) span = 0;
    head = !span ? 999u : (rec || di.mode == PD_DK_OFF ? pos : di.pos) / (span / 160u + 1u);
    for (k = 0; k < 160u && span; k++) {
        const uint32_t per = span / 160u + 1u, a = k * per / PD_LOOPER_BLOCK, e = ((k + 1u) * per - 1u) / PD_LOOPER_BLOCK;
        uint32_t j, m = 0;
        int32_t h;
        if (k * per >= len) break;
        for (j = a; j <= e && j * PD_LOOPER_BLOCK < len; j++) if (pk[j] > m) m = pk[j];
        h = (int32_t)(rec ? m : m * 255u / wave_max) * 28 / 255;
        if (h > 28) h = 28;
        cv_rect(76 + (int32_t)k, 32 - h, 1, 2 * h + 1, rec ? C_RED : k < head ? C_ACC : C_MID);
    }
    cv_rect(76, 32, 160, 1, C_MID);
    if (!rec && span) {
        const uint32_t per = span / 160u + 1u;
        for (k = 0; k < slice_cnt; k++) {
            const uint32_t here = di.mode == PD_DK_SLICE && k == di.slice;
            cv_rect(76 + (int32_t)(slice_pt[k] / per), 0, 1, here ? 64 : 5, here ? C_YEL : C_GRY);
        }
    }
    if (head < 160u) cv_rect(76 + (int32_t)head, 0, 2, 64, C_TOX);
    cv_blit(0, 60);
}

static void draw_cheat(void)                    /* EDIT held: what the buttons do with it */
{
    static const char *const L[8] = {"REC DEMO BEAT", "GLO DROP", "ENV WEAR", "LFO EVOLVE", "SEL HAMSTER", "SAVE SYNC", "OCT GRAB LEN", "PLAY AUTO LVL"};
    uint32_t k;
    cv_begin(240, 64, C_DEEP);
    for (k = 0; k < 8u; k++) cv_text(4 + (int32_t)(k & 1u) * 122, (int32_t)(k >> 1) * 16, &FONT_S, L[k], C_YEL);
    cv_blit(0, 60);
}

static void draw_punch(uint32_t on, uint32_t latch)   /* the 16, as the keys have them; how deep under each */
{
    uint32_t k;
    cv_begin(240, 64, C_BLACK);
    for (k = 0; k < PU_COUNT; k++) {
        const int32_t x = (int32_t)(k & 3u) * 60, y = (int32_t)(k >> 2) * 16;
        const uint32_t lit = on >> k & 1u;
        cv_rect(x + 1, y, 58, 15, lit ? (latch >> k & 1u ? C_YEL : C_TOX) : C_DEEP);
        cv_text(x + 30 - text_w(&FONT_S, PU_NAME[k]) / 2, y - 1, &FONT_S, PU_NAME[k], lit ? C_BLACK : k < 6u ? C_ACC : C_TXT);
        if (k != PU_SCR) cv_rect(x + 1, y + 14, 58 * pu_dep[k] / 127, 1, lit ? C_BLACK : C_MID);
    }
    cv_blit(0, 60);
}

static void draw_grid(uint32_t cur, uint32_t run, uint32_t ext)
{
    uint32_t s;
    cv_begin(240, 20, C_BLACK);
    for (s = 0; s < 16u; s++) {
        const int32_t x = 4 + (int32_t)s * 14 + (int32_t)(s >> 2) * 2;
        cv_rect(x, 6, 12, 8, run && s == cur ? (ext ? C_YEL : C_TOX) : !(s & 3u) ? C_MID : C_DEEP);
    }
    cv_blit(0, 126);
}

typedef struct { const char *label; char val[12]; uint32_t bar, of; } cell_t;
static void cell(cell_t *c, const char *label, uint32_t bar, uint32_t of) { c->label = label; put_u(c->val, bar); c->bar = bar; c->of = of; }
static void cell_draw(int32_t x, int32_t y, int32_t w, const cell_t *c, uint16_t lc)
{
    cv_text(x + 3, y, &FONT_S, c->label, lc);
    cv_text(x + w - 3 - text_w(&FONT_S, c->val), y + 14, &FONT_S, c->val, C_TXT);
    if (c->of) {
        cv_rect(x + 3, y + 30, w - 6, 1, C_DEEP);
        cv_rect(x + 3, y + 30, (int32_t)((uint32_t)(w - 6) * c->bar / c->of), 1, C_ACC);
    }
}
static void draw_knobs(const cell_t *a, const cell_t *c, uint32_t home)
{
    uint32_t k;
    const uint16_t lc = home ? C_YEL : C_GRY;
    cv_begin(240, 64, C_BLACK);
    for (k = 0; k < 4u; k++) cell_draw((int32_t)k * 60, 0, 60, &a[k], lc);
    for (k = 0; k < 3u; k++) cell_draw((int32_t)k * 80, 32, 80, &c[k], lc);
    for (k = 1; k < 4u; k++) cv_rect((int32_t)k * 60, 2, 1, 26, C_DEEP);
    for (k = 1; k < 3u; k++) cv_rect((int32_t)k * 80, 34, 1, 26, C_DEEP);
    cv_blit(0, 150);
}
static int32_t chip(int32_t x, const char *s, uint32_t on, uint16_t c)
{
    const int32_t w = text_w(&FONT_S, s) + 6;
    if (x + w > 240) return x;
    if (on) cv_rect(x, 2, w, 20, c);
    else { cv_rect(x, 2, w, 1, C_DEEP); cv_rect(x, 21, w, 1, C_DEEP); }
    cv_text(x + 3, 4, &FONT_S, s, on ? C_BLACK : C_GRY);
    return x + w + 3;
}

/* =========================================================================== the main loop */
static const char *const GLEN_NAME[5] = {"1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS"};
static const uint16_t JOG_PCT[16] = {25, 30, 40, 50, 60, 70, 80, 90, 100, 115, 130, 150, 175, 200, 250, 300};
static const char *const TORQUE_NAME[4] = {"LOW", "MID", "HIGH", "MAX"};
static const uint8_t KEY_TECH[6] = {PD_TECH_CHIRP, PD_TECH_TRANS, PD_TECH_FLARE, PD_TECH_ORBIT, PD_TECH_CRAB, PD_TECH_SCRIBBLE};
static const uint8_t KEY_LFX[5] = {PD_LFX_FREEZE, PD_LFX_REV, PD_LFX_HALF, PD_LFX_CHOP, PD_LFX_RISER};

static void filt_name(char *v, uint32_t f)
{
    if (f == 7u || f == 8u) put(v, "OPEN");
    else if (f < 7u) put_u(put(v, "LP "), 7u - f);
    else put_u(put(v, "HP "), f - 8u);
}

/* 16 slices (8 of a short loop), each moved to the sharpest rise nearby in the tape's peaks (NIGHTSHADE's) */
static void slice_loop(void)
{
    uint32_t len, pos, cap, nb, n, per, i;
    const uint8_t *pk = pd_looper_peek(lp.state, &len, &pos, &cap);
    slice_cnt = 0;
    if (!len) return;
    nb = (len + PD_LOOPER_BLOCK - 1u) / PD_LOOPER_BLOCK;
    n = nb >= 96u ? 16u : nb >= 16u ? 8u : 1u;
    per = nb / n;
    slice_pt[0] = 0;
    for (i = 1; i < n; i++) {
        const uint32_t g = i * nb / n, a = g > per / 3u ? g - per / 3u : 1u;
        uint32_t e = g + per / 3u, j, bj = g;
        int32_t best = 6;
        if (e >= nb) e = nb - 1u;
        for (j = a; j <= e; j++) {
            const int32_t rise = (int32_t)pk[j] - (int32_t)pk[j - 1u];
            if (rise > best) { best = rise; bj = j; }
        }
        if (bj * PD_LOOPER_BLOCK <= slice_pt[i - 1u]) bj = g;
        slice_pt[i] = bj * PD_LOOPER_BLOCK;
        if (slice_pt[i] <= slice_pt[i - 1u]) slice_pt[i] = slice_pt[i - 1u] + PD_LOOPER_BLOCK;
    }
    slice_cnt = n;
    pd_deck_slices(dk.state, slice_pt, n);
}
static void wave_scale(void)                    /* the picture fills its height; the sound stays as it came */
{
    uint32_t len, pos, cap, i, m = 1;
    const uint8_t *pk = pd_looper_peek(lp.state, &len, &pos, &cap);
    for (i = 0; i * PD_LOOPER_BLOCK < len; i++) if (pk[i] > m) m = pk[i];
    wave_max = m < 24u ? 24u : m;
}

static void app_main(void)
{
    struct {                                    /* what survives a power-off */
        uint8_t ver, filt, echo, crush, verb, style, reach, glen, in, tape, hand, jog, torque, hamster, drop, sync;
        int8_t semi, lag;                       /* lag: ms, where a GRAB on the clock cuts (the computer's own latency) */
        uint16_t bpm;
        uint8_t alevel, spare;
        uint8_t dep[PU_COUNT];                  /* 0.3: how deep each PUNCH is */
    } set = {2, 7, 0, 0, 2, PD_TECH_BABY, 3, 3, 12, 12, 2, 8, 2, 0, 0, 0, 0, 0, 120, 1, 0, {0}}, was;
    pd_arena ar;
    pd_node ln, dn;
    uint32_t prev = 0, k, dirty = 0, t_change = 0, shift = 0, home = 0, home_was = 0, home_turned = 0, t_home = 0;
    uint32_t view_was = ~0u, knobs = 1, chips = 1, top_key = ~0u, big_key = ~0u, grid_key = ~0u, deck_view = ~0u, t_draw = 0, t_score = 0;
    uint32_t t_down[27] = {0}, held_scr = 99, tech_key = 99, lfx_key = 99, midi_keys = 0, midi_pu = 0;
    uint32_t cloud = 0, t_cloud = 0, wear = 0, evolve = 0, t_glo = 0, glo_down = 0, t_toast = 0, toast_on = 0, t_cc = 0, cc_on = ~0u, cc_fd = ~0u, cc_an = ~0u;
    uint32_t loop_len = 0, loop_beat = 0, loop_beats = 0, grab_beats = 0, grab_wait = 0, overdubbed = 0;
    uint32_t punch = 0, layer, fx_down = 0, fx_used = 0, t_fx = 0, pk = 0, latch = 0, fresh = 0, wheeled = 0, top_p = 99, edit_used = 0, t_rec = 0, pun_key = 0, pu_was = 0;
    uint32_t grab_later = 0, grab_t = 0, grab_b = 0, t_grab = 0;
    uint32_t live = 0, t_live = 0, grab_req = 0;
    uint32_t tk_n = 0, tk_first = 0, tk_last = 0, tk_bar = 0, tk_ok = 0, t_tick = 0, ext = 0, ext_beat = 0, bar0 = 0, tbar0 = 0;   /* the clock in */
    char toast[24];

    if (settings_load(&set, sizeof set)) {      /* 0.2's, without the PUNCH depths: kept */
        settings_load(&set, sizeof set - PU_COUNT);
        memcpy(set.dep, PU_DEP0, PU_COUNT);
    }
    for (k = 0; k < PU_COUNT; k++) { if (set.dep[k] > 127u) set.dep[k] = PU_DEP0[k]; pu_dep[k] = set.dep[k]; }
    if (set.ver != 2u || set.filt > 15u || set.echo > 15u || set.crush > 15u || set.verb > 15u || set.style >= PD_TECHS || set.reach > 7u ||
        set.glen > 4u || set.in > 15u || set.tape > 15u || set.hand > 6u || set.jog > 15u || set.torque > 3u || set.semi < -12 ||
        set.semi > 12 || set.lag < -60 || set.lag > 100 || set.bpm < 60u || set.bpm > 180u) {
        set.ver = 2; set.alevel = 1; set.filt = 7; set.echo = set.crush = 0; set.verb = 2; set.style = PD_TECH_BABY; set.reach = 3; set.glen = 3;
        set.in = set.tape = 12; set.hand = 2; set.jog = 8; set.torque = 2; set.semi = set.lag = 0; set.bpm = 120;
    }
    set.alevel = set.alevel != 0; set.hamster = set.hamster != 0; set.drop = set.drop != 0; set.sync = set.sync != 0;

    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 40, 240, &FONT_L, "NU//METAL", C_ACC, 1);
    draw_text_box(0, 74, 240, &FONT_L, "SKRATCHMASTER", C_TOX, 1);
    draw_text_box(0, 108, 240, &FONT_L, "TOUGH GUY VEST", C_YEL, 1);
    draw_text_box(0, 138, 240, &FONT_S, "EDITION", C_YEL, 1);
    draw_text_box(0, 162, 240, &FONT_S, "grab it. scratch it. wreck it.", C_GRY, 1);
    draw_text_box(0, 186, 240, &FONT_S, "HELLAR STUDIOS + CLAUDE", C_TXT, 1);
    draw_text_box(0, 214, 240, &FONT_S, APP_VER, C_MID, 1);

    pd_arena_init(&ar, arena_mem, sizeof arena_mem);
    if (pd_node_make(&ln, &ar, &PD_LOOPER, FS) || pd_node_make(&dn, &ar, &PD_DECK, FS)) {
        draw_text_box(0, 180, 240, &FONT_S, "NO ROOM FOR THE TAPE", C_RED, 1);
        for (;;) platform_poll();
    }
    pd_deck_attach(dn.state, ln.state);
    pd_looper_roll(ln.state, 1);
    for (k = 0; k < 48u; k++) {
        ring_x[k] = (int8_t)((pd_sine(k * 89478485u) * 29) >> 15);
        ring_y[k] = (int8_t)((pd_sine(k * 89478485u + 0x40000000u) * 29) >> 15);
    }
    dk = dn;
    lp.state = ln.state;
    RING_PUBLISH();
    lp.dsp = ln.dsp;                            /* the audio runs from here */
    for (k = fm1_ms; fm1_ms - k < 900u;) platform_poll();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    was = set;
    was.torque = 99;                            /* (the first pass sends the deck everything) */

    for (;;) {
        uint32_t keys, down, up, rel, b, btn, now, st, beat, bar, fx_held;
        int32_t e;
        uint8_t ms, d1, d2;
        pd_deck_info di;
        platform_poll();
        now = fm1_ms;
        btn = fm1_in.buttons;
        shift = btn >> BTN_EDIT & 1u;
        home = btn >> BTN_HOME & 1u;
        if (!shift) edit_used = 0;
        if (edit_used) shift = 0;               /* (EDIT latched a punch: it is not a shift until it is let go) */
        fx_held = shift && (btn >> BTN_FX & 1u);   /* EDIT + FX: DRY */
        if (fx_down && !(btn >> BTN_FX & 1u)) {
            fx_down = 0;
            if (!fx_used && now - t_fx < 350u) { punch = !punch; view_was = ~0u; }
        }
        layer = punch || fx_down;
        if ((shift | home << 1 | fx_held << 2 | layer << 3) != view_was) { view_was = shift | home << 1 | fx_held << 2 | layer << 3; knobs = 1; deck_view = ~0u; }
#define TOAST(name, v) do { char *tp_ = put(toast, name); tp_ = *(name) ? put(tp_, " ") : tp_; put(tp_, v); toast_on = 1; t_toast = now; big_key = ~0u; } while (0)
#define KNOB(id, field, lo, hi, name) if ((e = fm1_enc_take(id)) != 0) { set.field = (uint8_t)clampi(set.field + e, lo, hi); put_u(v, set.field); TOAST(name, v); turned = 1; }

        /* ---- the clock coming in: its beat over a long window (the ticks jitter), its bar */
        while (midi_get(&ms, &d1, &d2)) {
            if (ms >= 0xF8u) {
                const uint32_t t = clk_now();
                if (set.sync) continue;
                if (ms == 0xFAu) { tk_bar = 0; tk_n = 0; continue; }   /* Start: the next tick is the one */
                if (ms != 0xF8u) continue;
                if (tk_n && t - tk_last > FS / 2u) tk_n = 0;
                if (tk_n > 24u) {               /* a new tempo: this tick is far from where the old one puts it */
                    const int32_t off = (int32_t)(t - tk_last) - (int32_t)(ext_beat / 24u);
                    static uint32_t odd;
                    odd = off > (int32_t)(ext_beat / 96u) || off < -(int32_t)(ext_beat / 96u) ? odd + 1u : 0u;
                    if (odd >= 6u) { odd = 0; tk_n = 0; tk_ok = 0; }
                }
                if (!tk_n) tk_first = t;
                tk_last = t; t_tick = now;
                if (tk_n >= 12u) ext_beat = (uint32_t)(((t - tk_first) / tk_n) * 24u + ((t - tk_first) % tk_n) * 24u / tk_n);
                if (tk_n == 1536u) { tk_first += (t - tk_first) / 2u; tk_n = 768u; }   /* the window slides on (a minute or so) */
                if (tk_bar % 24u == 0u && ext_beat) {   /* a beat: the bar's start, eased (a tick may be late) */
                    const uint32_t want = t - tk_bar / 24u * ext_beat, at = bar0 + (tk_bar ? 0u : 4u * ext_beat);
                    const int32_t err = (int32_t)(want - at);
                    bar0 = err > (int32_t)(ext_beat / 16u) || err < -(int32_t)(ext_beat / 16u) ? want : at + (uint32_t)(err / 4);
                }
                if (++tk_n > 24u) tk_ok = 1;
                tk_bar = (tk_bar + 1u) % 96u;
                continue;
            }
            if ((ms & 0xF0u) == 0xB0u && d1 == 118u) { if (d2) grab_req = 1; }
            else if ((ms & 0xF0u) == 0xB0u && d1 == 119u) midi_send(0xB0, 119, load_v > 127u ? 127u : load_v);
            else if (((ms & 0xF0u) == 0x90u || (ms & 0xF0u) == 0x80u) && d1 >= 48u && d1 < 75u) {
                if ((ms & 0x10u) && d2) midi_keys |= 1u << (d1 - 48u);
                else midi_keys &= ~(1u << (d1 - 48u));
            } else if (((ms & 0xF0u) == 0x90u || (ms & 0xF0u) == 0x80u) && d1 >= 80u && d1 < 96u) {
                if ((ms & 0x10u) && d2) midi_pu |= 1u << (d1 - 80u);
                else midi_pu &= ~(1u << (d1 - 80u));
            }
        }
        if ((tk_n || tk_ok) && now - t_tick > 1000u) { tk_n = 0; tk_bar = 0; tk_ok = 0; }
        if (ext != (tk_ok && ext_beat > 8000u && ext_beat < 60000u && bar0)) { ext = !ext; chips = 1; }

        /* ---- the tape: a new loop (a grab that came in, a recording closed), its beat, its slices, its level */
        st = (uint32_t)pd_looper_state(lp.state);
        {
            uint32_t len = pd_looper_length(lp.state);
            if (pd_looper_grabbing(lp.state)) len = 0;
            if (st == PD_LOOP_OVERDUB) overdubbed = 1;
            else if (overdubbed && len) { overdubbed = 0; loop_len = 0; }
            if (len && len != loop_len) {
                if (grab_beats || !loop_beat || len / loop_beats != loop_beat) {
                    if (grab_beats) { loop_beats = grab_beats; }
                    else for (loop_beats = 1; len / loop_beats > FS * 60u / 80u && loop_beats < 64u; ) loop_beats <<= 1;   /* 80 .. 160 BPM */
                    loop_beat = len / loop_beats;
                }
                loop_len = len;
                grab_beats = 0; grab_wait = 0;
                slice_loop();
                wave_scale();
                knobs = chips = 1; deck_view = ~0u;
            } else if (!len) { if (loop_len) { chips = 1; deck_view = ~0u; } loop_len = 0; if (st == PD_LOOP_EMPTY && !grab_beats) loop_beat = 0; }
        }
        if (ext || p_demo || !live) { if (now - t_live > 3000u || ext || p_demo) auto_beat = on_lag = 0; }
        else tempo_run(now);
        beat = ext ? ext_beat : loop_len && loop_beat ? loop_beat : auto_beat ? auto_beat : FS * 60u / set.bpm;
        bar = beat * 4u;
        p_beat = beat; p_ext = ext;
        tbar0 = bar0 + IN_LAG + (uint32_t)((int32_t)set.lag * 44);   /* the bar on the tape */
        p_bar0 = tbar0;
        pd_deck_set_beat(dk.state, loop_len && loop_beat ? loop_beat : beat);
        if (evolve) pd_looper_evolve(lp.state, 1, (loop_len ? loop_beat : beat) / 2u);

        /* ---- the encoders: one layer; HOME held = SETTINGS */
        {
            char v[12];
            uint32_t turned = 0;
            if (home) {
                if ((e = fm1_enc_take(ENC_SELECT)) != 0) { set.bpm = (uint16_t)clampi(set.bpm + e, 60, 180); put_u(v, set.bpm); TOAST("BPM", v); turned = 1; }
                KNOB(ENC_ALGORITHM, reach, 0, 7, "REACH")
                KNOB(ENC_KNOB1, in, 0, 15, "IN")
                KNOB(ENC_KNOB2, tape, 0, 15, "TAPE")
                KNOB(ENC_KNOB3, hand, 0, 6, "HAND +dB")
                if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.jog = (uint8_t)clampi(set.jog + e, 0, 15); put(put_u(v, JOG_PCT[set.jog]), " %"); TOAST("JOG", v); turned = 1; }
                if ((e = fm1_enc_take(ENC_PRESETS)) != 0) { set.torque = (uint8_t)clampi(set.torque + e, 0, 3); TOAST("TORQUE", TORQUE_NAME[set.torque]); turned = 1; }
                if (turned) { home_turned = 1; }
            } else {
                e = fm1_enc_take(ENC_SELECT);   /* (the jog: the audio reads it itself) */
                if (e && top_p < PU_COUNT && top_p != PU_SCR) {   /* a punch is held: the wheel is how deep */
                    char *q = put(v, "");
                    set.dep[top_p] = (uint8_t)clampi(set.dep[top_p] + 4 * e, 0, 127);
                    pu_dep[top_p] = set.dep[top_p];
                    pu_say(q, top_p, set.dep[top_p]);
                    TOAST(PU_NAME[top_p], v); wheeled |= 1u << top_p; dirty = 1; t_change = now;
                }
                if ((e = fm1_enc_take(ENC_ALGORITHM) + (shift ? fm1_enc_take(ENC_KNOB1) : 0)) != 0) {
                    set.style = (uint8_t)clampi(set.style + e, 0, PD_TECHS - 1); TOAST("", PD_TECH_NAME[set.style]);
                    t_score = now; deck_view = ~0u; turned = 1;
                }
                if (shift && (e = fm1_enc_take(ENC_KNOB3)) != 0) { set.glen = (uint8_t)clampi(set.glen + e, 0, 4); TOAST("GRAB", GLEN_NAME[set.glen]); turned = 1; }
                if (shift) KNOB(ENC_KNOB4, in, 0, 15, "IN")
                KNOB(ENC_KNOB1, filt, 0, 15, "FILTER")
                KNOB(ENC_KNOB2, echo, 0, 15, "ECHO")
                KNOB(ENC_KNOB3, crush, 0, 15, "CRUSH")
                KNOB(ENC_KNOB4, verb, 0, 15, "VERB")
                if (shift && (e = fm1_enc_take(ENC_KNOB2)) != 0) { set.lag = (int8_t)clampi(set.lag + e, -60, 100); put(put_s(v, set.lag), " MS"); TOAST("CUT", v); turned = 1; }
                if ((e = fm1_enc_take(ENC_PRESETS)) != 0) { set.glen = (uint8_t)clampi(set.glen + e, 0, 4); TOAST("GRAB", GLEN_NAME[set.glen]); turned = 1; }
            }
            if (turned) { knobs = dirty = 1; t_change = now; }
        }

        /* ---- the buttons */
        b = fm1_input_edges(&rel);
        if (b >> BTN_EDIT & 1u && pk) {         /* EDIT with punches down: they stay */
            latch |= pk; fresh |= pk; edit_used = 1; shift = 0; b &= ~(1u << BTN_EDIT);
            TOAST("PUNCH", "LATCHED");
        }
        if (b >> BTN_FX & 1u && !shift) { fx_down = 1; fx_used = 0; t_fx = now; }
        if (b & ~(1u << BTN_EDIT | 1u << BTN_FX)) chips = 1;
        if (shift) {
            if (b & (1u << BTN_PLAY)) { set.alevel = !set.alevel; dirty = 1; TOAST("AUTO LEVEL", set.alevel ? "ON" : "OFF"); }
            if (b & (1u << BTN_REC)) { p_demo = !p_demo; TOAST("DEMO BEAT", p_demo ? "ON" : "OFF"); }
            if (b & (1u << BTN_GLO)) { set.drop = !set.drop; dirty = 1; TOAST("DROP", set.drop ? "FREE" : "GRID"); }
            if (b & (1u << BTN_ENV)) { wear = !wear; pd_looper_wear(lp.state, (int)wear); TOAST("WEAR", wear ? "ON" : "OFF"); }
            if (b & (1u << BTN_LFO)) { evolve = !evolve; if (!evolve) pd_looper_evolve(lp.state, 0, 0); TOAST("EVOLVE", evolve ? "ON" : "OFF"); }
            if (b & (1u << BTN_SEL)) { set.hamster = !set.hamster; dirty = 1; TOAST("HAMSTER", set.hamster ? "ON" : "OFF"); }
            if (b & (1u << BTN_SAVE)) { set.sync = !set.sync; tk_n = tk_ok = 0; dirty = 1; TOAST("SYNC", set.sync ? "OFF" : "FOLLOW"); }
            if (b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) {
                set.glen = (uint8_t)clampi(set.glen + (b >> BTN_OCT_UP & 1u ? 1 : -1), 0, 4); TOAST("GRAB", GLEN_NAME[set.glen]); knobs = dirty = 1;
            }
        } else {
            uint32_t f;
            if (b & (1u << BTN_PLAY)) grab_req = 1;
            if (layer && b & (1u << BTN_REC)) { /* PUNCH: MOTION */
                pu_rec = !pu_rec; t_rec = now; fx_used = 1;
                TOAST("MOTION", pu_rec ? "REC" : "PLAY");
            } else if (b & (1u << BTN_REC)) {
                f = irq_save();
                if (st == PD_LOOP_EMPTY && ext && !pd_looper_armed(lp.state)) {   /* a clock: GRAB LENGTH of it, from the bar */
                    uint32_t n = 1u << set.glen;
                    while (n > 1u && n * beat > PD_LOOPER_LOOP_MAX * FS) n >>= 1;
                    grab_beats = n;
                    pd_looper_arm(lp.state, n * beat, bar - since(clock_s, tbar0, bar));
                    p_locked = 1;
                } else {
                    if (st == PD_LOOP_EMPTY) { grab_beats = 0; p_locked = 0; }
                    pd_looper_press(lp.state);
                }
                irq_restore(f);
                TOAST("", pd_looper_armed(lp.state) ? "REC: WAIT FOR 1" : st == PD_LOOP_EMPTY ? "RECORD" : st == PD_LOOP_PLAY ? "OVERDUB" : "PLAY");
            }
            if (b & (1u << BTN_ARP)) { pd_deck_backspin(dk.state); if (loop_len) TOAST("", "BACKSPIN"); }
            if (b & (1u << BTN_SEQ)) { pd_deck_brake(dk.state); if (loop_len) TOAST("", "BRAKE"); }
            if (b & (1u << BTN_ENV) && (loop_len || cloud)) {
                cloud = !cloud; t_cloud = now;
                pd_deck_grain_still(dk.state, (int)cloud);
                pd_deck_loopfx(dk.state, PD_LFX_GRAIN, (int)cloud);
                TOAST("CLOUD", cloud ? "ON" : "OFF");
            }
            if (b & (1u << BTN_GLO)) { glo_down = 1; t_glo = now; }
            if (b & (1u << BTN_SAVE)) { settings_save(&set, sizeof set); dirty = 0; TOAST("", "SAVED"); }
            if (b & (1u << BTN_OCT_DOWN) && set.semi > -12) { set.semi--; dirty = 1; }
            if (b & (1u << BTN_OCT_UP) && set.semi < 12) { set.semi++; dirty = 1; }
        }
        if (t_rec && !(btn >> BTN_REC & 1u)) t_rec = 0;
        if (t_rec && now - t_rec > 800u) { t_rec = 0; pu_rec = 0; pu_wipe = 1; TOAST("MOTION", "CLEAR"); }
        if (glo_down && now - t_glo > 2000u) {
            const uint32_t f = irq_save();
            pd_looper_clear(lp.state);
            irq_restore(f);
            pd_looper_wear(lp.state, (int)wear);
            glo_down = 0; p_locked = 0; grab_wait = grab_beats = 0;
            if (cloud) { cloud = 0; pd_deck_loopfx(dk.state, PD_LFX_GRAIN, 0); pd_deck_grain_still(dk.state, 0); }
            TOAST("", "CLEAR");
        } else if (glo_down && !(btn >> BTN_GLO & 1u)) {
            glo_down = 0;
            if (st != PD_LOOP_EMPTY) {
                const uint32_t f = irq_save();
                if (st == PD_LOOP_STOP) pd_looper_press(lp.state); else pd_looper_stop(lp.state);
                if (st == PD_LOOP_STOP && ext && p_locked && loop_len) pd_looper_seek(lp.state, since(clock_s, tbar0, bar) % loop_len);   /* back in on the beat */
                irq_restore(f);
                TOAST("LOOP", st == PD_LOOP_STOP ? "PLAY" : "STOP");
            }
        }
        if (grab_req && !ext && auto_beat && !grab_later) {   /* the beat is heard: cut on the one nearest the press */
            grab_t = beat_near(clock_s, auto_beat) + (uint32_t)((int32_t)set.lag * 44);
            grab_b = auto_beat; grab_later = 1; grab_req = 0; t_grab = now;
        }
        if (grab_later && ((int32_t)(clock_s - grab_t) >= 0 || now - t_grab > 600u)) { grab_req = 1; }
        if (grab_req) {                         /* GRAB: whole bars back from the clock's last one; without a clock, up to now */
            const uint32_t room = pd_looper_roll_room(lp.state);
            uint32_t n = 1u << set.glen, back, got = 0, f, sec10 = 0;
            const uint32_t gb = ext ? ext_beat : grab_later ? grab_b : FS * 60u / set.bpm;
            grab_req = 0;
            f = irq_save();                     /* (the tape and its count stand still together) */
            back = ext ? since(clock_s, tbar0, n >= 4u ? bar : beat) : grab_later && (int32_t)(clock_s - grab_t) >= 0 ? clock_s - grab_t : 0u;
            grab_later = 0;
            for (; n; n >>= 1) {
                if (n * gb + back > room) continue;
                if (!pd_looper_grab(lp.state, n * gb, back)) { got = n; break; }
            }
            irq_restore(f);
            if (got) {
                for (k = 0; got >> (k + 1u); k++) {}
                grab_beats = got; grab_wait = 1; p_locked = ext; loop_len = 0; loop_beat = 0;
                sec10 = got * gb / (FS / 10u);
                TOAST("GRAB", GLEN_NAME[k]);
            } else TOAST("", in_peak < 64u && !live ? "NO SOUND IN" : "WAIT: TAPE FILLING");
            midi_send(0xB0, 118, sec10 > 126u ? 127u : sec10);
        }
        if (b & (1u << BTN_HOME)) { home_turned = 0; t_home = now; }
        if (home_was && !home && !home_turned && now - t_home < 600u && set.semi) { set.semi = 0; dirty = chips = 1; TOAST("PITCH", "0"); }
        home_was = home;
        if (b && dirty) t_change = now;

        /* ---- to the deck and the audio, what changed */
        p_filt = fx_held ? 7u : set.filt; p_echo = fx_held ? 0u : set.echo; p_crush = fx_held ? 0u : set.crush; p_verb = fx_held ? 0u : set.verb;
        p_level = set.tape * 4096 / 12; p_nojog = home || top_p < PU_COUNT; p_alevel = set.alevel;
        p_in = set.in * 2731 > 32767 ? 32767 : set.in * 2731;
        if (set.torque != was.torque || set.reach != was.reach || set.semi != was.semi || set.drop != was.drop || set.jog != was.jog ||
            set.hand != was.hand || set.hamster != was.hamster || set.style != was.style) {
            dk.dsp->set_param(dk.state, PD_DECK_TORQUE, set.torque * 8192 + 4096);
            dk.dsp->set_param(dk.state, PD_DECK_REACH, set.reach * 4096 + 2048);
            dk.dsp->set_param(dk.state, PD_DECK_PITCH, clampi((set.semi + 12) * 1366, 0, 32767));
            dk.dsp->set_param(dk.state, PD_DECK_DROP, set.drop ? 32767 : 0);
            p_hand = 794 * JOG_PCT[set.jog] / 100;   /* 794: 1.8 s of record a turn, 25 clicks of 4 transitions */
            pd_deck_hand_gain(dk.state, p_hand);
            pd_deck_boost(dk.state, set.hand);
            pd_deck_hamster(dk.state, set.hamster);
            if (tech_key == 99u) pd_deck_technique(dk.state, set.style);
            was = set;
        }
        pd_deck_cut(dk.state, !shift && (btn >> BTN_LFO & 1u));
        pd_deck_ratchet(dk.state, !shift && (btn >> BTN_SEL & 1u) ? 16u : 0u);

        /* ---- the keys */
        keys = fm1_in.notes | midi_keys;
        down = keys & ~prev; up = prev & ~keys; prev = keys;
        {                                       /* PUNCH: keys 1..16 with FX held or tapped, notes 80..95 always */
            uint32_t in = (layer ? down & 0xFFFFu : 0u), out = up & pun_key;
            if (in) fx_used = 1;
            pun_key = (pun_key | in) & ~out;
            down &= ~in; up &= ~out;
            in |= midi_pu & ~pu_was; out |= pu_was & ~midi_pu; pu_was = midi_pu;
            for (k = 0; k < PU_COUNT; k++) {
                if (in >> k & 1u) {
                    pk |= 1u << k; top_p = k; wheeled &= ~(1u << k);
                    if (latch >> k & 1u) fresh &= ~(1u << k); else fresh |= 1u << k;
                    if (k < 6u) pu_newest = k;
                    if (!(midi_pu >> k & 1u)) midi_send(0x90, 80u + k, 110);
                }
                if (out >> k & 1u) {
                    pk &= ~(1u << k);
                    if (latch >> k & 1u && !((fresh | wheeled) >> k & 1u)) latch &= ~(1u << k);   /* a latched one tapped: off */
                    midi_send(0x80, 80u + k, 0);
                }
            }
            if (top_p < PU_COUNT && !(pk >> top_p & 1u)) for (top_p = 0; top_p < PU_COUNT && !(pk >> top_p & 1u); top_p++) {}
            if (top_p >= PU_COUNT) top_p = 99;
            pu_top = top_p;
            pu_held = pk | latch;
        }
        for (k = 0; k < 27u; k++) {
            const uint32_t mine = pun_key >> k & 1u;
            if (down >> k & 1u) {
                t_down[k] = now;
                if (k < 16u) { if (held_scr == 99u) pd_deck_slice_go(dk.state, k); }
                else if (k < 21u) { lfx_key = k; pd_deck_grain_still(dk.state, 0); pd_deck_loopfx(dk.state, KEY_LFX[k - 16u], 1); }
                else { tech_key = k; held_scr = k; pd_deck_technique(dk.state, KEY_TECH[k - 21u]); pd_deck_scratch(dk.state, 1); }
                if (!(midi_keys >> k & 1u)) midi_send(0x90, 48u + k, 110);
            }
            if (k < 16u && !mine && keys >> k & 1u && held_scr == 99u && now - t_down[k] > 180u && k < slice_cnt) {
                held_scr = k;
                pd_deck_scratch_at(dk.state, (int)k, 1);
            }
            if (up >> k & 1u) {
                if (held_scr == k) { held_scr = 99; pd_deck_scratch(dk.state, 0); }
                if (tech_key == k) { tech_key = 99; was.torque = 99; }   /* (the picked technique again, next pass) */
                if (lfx_key == k) {
                    lfx_key = 99;
                    pd_deck_grain_still(dk.state, (int)cloud);
                    pd_deck_loopfx(dk.state, PD_LFX_GRAIN, (int)cloud);   /* back into the cloud, or off */
                }
                midi_send(0x80, 48u + k, 0);
            }
        }

#ifndef DINGHY_HOST
        if (mirror_redraw) { mirror_redraw = 0; knobs = chips = 1; top_key = big_key = grid_key = deck_view = ~0u; }
#endif
        /* ---- the deck out to USB-MIDI for visuals: CC 20 the hand is on it, 21 the fader, 22 the platter */
        pd_deck_get_info(dk.state, &di);
        if (cloud && lfx_key == 99u && di.mode == PD_DK_OFF && now - t_cloud > 60u) {   /* another move ended the cloud */
            cloud = 0; knobs = 1;
            pd_deck_loopfx(dk.state, PD_LFX_GRAIN, 0); pd_deck_grain_still(dk.state, 0);
        }
        if (now - t_cc >= 15u) {
            const uint32_t on = di.mode != PD_DK_OFF ? 127u : 0u, fd = di.mode == PD_DK_OFF ? 127u : di.fader >> 8, an = di.angle >> 25;
            t_cc = now;
            if (on != cc_on) { cc_on = on; midi_send(0xB0, 20, on); }
            if (fd != cc_fd) { cc_fd = fd; midi_send(0xB0, 21, fd); }
            if (an != cc_an) { cc_an = an; midi_send(0xB0, 22, an); }
        }

        /* ---- LEDs */
        if (in_peak > 200u) { live = 1; t_live = now; }
        else if (now - t_live > 500u) live = 0;
        in_peak = 0;
        for (k = 0; k < 27u; k++) fm1_led_key(KEY_LED(k), layer && k < 16u ? pu_on >> k & 1u : (keys >> k & 1u) || (k < 16u && di.mode == PD_DK_SLICE && di.slice == k));
        fm1_led_key(BTN_PLAY, (int)live);
        fm1_led_key(BTN_REC, layer ? (pu_rec ? now >> 7 & 1u : pu_pat_any) : st == PD_LOOP_RECORD || st == PD_LOOP_OVERDUB || (pd_looper_armed(lp.state) && now >> 7 & 1u));
        fm1_led_key(BTN_GLO, st == PD_LOOP_PLAY || st == PD_LOOP_OVERDUB);
        fm1_led_key(BTN_ARP, di.mode == PD_DK_SPIN);
        fm1_led_key(BTN_SEQ, di.mode == PD_DK_BRAKE);
        fm1_led_key(BTN_ENV, shift ? (int)wear : (int)cloud);
        fm1_led_key(BTN_LFO, shift ? (int)evolve : (int)(btn >> BTN_LFO & 1u));
        fm1_led_key(BTN_SEL, shift ? set.hamster : (int)(btn >> BTN_SEL & 1u));
        fm1_led_key(BTN_FX, layer || fx_held || (pu_held && now >> 7 & 1u));
        fm1_led_key(BTN_HOME, (int)home);
        fm1_led_key(BTN_EDIT, (int)shift);
        fm1_led_key(BTN_SAVE, (int)dirty);
        fm1_led_key(BTN_OCT_DOWN, set.semi < 0);
        fm1_led_key(BTN_OCT_UP, set.semi > 0);

        /* ---- the screen */
        {
            char s[20], *p;
            const uint32_t bpm = (FS * 60u + beat / 2u) / beat;
            uint32_t key;
            uint16_t c = ext ? C_YEL : C_ACC;
            if (home) { put(s, "SETTINGS"); c = C_YEL; }
            else if (fx_held) { put(s, "DRY"); c = C_YEL; }
            else if (shift) { p = put_u(put(s, "LOAD "), load_v); put(p, "%"); c = load_v > 85u ? C_RED : C_YEL; }
            else if (layer) { put(s, pu_rec ? "MOTION REC" : "PUNCH"); c = pu_rec ? C_RED : C_TOX; }
            else put_u(put(s, ext ? "EXT " : !loop_len && auto_beat ? "HEARD " : "BPM "), bpm);
            for (key = c, p = s; *p; p++) key = key * 31u + (uint32_t)*p;
            if (key != top_key) { top_key = key; draw_top(s, c); }

            if (toast_on && now - t_toast < 1000u) {
                if (big_key != 1u) { big_key = 1u; draw_big(toast, C_YEL); }
            } else {
                static const char *const DK_SAY[PD_DK_MODES] = {"", "CUT", "HAND", "SCRATCH", "THROW", "BACKSPIN", "BRAKE", "FREEZE", "MOTOR",
                                                                "...", "CLOUD", "REVERSE", "HALF", "CHOP", "RISER", "SLICE", "VARI"};
                const char *w = grab_wait ? "GRAB..." : st == PD_LOOP_RECORD ? "RECORD" : st == PD_LOOP_EMPTY ? "PLAY = GRAB"
                              : di.mode != PD_DK_OFF && di.mode < PD_DK_MODES ? DK_SAY[di.mode] : st == PD_LOOP_OVERDUB ? "OVERDUB" : st == PD_LOOP_STOP ? "STOPPED" : 0;
                char lb[16];
                toast_on = 0;
                if (!w) {                       /* the loop: how long */
                    const uint32_t bars = loop_beats / 4u;
                    p = put_u(lb, bars ? bars : loop_beats);
                    put(p, bars > 1u ? " BARS" : bars ? " BAR" : loop_beats > 1u ? " BEATS" : " BEAT");
                    w = lb;
                }
                for (key = 7u + st, p = (char *)w; *p; p++) key = key * 31u + (uint32_t)*p;
                if (key != big_key) { big_key = key; draw_big(w, st == PD_LOOP_RECORD || st == PD_LOOP_OVERDUB ? C_RED : st == PD_LOOP_EMPTY ? C_GRY : C_TXT); }
            }

            if (shift) { if (deck_view != 2u) { deck_view = 2u; draw_cheat(); } }
            else if (layer) {
                uint32_t h = pu_on * 31u + latch * 7u;
                for (k = 0; k < PU_COUNT; k++) h = h * 33u + pu_dep[k];
                h |= 0x80000000u;
                if (h != deck_view && now - t_draw >= 33u) { t_draw = now; deck_view = h; draw_punch(pu_on, latch); }
            } else if (now - t_score < 1500u && t_score && set.style < PD_TECH_COMBO && di.mode != PD_DK_SCR) {
                if (deck_view != 4u + set.style) { deck_view = 4u + set.style; cv_begin(240, 64, C_BLACK); score(8, 224, set.style, -1, set.hamster); cv_blit(0, 60); }
            } else if (now - t_draw >= 33u && (deck_view || st != PD_LOOP_EMPTY)) { t_draw = now; deck_view = 0; draw_deck(); }

            {
                uint32_t run = ext || st == PD_LOOP_PLAY || st == PD_LOOP_OVERDUB, cur, len, pos, cap;
                if (ext) cur = since(clk_now(), bar0, bar) * 4u / beat;
                else if (run) { pd_looper_peek(lp.state, &len, &pos, &cap); cur = pos % bar * 4u / beat; }
                else cur = 0;
                cur &= 15u;
                key = cur | run << 4 | ext << 5;
                if (key != grid_key) { grid_key = key; draw_grid(cur, run, ext); }
            }
            if (knobs) {
                cell_t a[4], q[3];
                knobs = 0;
                if (home) {
                    cell(&a[0], "IN", set.in, 15); cell(&a[1], "TAPE", set.tape, 15); cell(&a[2], "HAND", set.hand, 6); cell(&a[3], "JOG", set.jog, 15); put(put_u(a[3].val, JOG_PCT[set.jog]), "%");
                    cell(&q[0], "BPM", set.bpm - 60u, 120); put_u(q[0].val, set.bpm);
                    cell(&q[1], "REACH", set.reach, 7);
                    cell(&q[2], "TORQUE", set.torque, 3); put(q[2].val, TORQUE_NAME[set.torque]);
                } else {
                    cell(&a[0], "FILTER", p_filt, 15); filt_name(a[0].val, p_filt);
                    cell(&a[1], "ECHO", p_echo, 15); cell(&a[2], "CRUSH", p_crush, 15); cell(&a[3], "VERB", p_verb, 15);
                    if (shift) {
                        cell(&a[0], "STYLE", 0, 0); put(a[0].val, set.style == PD_TECH_HYDRO ? "HYDRO" : set.style == PD_TECH_TRANS ? "TRANSF" : set.style == PD_TECH_BACK ? "BACKW" : set.style == PD_TECH_SCRIBBLE ? "SCRIB" : PD_TECH_NAME[set.style]);
                        cell(&a[1], "CUT", 0, 0); put(put_s(a[1].val, set.lag), "ms");
                        cell(&a[2], "GRAB", set.glen, 4); put(a[2].val, GLEN_NAME[set.glen]);
                        cell(&a[3], "IN", set.in, 15);
                    }
                    cell(&q[0], "JOG", 0, 0); put(q[0].val, cloud ? "CLOUD" : "SCRATCH");
                    cell(&q[1], "STYLE", 0, 0); put(q[1].val, set.style == PD_TECH_HYDRO ? "HYDRO" : PD_TECH_NAME[set.style]);
                    cell(&q[2], "GRAB", set.glen, 4); put(q[2].val, GLEN_NAME[set.glen]);
                }
                draw_knobs(a, q, home);
            }
            if (chips) {
                char ps[6];
                int32_t x = 2;
                chips = 0;
                ps[0] = 'P'; put_s(ps + 1, set.semi);
                cv_begin(240, 24, C_BLACK);
                x = chip(x, set.sync ? "NO SYNC" : "SYNC", ext, C_YEL);
                x = chip(x, set.drop ? "FREE" : "GRID", 1, C_MID);
                x = chip(x, "WEAR", wear, C_RED);
                x = chip(x, "EVO", evolve, C_ACC);
                x = chip(x, "HAM", set.hamster, C_RED);
                chip(x, ps, set.semi != 0, C_TXT);
                cv_blit(0, 216);
            }
        }
        if (dirty && now - t_change > 2000u && !live && (st == PD_LOOP_EMPTY || st == PD_LOOP_STOP) && di.mode == PD_DK_OFF) {
            settings_save(&set, sizeof set);    /* saved when silent (an erase stalls the sound) */
            dirty = 0;
        }
    }
}
