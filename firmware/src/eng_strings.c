/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper) */
/* STRINGS: a string machine in the manner of the 1970s ensembles (Solina, ARP, Elka) (Clipper 0.2).
 * Divide-down registers: per tap one phase at the 16' pitch, the 8' and the 4' its double and quadruple, so the
 * registers stay locked as on the originals (polyBLEP saws, or towards a square with the registration shape). The ensemble is three taps,
 * each a copy of the registers whose pitch two LFOs move, 120 degrees apart from tap to tap (the slow ~0.6 Hz sweep
 * and the fast ~6 Hz shimmer of the three BBD lines), the depth ENS. Then a 12 dB low-pass.
 * EDIT 1  16'  8'  4'  ENS        EDIT 2  CUT  SPEED  REG  ANIM
 * Voice state: ph[0..2] the three taps (16' phase), s[0..1] the SVF. Part state: the ensemble LFOs (strings_block). */
static uint32_t str_lfo[NPART][2];               /* the ensemble's slow and fast LFO, per part (strings_block) */
static uint32_t str_animate_phase[NPART];
static uint16_t str_registration[NPART];         /* published before the voices render */

/* Interpolate the web prototype's logarithmic 0.05–3 Hz curve. */
static uint32_t animate_step(uint32_t speed)
{
    static const uint16_t millihz[] = {50, 83, 139, 232, 387, 646, 1078, 1798, 3000};
    uint32_t position = speed * 8u;
    uint32_t band = position < 1016u ? position / 127u : 7u;
    uint32_t weight = position - band * 127u;
    uint32_t rate = millihz[band] +
        ((uint32_t)(millihz[band + 1] - millihz[band]) * weight + 63u) / 127u;
    return rate * (uint32_t)((4294967296ull * CTL + FS * 500ull) / (FS * 1000ull));
}

static uint16_t animate_registration(int32_t position, int32_t depth, uint32_t phase)
{
    int32_t reach = (depth * 5 + 1) / 2;
    int32_t low = clamp(position - reach, 0, 635);
    int32_t high = clamp(position + reach, 0, 635);
    return (uint16_t)(low + ((high - low) * (osc_sine(phase) + 32768) + 32768) / 65536);
}

static void strings_block(track_t *t)
{
    uint32_t part = (uint32_t)(t - trk) % NPART;
    const uint32_t k = 8192u + 42u * 448u;        /* ensemble rate from the first ETHER preset */
    int32_t position = clamp(t->p[P_E6], 0, 127) * 5;
    int32_t depth = clamp(t->p[P_E7], 0, 127) * ether_fx_send / 100;
    str_animate_phase[part] += animate_step((uint32_t)clamp(t->p[P_E5], 0, 127));
    str_registration[part] = depth ? animate_registration(position, depth, str_animate_phase[part])
                                  : (uint16_t)position;
    str_lfo[part][0] += (uint32_t)(((uint64_t)(58000u * CTL) * k) >> 15);      /* ~0.6 Hz at RATE 50 */
    str_lfo[part][1] += (uint32_t)(((uint64_t)(584000u * CTL) * k) >> 15);     /* ~6 Hz */
}

static void strings_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0;          /* the taps start together (as the BBD lines share one input:
                                                      * set apart a third of a turn they would cancel all but every
                                                      * third harmonic); the LFOs pull them apart */
        v->s[0] = v->s[1] = 0;
    }
}

/* a register: a saw, towards a square as set by registration (x Q15: 0 saw .. 32767 square) */
static inline int32_t str_reg(uint32_t ph, uint32_t inc, int32_t x)
{
    int32_t a = hy_saw(ph, inc);
    return x ? a + mulq15(((a - hy_saw(ph + 0x80000000u, inc)) >> 1) - a, x) : a;
}

/* Registration blends oscillator weights, wave shape and filter offset.
 * These are native voicing targets for the first listening pass. */
static const int16_t ether_registration[6][5] = {
    { 18, 100,  92,   0,   8},     /* Violin */
    { 40, 100,  78,  12,   3},     /* Viola */
    {105,  88,  35,  28,  -8},     /* Cello */
    { 95, 105,  75,  75,   1},     /* Brass */
    { 70, 100,  56, 106,  -2},     /* Organ */
    { 32,  98,  67,  48, -13},     /* Choir */
};

