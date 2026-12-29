/* SPDX-License-Identifier: GPL-3.0-only */
/* PUNCH: 16 effects on the whole mix (the record and what the computer plays), in while a key is down. The wheel turns
 * the one held last. Six of them bend time, out of the mix's own last 743 ms (4-bit ADPCM, mono, 18 KB of RAM): one at
 * a time, the newest; the rest stack. Nothing held: the mix passes untouched, bit for bit.
 * MOTION: the punches written into the loop, on 1/32 steps, and played back with it. */
enum { PU_STUT, PU_BUILD, PU_REV, PU_STOP, PU_SCR, PU_PITCH, PU_GATE, PU_PUMP, PU_LP, PU_HP, PU_COMB, PU_RING, PU_CRUSH, PU_FOLD, PU_ECHO, PU_SPACE, PU_COUNT };
#define PU_TIME 0x3Fu                           /* the six that read the buffer */
static const char *const PU_NAME[PU_COUNT] = {"STUTTER", "BUILD", "REVERSE", "STOP", "SCRATCH", "PITCH", "GATE", "PUMP",
                                              "LOWPASS", "HIPASS", "COMB", "RING", "CRUSH", "FOLD", "ECHO", "SPACE"};
static const uint8_t PU_DEP0[PU_COUNT] = {56, 64, 40, 40, 0, 0, 56, 90, 48, 60, 40, 50, 60, 40, 64, 64};
static const char *const PU_DIV[8] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "1/128"};
static const uint8_t PU_DIVN[8] = {1, 2, 3, 4, 6, 8, 16, 32};   /* of a beat */

/* the main loop -> the audio */
static volatile uint32_t pu_held, pu_newest = 99, pu_top = 99, pu_rec, pu_wipe;   /* pressed last: of the time effects, of all */
static volatile uint8_t pu_dep[PU_COUNT];
/* the audio -> the main loop */
static volatile uint32_t pu_on, pu_pat_any;

#define PU_N 32768u                             /* samples; a power of two */
#define PU_B 64u                                /* a block: its decoder state is kept, so it can be read from anywhere */
static uint8_t pu_code[PU_N / 2u];
static struct { int16_t pred; uint8_t idx, pad; } pu_st[PU_N / PU_B];
static uint32_t pu_w;                           /* samples written, ever */

typedef struct {
    uint32_t live, p, fr;                       /* p: the sample (as pu_w counts), fr: Q16 between it and the next */
    int32_t rate, gain;                         /* rate Q16 */
    struct { uint32_t tag, n; pd_adpcm s; int16_t v[PU_B]; } c[2];
} pu_voice;
static pu_voice pu_v[2] = {{.live = 1, .rate = 65536, .gain = 32767}, {.live = 1, .rate = 65536, .gain = 32767}};
static uint32_t pu_cur, pu_fade = 128;

static int32_t pu_get(pu_voice *v, uint32_t p)
{
    const uint32_t b = p / PU_B, o = p % PU_B, s = b & 1u;
    if (v->c[s].tag != b || !v->c[s].n) {
        v->c[s].tag = b; v->c[s].n = 0;
        v->c[s].s.pred = pu_st[b % (PU_N / PU_B)].pred; v->c[s].s.idx = pu_st[b % (PU_N / PU_B)].idx;
    }
    while (v->c[s].n <= o) {
        const uint32_t n = v->c[s].n;
        v->c[s].v[n] = (int16_t)pd_adpcm_step(&v->c[s].s, pd_adpcm_get(pu_code, (b * PU_B + n) % PU_N));
        v->c[s].n = n + 1u;
    }
    return v->c[s].v[o];
}
static int32_t pu_read(pu_voice *v)
{
    const int32_t a = pu_get(v, v->p), b = pu_get(v, v->p + 1u);
    const int32_t x = a + (((b - a) * (int32_t)(v->fr >> 2)) >> 14);
    const int32_t ar = v->rate < 0 ? -v->rate : v->rate, g = ar >= 8192 ? 32767 : ar * 4;   /* a record this slow is quiet */
    const int32_t f = (int32_t)v->fr + v->rate;
    v->gain += (g - v->gain) >> 5;
    v->p += (uint32_t)(f >> 16);
    v->fr = (uint32_t)f & 65535u;
    return (x * v->gain) >> 14;                 /* (kept at half scale) */
}

