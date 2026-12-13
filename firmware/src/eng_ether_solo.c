/* SPDX-License-Identifier: GPL-3.0-only */
/* ÉTHER Solo, a separate part so its signal can bypass the Strings Phaser.
 * Two phase accumulators preserve the octave relationship during a Bass morph.
 * The colours follow the harmonic profiles of the web prototype. */
enum { ES_PARTIALS = 9, ES_TONES = 8, ES_SEGMENT = 127, ES_MAX = 223 };
static const char *const es_tone_names[ES_TONES] =
    {"BASS", "E-PIANO", "CLAVI", "SYNTH", "PLUTO", "REED", "SOFT BRASS", "GLASS BELL"};

static uint32_t es_nearest_tone(int32_t value)
{
    value = clamp(value, 0, ES_MAX);
    return value <= 127 ? ((uint32_t)value + 16u) / 32u
                        : 4u + (uint32_t)(value - 127 + 16) / 32u;
}

static const int16_t es_partials[ES_TONES][ES_PARTIALS] = {
    {100, 48, 25, 12,  7,  4,  0,  0, 0},
    {100, 16, 51,  8, 17,  4,  9,  0, 0},
    {100, 73, 57, 46, 34, 26, 17, 12, 8},
    {100,  8, 52,  8, 29,  7, 13,  6, 9},
    {100, 31, 16, 41, 19,  8, 18,  9, 0},
    {100,  6, 61, 11, 40, 10, 22,  9, 11},
    {100, 63, 42, 27, 16,  8,  4,  2, 0},
    { 76,  7, 25,  6, 48, 11, 29,  4, 23},
};

static void ether_solo_note(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0;

    }
}

static uint32_t es_partial_count(uint32_t inc)
{
    uint32_t n = inc ? 0x7fffffffu / inc : ES_PARTIALS;
    return n > ES_PARTIALS ? ES_PARTIALS : n;
}

static void ether_solo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t main_gain[ES_PARTIALS], bass_gain[ES_PARTIALS];
    uint32_t tone = (uint32_t)clamp(t->p[P_E0], 0, ES_MAX);
    uint32_t position = tone <= 127u ? tone * 4u : 4u * ES_SEGMENT + (tone - 127u) * ES_SEGMENT / 32u;
    uint32_t bank = position / ES_SEGMENT;
    if (bank >= ES_TONES - 1u)
        bank = ES_TONES - 2u;
    int32_t blend = (int32_t)(position - bank * ES_SEGMENT);
    uint32_t inc = m->inc, bass_inc = inc >> 1, ph = v->ph[0], bp = v->ph[1];
    uint32_t upper = es_partial_count(inc), lower = bank == 0u ? es_partial_count(bass_inc) : 0u;
    uint32_t i, h;

    for (h = 0; h < ES_PARTIALS; h++) {
        int32_t low = es_partials[bank][h] * (ES_SEGMENT - blend);
        int32_t high = es_partials[bank + 1u][h] * blend;
        main_gain[h] = ((bank == 0u ? 0 : low) + high) * 2 / 5;
        bass_gain[h] = low * 2 / 5;
    }
    for (i = 0; i < n; i++, ph += inc, bp += bass_inc) {
        int32_t signal = 0;
        for (h = 0; h < upper; h++)
            if (main_gain[h])
                signal += mulq15(osc_sine(ph * (h + 1u)), main_gain[h]);
        for (h = 0; h < lower; h++)
            if (bass_gain[h])
                signal += mulq15(osc_sine(bp * (h + 1u)), bass_gain[h]);
        out[i] += 2 * voice_amp(signal, m, i);
    }
    v->ph[0] = ph;
    v->ph[1] = bp;

}

static const preset_t ETHER_SOLO_PRESETS[] = {
    {"SOLO BASS",   {0, 0, 28, 55}, {14, 60, 127, 55}, 0, 0, FX(0, 0, 0, 20)},
    {"SOLO EPIANO", {32, 0, 28, 55}, { 3, 75,   0, 53}, 0, 0, FX(0, 0, 0, 25)},
    {"SOLO CLAVI",  {64, 0, 28, 55}, { 1, 55,   0, 34}, 0, 0, FX(0, 0, 0, 16)},
    {"SOLO SYNTH",  {95, 0, 28, 55}, {20, 55, 127, 63}, 0, 0, FX(0, 0, 0, 24)},
    {"SOLO PLUTO",  {127, 0, 28, 55}, {26, 60, 127, 69}, 0, 0, FX(0, 0, 0, 32)},
};

static const engine_t ENG_ETHER_SOLO = {
    "SOLO", {"TONE", "SOLO"},
    {
        {"TONE", F_INT, 0, ES_MAX, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
    },
    ETHER_SOLO_PRESETS, sizeof(ETHER_SOLO_PRESETS) / sizeof(ETHER_SOLO_PRESETS[0]),
    1, ether_solo_note, ether_solo_render, 0xB71C, {P_E0, P_ATK, P_REL, P_SUS},
};