static int32_t registration_mix(uint32_t bank, uint32_t weight, uint32_t column)
{
    int32_t from = ether_registration[bank][column];
    int32_t to = ether_registration[bank + 1u][column];
    return (from * (int32_t)(127u - weight) + to * (int32_t)weight) / 127;
}

static void strings_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t acc[CTL];                                /* (0.7: on the stack: two cores) */
    uint32_t part = (uint32_t)(t - trk) % NPART, i, k;
    uint32_t registration = str_registration[part];
    uint32_t bank = registration >= 635u ? 4u : registration / 127u;
    uint32_t weight = registration - bank * 127u;
    int32_t g16 = p[P_E0] * 34 * registration_mix(bank, weight, 0) / 100;
    int32_t g8 = p[P_E1] * 34 * registration_mix(bank, weight, 1) / 100;
    int32_t g4 = p[P_E2] * 34 * registration_mix(bank, weight, 2) / 100;
    int32_t ens = p[P_E3] * ether_fx_send / 100, shp = registration_mix(bank, weight, 3) * 258;
    int32_t cutoff = registration_mix(bank, weight, 4) * 256;
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    int32_t grain = clamp(p[P_IA], 0, 127);
    int32_t bias = grain * 12, silence = softclip(bias);
    uint32_t inc16 = m->inc >> 1;
    tsvf_t flt;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    for (k = 0; k < 3u; k++) {
        /* the tap's pitch: the slow and the fast LFO, 120 degrees on; up to ~+-14 cents and ~+-4 cents at ENS 127 */
        int32_t s1 = osc_sine(str_lfo[part][0] + k * 0x55555555u), s2 = osc_sine(str_lfo[part][1] + k * 0x55555555u);
        int32_t dq = ((s1 * 14 + s2 * 4) >> 4) * ens;                   /* cents x 127 x 2048 */
        int32_t fq = dq * 38 / 260096;                                  /* the pitch factor - 1, Q16 (~38 a cent) */
        uint32_t inc = inc16 + (uint32_t)(((int64_t)(int32_t)inc16 * fq) >> 16), ph = v->ph[k];
        for (i = 0; i < n; i++, ph += inc) {
            int32_t s = 0;
            if (g16)
                s += mulq15(str_reg(ph, inc, shp), g16);
            if (g8)
                s += mulq15(str_reg(ph << 1, inc << 1, shp), g8);
            if (g4)
                s += mulq15(str_reg(ph << 2, inc << 2, shp), g4);
            acc[i] += s;
        }
        v->ph[k] = ph;
    }
    tsvf_coef(&flt, p[P_E4] * 256 + cutoff + m->cutoff + (v->pitch16 - 60 * 16) * 8, 13);   /* (keyboard ~40 %) */
    for (i = 0; i < n; i++) {
        int32_t y = tsvf_lp(&flt, acc[i] >> 1, &ic1, &ic2);
        if (grain) {
            int32_t drive = y * (256 + 3 * grain) / 256;
            int32_t shaped = softclip(drive + bias) - silence;
            y += (shaped - y) * grain / 254;
        }
        if (y > 16000 || y < -16000)
            y = soft_knee(y, 16000);
        out[i] += mulq15(mulq15(y << 1, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
}

static const preset_t STRINGS_PRESETS[] = {
    /* {16', 8', 4', ENS, CUT, SPEED, REG, ANIM}, {A D S R}, ENV -> FILTER, mono */
    {"ETHER", {105, 127, 94, 110, 94, 42, 23, 51}, {21, 0, 127, 85}, 0, 0, FX(0, 34, 58, 37),
     XP(P_VINT + 1, 53, P_SPREAD + 1, 64, P_ITYPE + 1, IT_PHASER, P_IMIX + 1, 67)},
    {"VIOLINS", {0, 127, 100, 90, 100, 60, 20, 0}, {40, 100, 120, 70}, 0, 0, FX(0, 10, 10, 45)},
    {"CELLOS", {127, 80, 0, 80, 76, 45, 30, 0}, {50, 100, 120, 80}, 0, 0, FX(0, 0, 0, 40)},
    {"ENSEMBLE", {90, 110, 90, 127, 96, 55, 10, 0}, {60, 100, 125, 90}, 0, 0, FX(0, 0, 14, 60)},
    {"STR MACHINE", {60, 127, 40, 110, 84, 40, 0, 0}, {30, 100, 120, 60}, 0, 0, FX(0, 20, 0, 45)},
    {"GLASS STR", {0, 90, 127, 120, 110, 70, 50, 0}, {70, 100, 120, 95}, 0, 0, FX(0, 0, 24, 70)},
    {"DARK ENS", {127, 100, 20, 100, 64, 35, 0, 0}, {80, 100, 125, 100}, 0, 0, FX(0, 0, 10, 65)},
    {"PULSE STR", {50, 127, 60, 90, 90, 50, 110, 0}, {40, 100, 120, 70}, 0, 0, FX(0, 0, 10, 50)},
    /* Clipper 0.3 */
    {"OMNI STR", {60, 127, 90, 110, 96, 55, 10, 0}, {50, 100, 120, 80}, 0, 0, FX(0, 0, 10, 55)},
    {"SLOW STR", {40, 127, 60, 100, 84, 40, 0, 0}, {100, 100, 125, 105}, 0, 0, FX(0, 0, 10, 65)},
    {"STR STAB", {50, 127, 80, 90, 100, 60, 0, 0}, {0, 80, 60, 50}, 20, 0, FX(0, 0, 20, 40)},
    {"CHOIR STR", {20, 127, 90, 127, 80, 30, 60, 0}, {70, 100, 120, 90}, 0, 0, FX(0, 0, 10, 65)},
    {"BRIGHT STR", {0, 127, 127, 100, 112, 60, 0, 0}, {40, 100, 120, 70}, 0, 0, FX(0, 0, 10, 50)},
    {"LOW STR", {127, 60, 0, 90, 70, 40, 10, 0}, {60, 100, 120, 80}, 0, 0, FX(0, 0, 0, 45), XP(P_TRANS + 1, -12)},
    {"80S STR", {40, 127, 60, 60, 96, 80, 40, 0}, {40, 100, 120, 70}, 0, 0, FX(0, 20, 10, 50)},
    {"TAPE STR", {60, 127, 50, 127, 80, 20, 0, 0}, {60, 100, 120, 80}, 0, 0, FX(0, 0, 10, 55), XP(P_LRATE + 1, 30, P_LD_PIT + 1, 2)},
#define ETHER_PATCH(style, variation, name, low, base, upper, ensemble, cutoff, speed, reg, animate, attack, release, drive, chorus, flange, reverb, analog, image, phaser) \
    {name, {low, base, upper, ensemble, cutoff, speed, reg, animate}, {attack, 0, 127, release}, 0, 0, \
     FX(drive, chorus, flange, reverb), XP(P_VINT + 1, analog, P_SPREAD + 1, image, P_ITYPE + 1, IT_PHASER, P_IMIX + 1, phaser)},
#define ETHER_SPLIT(style, variation, pitch, solo, chord, delay, ...) ETHER_PATCH(style, variation, __VA_ARGS__)
#include "ether_factory.inc"
#undef ETHER_SPLIT
#undef ETHER_PATCH
};

/* (after Clipper 1.2) UNISON (voice.c unison_spread): the three taps (at the 16' pitch, an octave down) moved by
 * r (Q32) of a turn of the note (they start together at each note: every voice in phase) */
static void strings_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r >> 1;
    v->ph[1] += r >> 1;
    v->ph[2] += r >> 1;
}

static const engine_t ENG_STRINGS = {
    "STRINGS", {"REG", "TONE"},
    {
        {"16'", F_PCT, 0, 127, 40, 0, 0},
        {"8'", F_PCT, 0, 127, 127, 0, 0},
        {"4'", F_PCT, 0, 127, 70, 0, 0},
        {"ENS", F_PCT, 0, 127, 100, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 92, 0, 0},
        {"SPEED", F_PCT, 0, 127, 42, 0, 0},
        {"REGISTRATION", F_PCT, 0, 127, 23, 0, 0},
        {"ANIMATE", F_PCT, 0, 127, 0, 0, 0},
    },
    STRINGS_PRESETS, sizeof(STRINGS_PRESETS) / sizeof(STRINGS_PRESETS[0]), 1, strings_note_on, strings_render,
    0xB71C, {P_E6, P_PAN, P_IA, P_REV}, 0, 0, 0, strings_block,
};