/* 2^(n / 12), n in 1/256 semitones, 0 .. 8 octaves; Q12 */
static uint32_t pu_exp(uint32_t n)
{
    static const uint16_t T[13] = {4096, 4340, 4598, 4871, 5161, 5468, 5793, 6137, 6502, 6889, 7298, 7732, 8192};
    const uint32_t s = n >> 8, o = s / 12u, k = s % 12u;
    return (T[k] + ((T[k + 1u] - T[k]) * (n & 255u) >> 8)) << o;
}

#define PU_STEPS 128u                           /* 4 bars of 1/32 */
static uint16_t pat_m[PU_STEPS];
static uint8_t pat_k[PU_STEPS], pat_d[PU_STEPS];   /* the wheel: which effect + 1, how deep */

/* n = PD_BLOCK frames, l r interleaved. g: samples into the loop (or the bar), glen: its length; mv: the wheel's
 * transitions, hand: samples of record each */
static void pu_process(int32_t *x, uint32_t n, uint32_t g, uint32_t glen, uint32_t beat, int32_t mv, int32_t hand)
{
    static uint32_t mode = 99, key, el, anchor, freq_ph, comb_w, crush_h;
    static int32_t scr_v, scr_hand, dsm[PU_COUNT], mix[PU_COUNT], lo[2], bp[2], hlo[2], hbp[2], comb_lp, cr[2], gg = 32767;
    static uint32_t scr_iv = 1100, scr_since;
    static int16_t comb[1024];
    static pd_adpcm enc;
    static uint8_t frozen;
    uint32_t on = pu_held, i, k, t, step, steps, L = 0, ph;
    uint8_t dep[PU_COUNT];
    int32_t f_lp, f_hp, ring_inc, fold, hold, bits, gate = 32767;
    uint32_t comb_d;

    if (beat < 4000u) beat = 4000u;
    if (beat > 60000u) beat = 60000u;
    for (k = 0; k < PU_COUNT; k++) dep[k] = pu_dep[k];

    /* ---- MOTION */
    steps = (glen + beat / 16u) / (beat / 8u);
    steps = steps < 1u ? 1u : steps > PU_STEPS ? PU_STEPS : steps;
    step = g / (beat / 8u) % steps;
    if (pu_wipe) { memset(pat_m, 0, sizeof pat_m); memset(pat_k, 0, sizeof pat_k); pu_pat_any = 0; pu_wipe = 0; }
    if (pu_rec && on) {
        pat_m[step] |= (uint16_t)on;
        k = pu_top;
        if (k < PU_COUNT && on >> k & 1u) { pat_k[step] = (uint8_t)(k + 1u); pat_d[step] = dep[k]; }
        pu_pat_any = 1;
    } else if (pu_pat_any) {
        k = pat_k[step];
        if (k && !(on >> (k - 1u) & 1u)) dep[k - 1u] = pat_d[step];
    }
    t = (on & PU_TIME) ? (pu_newest < 6u && on >> pu_newest & 1u ? pu_newest : 98u) : 99u;
    if (pu_pat_any) on |= pat_m[step];
    if (t >= 98u) for (t = 0; t < 6u && !(on >> t & 1u); t++) {}
    if (t >= 6u) t = 99;
    pu_on = on;

    /* ---- time: where the buffer is read. Every jump is computed from the grid, so it stays on the beat */
    {
        const uint32_t w = pu_w;
        pu_voice *v = &pu_v[pu_cur], *o = &pu_v[pu_cur ^ 1u];
        uint32_t nk = 0, p = w, fr = 0;
        int32_t rate = 65536;
        const uint32_t enter = t != mode;
        if (enter) { mode = t; el = 0; key = ~0u; frozen = 0; scr_v = 65536; scr_hand = 0; scr_since = 9999; scr_iv = 1100; }
        switch (t) {
        case PU_STUT:
            L = beat / PU_DIVN[dep[PU_STUT] >> 4];
            while (L > PU_N - 2048u) L >>= 1;
            ph = g % L;
            if (enter) anchor = w - ph - L;     /* the last whole one before the press */
            p = (int32_t)(w - L - anchor) < 0 ? w - L : anchor;
            if (w - p > PU_N - 1024u) frozen = 1;   /* (what it repeats is not written over) */
            p += ph; nk = (g / L) ^ (dep[PU_STUT] >> 4) << 20;   /* (not L: a clock's tempo trembles) */
            break;
        case PU_BUILD: {
            static const uint8_t STAGE[4] = {8, 4, 2, 1};   /* half beats a stage */
            const uint32_t sl = beat / 2u * STAGE[dep[PU_BUILD] >> 5], s = el / sl;
            uint32_t q = el / 64u * 6554u / (sl / 64u);     /* 0.1 a stage */
            L = beat / 2u;
            while (L > PU_N - 2048u) L >>= 1;
            if (enter) anchor = w - g % L - L;
            L >>= s > 4u ? 4u : s;
            if (q > 32768u) q = 32768u;
            ph = g % L;
            rate = 65536 + (int32_t)q;
            if (w - anchor > PU_N - 1024u) frozen = 1;
            p = anchor + ph + (ph >> 1) * (q >> 1) / 16384u; nk = (g / L) ^ (s > 4u ? 4u : s) << 20;
            break;
        }
        case PU_REV:
            L = beat >> (dep[PU_REV] >> 5);
            while (2u * L > PU_N - 1024u) L >>= 1;
            ph = g % L;
            p = w - 2u * ph - 2u; rate = -65536; nk = (g / L) ^ (dep[PU_REV] >> 5) << 20;
            break;
        case PU_STOP: {
            uint32_t T = beat / 2u + beat / 32u * dep[PU_STOP], q;
            if (T > 60000u) T = 60000u;
            q = el >= T ? 65536u : (el << 15) / T * 2u;
            rate = 65536 - (int32_t)q; nk = 1; p = w - 2u;
            break;
        }
        case PU_SCR: {                          /* the hand on the mix: the deck's platter, on the last 743 ms */
            const int32_t steps_ = pd_clamp(mv, -64, 64);
            uint32_t tau;
            int32_t a;
            if (steps_) {
                uint32_t dt = (scr_since < PD_BLOCK ? PD_BLOCK : scr_since) / (uint32_t)(steps_ < 0 ? -steps_ : steps_);
                scr_iv = (scr_iv + (dt > 8000u ? 8000u : dt) + 1u) / 2u;
                scr_since = 0;
                scr_hand = pd_clamp(scr_hand + steps_ * hand, -30000, 30000);
            }
            tau = scr_iv > scr_since ? scr_iv : scr_since;
            tau = (uint32_t)pd_clamp((int32_t)(tau * 5u / 4u), 300, 1300);
            a = (int32_t)(n * 65536u / tau);
            scr_v += (int32_t)(((int64_t)scr_hand * (65536 / (int32_t)PD_BLOCK) * ((a * a) >> 16)) >> 16);
            scr_v -= (int32_t)(((int64_t)(2 * a) * scr_v) >> 16);
            scr_v = pd_clamp(scr_v, -8 * 65536, 8 * 65536);
            if (el) {                           /* the ends of the tape */
                const int32_t back = (int32_t)(w - v->p), go = (scr_v * (int32_t)(n / 8u)) >> 13;
                if (!v->live && ((go > back - 8 && scr_v > 0) || (back - go > (int32_t)PU_N - 900 && scr_v < 0))) { scr_v = 0; scr_hand = 0; }
            }
            scr_hand -= (scr_v * (int32_t)(n / 8u)) >> 13;
            scr_since += n;
            if (scr_since > 4000u && scr_v < 1024 && scr_v > -1024) scr_v = scr_hand = 0;   /* at rest */
            rate = scr_v; nk = 1; p = w - 400u;
            if (el >= 1024u) frozen = 1;
            break;
        }
        case PU_PITCH: {
            const uint32_t semi = dep[PU_PITCH] * 24u / 127u, r = pu_exp(semi << 8) * 8u;   /* 0..24: an octave down .. up; Q16 */
            uint64_t adv;
            L = beat / 4u;
            ph = g % L;
            adv = (uint64_t)ph * r;
            p = w - ph + (uint32_t)(adv >> 16); fr = (uint32_t)adv & 65535u;
            p -= 2u;                            /* (never what is not written yet) */
            if (r > 65536u) p -= (uint32_t)(((uint64_t)L * (r - 65536u)) >> 16) + 200u;
            rate = (int32_t)r; nk = (g / L) ^ semi << 24;
            break;
        }
        default: break;
        }
        el += n;
        if (el > 0x0FFFFFFFu) el = 0x0FFFFFFFu;
        if (nk != key && pu_fade >= 128u) {     /* a jump: the old voice fades out under the new */
            key = nk;
            if (t < 6u || !v->live) {
                pu_cur ^= 1u; pu_fade = 0;
                o->live = t >= 6u; o->p = p; o->fr = fr; o->gain = 32767; o->c[0].n = o->c[1].n = 0;
                v = o;
            }
        }
        if (nk == key) v->rate = rate;
        if (!v->live && w - v->p > PU_N - 512u && w - v->p < 0x80000000u) frozen = 1;   /* do not write over what is played */
    }

    /* ---- the rest: coefficients, once a block, the wheel eased */
    for (k = 0; k < PU_COUNT; k++) dsm[k] += (((int32_t)dep[k] << 8) - dsm[k]) / 8;
    f_lp = (int32_t)((90u * pu_exp((uint32_t)dsm[PU_LP] * 72u / 127u) >> 8) * 4781u >> 14);
    f_hp = (int32_t)((60u * pu_exp((uint32_t)dsm[PU_HP] * 80u / 127u) >> 8) * 4781u >> 14);
    if (f_lp > 24000) f_lp = 24000;
    if (f_hp > 24000) f_hp = 24000;
    ring_inc = (int32_t)((20u * pu_exp((uint32_t)dsm[PU_RING] * 84u / 127u) >> 8) * 6087u);   /* 2^32 / 44100 / 16 */
    comb_d = (802u << 8) * 256u / (pu_exp((dep[PU_COMB] * 48u / 127u) << 8) >> 4);            /* 55 Hz up, in semitones; Q8 */
    hold = 1 + (dsm[PU_CRUSH] >> 8) / 5; bits = 5 + (dsm[PU_CRUSH] >> 8) / 14;                /* bits: dropped */
    fold = 16 + (dsm[PU_FOLD] * 3 >> 9);                                                       /* Q4: 1 .. 13 */
    if (on >> PU_GATE & 1u) { L = beat / PU_DIVN[dep[PU_GATE] >> 4]; if (g % L >= L / 2u) gate = 0; }
    if (on >> PU_PUMP & 1u) {
        int32_t q = 32767 - (int32_t)(g % beat * 32767u / beat);
        q = (q * q) >> 15;
        gate = (gate * (32767 - ((q * pd_clamp(12000 + dep[PU_PUMP] * 164, 0, 32767)) >> 15))) >> 15;
    }

    for (i = 0; i < n; i++) {
        int32_t l = x[2u * i], r = x[2u * i + 1u], y;
        if (!frozen) {
            const int32_t m = CLIP((l + r) >> 2);
            const uint32_t at = pu_w % PU_N;
            unsigned c;
            if (!(at % PU_B)) { pu_st[at / PU_B].pred = (int16_t)enc.pred; pu_st[at / PU_B].idx = (uint8_t)enc.idx; }
            c = pd_adpcm_code(&enc, m);
            pd_adpcm_step(&enc, c);
            pu_code[at >> 1] = (uint8_t)(at & 1u ? (pu_code[at >> 1] & 15u) | c << 4 : (pu_code[at >> 1] & 0xF0u) | c);
            pu_w++;
        }
        if (!pu_v[pu_cur].live || pu_fade < 128u) {
            pu_voice *a = &pu_v[pu_cur], *b = &pu_v[pu_cur ^ 1u];
            int32_t al = l, ar = r;
            if (!a->live) al = ar = pu_read(a);
            if (pu_fade < 128u) {
                int32_t bl = l, br = r;
                const int32_t f = (int32_t)pu_fade++;
                if (!b->live) bl = br = pu_read(b);
                al = (al * f + bl * (128 - f)) >> 7; ar = (ar * f + br * (128 - f)) >> 7;
            }
            l = al; r = ar;
        }
#define PU_MIX(k) (mix[k] += on >> (k) & 1u ? (mix[k] < 256 ? 2 : 0) : mix[k] ? -2 : 0)
#define PU_BLEND(k, a, b) ((a) + ((((b) - (a)) * mix[k]) >> 8))
        if (PU_MIX(PU_CRUSH)) {
            if (++crush_h >= (uint32_t)hold) { crush_h = 0; cr[0] = l >> bits << bits; cr[1] = r >> bits << bits; }
            l = PU_BLEND(PU_CRUSH, l, cr[0]); r = PU_BLEND(PU_CRUSH, r, cr[1]);
        }
        if (PU_MIX(PU_FOLD)) {
            const int32_t a = (pd_sine((uint32_t)((l >> 1) * fold) << 11) * 14000) >> 15, b = (pd_sine((uint32_t)((r >> 1) * fold) << 11) * 14000) >> 15;
            l = PU_BLEND(PU_FOLD, l, a); r = PU_BLEND(PU_FOLD, r, b);
        }
        if (PU_MIX(PU_RING)) {
            const int32_t s = pd_sine(freq_ph);
            freq_ph += (uint32_t)ring_inc;
            l = PU_BLEND(PU_RING, l, ((l >> 1) * s) >> 14); r = PU_BLEND(PU_RING, r, ((r >> 1) * s) >> 14);
        }
        if (PU_MIX(PU_COMB)) {
            const uint32_t d = comb_d >> 8, f = comb_d & 255u;
            const int32_t a = comb[(comb_w - d) & 1023u], b = comb[(comb_w - d - 1u) & 1023u];
            y = a + (((b - a) * (int32_t)f) >> 8);
            comb_lp += ((y - comb_lp) * 22000) >> 15;
            y = soft(((l + r) >> 4) + ((comb_lp * 19900) >> 15));   /* (soft: x 1.5) */
            comb[comb_w++ & 1023u] = (int16_t)CLIP(y);
            l = PU_BLEND(PU_COMB, l, (l >> 2) + y); r = PU_BLEND(PU_COMB, r, (r >> 2) + y);
        } else if (comb_w) { comb_w = 0; memset(comb, 0, sizeof comb); comb_lp = 0; }
        if (PU_MIX(PU_LP)) {
            for (k = 0; k < 2u; k++) {
                int32_t *z = k ? &r : &l, h;
                lo[k] = CLAMP16(lo[k] + ((f_lp * bp[k]) >> 15));
                h = CLAMP16((*z >> 1) - lo[k] - ((bp[k] * 14000) >> 15));
                bp[k] = CLAMP16(bp[k] + ((f_lp * h) >> 15));
                *z = PU_BLEND(PU_LP, *z, 2 * lo[k]);
            }
        } else lo[0] = lo[1] = bp[0] = bp[1] = 0;
        if (PU_MIX(PU_HP)) {
            for (k = 0; k < 2u; k++) {
                int32_t *z = k ? &r : &l, h;
                hlo[k] = CLAMP16(hlo[k] + ((f_hp * hbp[k]) >> 15));
                h = CLAMP16((*z >> 1) - hlo[k] - ((hbp[k] * 14000) >> 15));
                hbp[k] = CLAMP16(hbp[k] + ((f_hp * h) >> 15));
                *z = PU_BLEND(PU_HP, *z, 2 * h);
            }
        } else hlo[0] = hlo[1] = hbp[0] = hbp[1] = 0;
        if (gate != 32767 || gg != 32767) {
            const int32_t d = gate - gg;
            gg += d > -32 && d < 32 ? d : d / 32;
            l = ((CLAMP16(l) >> 1) * gg) >> 14; r = ((CLAMP16(r) >> 1) * gg) >> 14;
        }
        x[2u * i] = CLAMP16(l); x[2u * i + 1u] = CLAMP16(r);
    }
}

static void pu_say(char *d, uint32_t k, uint32_t dep)   /* how deep, in its own words */
{
    static const char *const SPD[4] = {"SLOW", "MED", "FAST", "RUSH"};
    switch (k) {
    case PU_STUT: case PU_GATE: put(d, PU_DIV[dep >> 4]); break;
    case PU_BUILD: put(d, SPD[dep >> 5]); break;
    case PU_REV: { static const char *const L[4] = {"1/4", "1/8", "1/16", "1/32"}; put(d, L[dep >> 5]); break; }
    case PU_SCR: put(d, "WHEEL"); break;
    case PU_PITCH: put_s(d, (int32_t)(dep * 24u / 127u) - 12); break;
    case PU_COMB: {
        static const char *const N[12] = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
        const uint32_t s = dep * 48u / 127u;
        put_u(put(d, N[s % 12u]), 1u + (s + 9u) / 12u);
        break;
    }
    default: put(put_u(d, dep * 100u / 127u), "%"); break;
    }
}
