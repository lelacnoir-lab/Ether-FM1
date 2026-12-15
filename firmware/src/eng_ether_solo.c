/* SPDX-License-Identifier: GPL-3.0-only */
/* ÉTHER Solo, a separate part so its signal can bypass the Strings Phaser.
 * Two phase accumulators preserve the octave relationship during a Bass morph.
 * The colours follow the harmonic profiles of the web prototype. */

enum { ES_PARTIALS = 9, ES_TONES = 8, ES_SEGMENT = 127, ES_HARMONIC_MAX = 223, ES_SAMPLE_STEP = 5, ES_MAX = 255 };
static const char *const es_tone_names[ES_TONES + SMP_NSETS] =
    {"BASS", "E-PIANO", "CLAVI", "SYNTH", "PLUTO", "REED", "SOFT BRASS", "GLASS BELL", SMP_SET_NAMES_INIT};

static uint32_t es_nearest_tone(int32_t value)
{
    value = clamp(value, 0, ES_MAX);
    if (value > ES_HARMONIC_MAX)
        return ES_TONES + (uint32_t)clamp((value - ES_HARMONIC_MAX - 1) / ES_SAMPLE_STEP, 0,
                                          SMP_NSETS - 1);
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
    if (!v->env && !v->env_out) {
        uint32_t tone = (uint32_t)clamp(t->p[P_E0], 0, ES_MAX);
        v->ph[0] = 0;
        v->ph[1] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        /* Latch the playback mode for the note so switching banks cannot
         * interrupt a sounding voice or reset a legato glide. */
        v->s[4] = tone > ES_HARMONIC_MAX ? (int32_t)(es_nearest_tone(tone) - ES_TONES + 1u) : 0;
        v->s[5] = clamp((int32_t)tone, 0, ES_HARMONIC_MAX);
    }
}

_Static_assert(ES_MAX - ES_HARMONIC_MAX >= (SMP_NSETS) * ES_SAMPLE_STEP,
               "Solo sample selections must fit the preset byte");

static void ether_solo_sample(voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t index = (uint32_t)v->s[4] - 1u;
    const uint8_t *data = SMP_DATA;
    const smp_zone_t *z = &SMP_ZONES[SMP_SETS[index].z0];
    int32_t pitch = clamp(m->pitch16 - z->root16, -1536, 1536);
    uint32_t step = (pow2_q16(pitch) >> 8) * (z->rate >> 8);
    uint32_t frac = v->ph[1], i;
    if (step > SMP_STEP_MAX)
        step = SMP_STEP_MAX;
    if (!v->ph[0])
        v->s[3] = sample_next_from(data, z, v, 1);
    for (i = 0; i < n; i++) {
        frac += step;
        while (frac >= 65536u) {
            frac -= 65536u;
            v->s[2] = v->s[3];
            v->s[3] = sample_next_from(data, z, v, 1);
        }
        int32_t sample = v->s[2] + (((v->s[3] - v->s[2]) * (int32_t)(frac >> 1)) >> 15);
        out[i] += voice_amp(sample, m, i);
    }
    v->ph[1] = frac;
}

static uint32_t es_partial_count(uint32_t inc)
{
    uint32_t n = inc ? 0x7fffffffu / inc : ES_PARTIALS;
    return n > ES_PARTIALS ? ES_PARTIALS : n;
}

static void ether_solo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t main_gain[ES_PARTIALS], bass_gain[ES_PARTIALS];
    if (v->s[4]) {
        ether_solo_sample(v, out, n, m);
        return;
    }
    if (t->p[P_E0] <= ES_HARMONIC_MAX)
        v->s[5] = clamp(t->p[P_E0], 0, ES_HARMONIC_MAX);
    uint32_t tone = (uint32_t)v->s[5];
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
