/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* User presets (editor protocol v2, cmds 16-21; the SAVE > USER page): 32
 * slots in two storage.c objects (OBJ_UPRESET0/1, 0xDC000..0xDFFFF), 16
 * records each, mirrored in RAM so browsing never reads flash. A record:
 * engine, name, the instrument parameters, a 16-step pattern.
 *
 * A bank whose magic, record size or slot count differ reads as empty (Clipper: but its own 0.4 bank, converted); so
 * does a record with another UP_VER. A record keeps np = the P_COUNT it was
 * stored with; when that differs it is mapped by count: its last 8 values
 * are P_E0..P_E7, the first np - 8 are P_LEVEL.. in order, missing ones take
 * their defaults. So common parameters may only be added just before P_E0
 * (else bump UP_VER).
 *
 * With -DUP_HOST (host test) only the part above #ifndef UP_HOST is built;
 * it needs nothing but core.h. */
#ifndef UI_SMALL
#define UI_SMALL                                   /* (gfx.c: minsize on the device; a test alone: nothing) */
#endif
#define UP_PER_BANK 16u
#define UP_PMAX 72u                              /* room for P_COUNT to grow */
#define UP_USED 0xA5u
#define UP_VER 1u
#define UP_ETHER_FULL_VER 2u
#define UP_BANK_MAGIC 0x31425055u                /* "UPB1" */
typedef struct {
    uint8_t used, ver, engine, np;               /* UP_USED, UP_VER, engine, P_COUNT when stored */
    char name[12];                               /* ASCII 32..126, 0-padded (no 0 when 12 long) */
    int16_t p[UP_PMAX];
    uint8_t note[16], flags[16];                 /* note 0 = rest; flags 1 accent, 2 slide, 4 tie */
} up_rec_t;
typedef struct {
    uint32_t magic;
    uint16_t rsize, nslot;
    up_rec_t r[UP_PER_BANK];
} up_bank_t;
_Static_assert(sizeof(up_rec_t) == 192, "user preset record layout (SLOOP's and Clipper's: one bank for both)");
_Static_assert(P_COUNT < 128, "user preset record: P_COUNT");
#if CLIPPER_SYNTH
/* Clipper: the record SLOOP reads (the banks are shared when the FM-1 goes from one firmware to the other: a bank of
 * another shape reads as empty there, and a save there writes over it). A Clipper record holds SLOOP 2.5's layout
 * (np = UP_NP: the 53 common parameters, then P_E0..P_E7), and its 25 parameters SLOOP has not (LFO 2, ENV 2, the
 * matrix: P_L2RATE .. P_M6AMT) packed in the record's spare values p[UP_NP .. UP_NP + 9] (129 bits), marked
 * UP_XMAGIC in p[71] (SLOOP leaves them 0: up_store clears the record). SLOOP maps it by count (its own new values
 * at their defaults); a SLOOP record (np 61, or 71 from 2.6) here: the common ones by place, the engine's 8 last, the
 * rest (2.6's INSERT and the like, which Clipper has not) dropped, LFO 2 / ENV 2 / the matrix at their defaults.
 * Clipper 0.4's own bank (232-byte records, np 86) is read and made this one (up_bank_check) */
#define UP_E0V 53u                               /* P_E0 of SLOOP 2.4 / 2.5 and of the stored layout */
#define UP_NP (UP_E0V + 8u)
#define UP_NX ((uint32_t)P_IMIX + 1u - UP_E0V)    /* the Clipper parameters packed (0.8's MOD SEQ and SPICE: up_side) */
#define UP_NX4 25u                               /* .. by 0.4 / 0.5 (LFO 2, ENV 2, the matrix) */
#define UP_XMAGIC 0x434C                         /* "CL": a 0.4 / 0.5 record (p[71]) */
#define UP_XMAGIC6 0x4Du                         /* 0.6: p[71]'s low byte; its high byte the stream's bits 160..167 */
#define UP_RSIZE_04 232u                         /* Clipper 0.4's record (92 values) */
#define UP_NP_V26 71u
#define UP_P04 86u                               /* Clipper 0.4's P_COUNT, and its P_E0 */
#define UP_E004 78u                            /* SLOOP 2.6's records: its INSERT at p[53..57] */
static const uint8_t UP_XW[UP_NX] = {7, 3, 1, 7, 7, 7, 7, 4, 4, 7, 4, 4, 7, 4, 4, 7, 4, 4, 7, 4, 4, 7, 4, 4, 7,
                                     4, 7, 7, 7, 7};   /* bits (0.6: + the INSERT's TYPE, A, B, C, MIX) */
_Static_assert(UP_NX == 30u && P_L2RATE == UP_E0V && P_ITYPE == UP_E0V + UP_NX4 && P_IMIX + 1 == P_MSRATE &&
               P_SLOOP == P_SPREAD - 1, "the packed parameters, in order");
#define UP_XMS 161u                              /* (0.8) a bit of the stream: note / flags hold the MOD SEQ's steps */
/* bit k of the packed stream: the record's p[UP_NP + k / 16] for k < 160, then p[71]'s high byte */
UI_SMALL static int16_t *up_xword(int16_t *p, uint32_t k, uint32_t *sh)
{
    if (k < 160u) {
        *sh = k & 15u;
        return &p[UP_NP + (k >> 4)];
    }
    *sh = 8u + (k - 160u);
    return &p[UP_PMAX - 1u];
}
UI_SMALL static void up_xpack(int16_t *p, const int16_t *x)   /* x: P_L2RATE .. P_IMIX -> the record's p */
{
    uint32_t i, j, bit = 0, sh;
    for (i = 0; i < 10u; i++)
        p[UP_NP + i] = 0;
    p[UP_PMAX - 1u] = UP_XMAGIC6;
    for (i = 0; i < UP_NX; i++) {
        uint32_t v = (uint32_t)clamp(x[i] - TP[UP_E0V + i].min, 0, (1 << UP_XW[i]) - 1);
        if (UP_E0V + i >= P_M1SRC && UP_E0V + i <= P_M6AMT && (UP_E0V + i - P_M1SRC) % 3u == 0u)
            v = (uint32_t)clamp(x[i], 0, MS_NSRC - 1) & 15u;   /* (1.0: a source's fifth bit in the tail) */
        for (j = 0; j < UP_XW[i]; j++, bit++)
            if ((v >> j) & 1u) {
                int16_t *w = up_xword(p, bit, &sh);
                *w = (int16_t)((uint16_t)*w | (uint16_t)(1u << sh));
            }
    }
}
UI_SMALL static void up_xunpack(const int16_t *p, int16_t *x, uint32_t nx)   /* the first nx of them */
{
    uint32_t i, j, bit = 0, sh;
    for (i = 0; i < nx; i++) {
        uint32_t v = 0;
        for (j = 0; j < UP_XW[i]; j++, bit++) {
            const int16_t *w = up_xword((int16_t *)p, bit, &sh);
            v |= (((uint32_t)(uint16_t)*w >> sh) & 1u) << j;
        }
        x[i] = (int16_t)((int32_t)v + TP[UP_E0V + i].min);
    }
}
_Static_assert(160u + 8u >= 129u + 32u, "the packed parameters fit the record's spare values");
/* Clipper's own record: 0 none, 4 of 0.4 / 0.5 (25 packed), 6 of 0.6 (30) */
UI_SMALL static int up_xrec(const up_rec_t *r)
{
    if (r->np != UP_NP)
        return 0;
    if (r->p[UP_PMAX - 1u] == UP_XMAGIC)
        return 4;
    return ((uint16_t)r->p[UP_PMAX - 1u] & 0xFFu) == UP_XMAGIC6 ? 6 : 0;
}
static uint8_t up_ld[8u + UP_PER_BANK * UP_RSIZE_04] __attribute__((section(".pool")));   /* (a 0.4 bank, loading) */
static up_bank_t up_bank[UP_LEGACY_SLOTS / UP_PER_BANK] __attribute__((section(".pool")));
/* 0.8: what the record has no room for (the MOD SEQ's RATE LEN SMTH START, SPICE, DICE: UP_NS values) rides in the
 * bank's side record (storage.c st_side: SLOOP never sees it), a slot's bytes v[0] = 1 (set), then each value - its
 * minimum; a slot without them (an older save, SLOOP's) loads their defaults. The steps: the record's note / flags
 * (16 + 16 bytes, two steps a byte, + 8: SLOOP stores its pattern there and loads none of it), marked by UP_XMS */
/* 0.9: + VINTAGE and LOOP (UP_NS 8): a slot's v[0] 2; 0.8's side (UPS8, 8 bytes a slot, v[0] 1, 6 values) still read */
#define UP_NS ((uint32_t)P_SPREAD - P_MSRATE)
#define UP_NS8 6u                                /* (0.8's) */
#define UP_SIDE_MAGIC 0x39535055u                /* "UPS9" */
#define UP_SIDE_MAGIC8 0x38535055u               /* "UPS8" (0.8) */
typedef struct {
    uint32_t magic;
    uint8_t v[UP_PER_BANK][10];
    uint32_t crc;
} up_side_t;
typedef struct {
    uint32_t magic;
    uint8_t v[UP_PER_BANK][8];
    uint32_t crc;
} up_side8_t;
_Static_assert(UP_NS == 8u && sizeof(up_side_t) == 168u && sizeof(up_side8_t) == 136u, "the user presets' side record");
static up_side_t up_side[UP_LEGACY_SLOTS / UP_PER_BANK];
static uint8_t up_xs[10];                        /* the side bytes of the record up_rec_set made last (up_put's) */
/* 1.0: SPREAD .. the matrix's slot 12 (UP_NT values) ride in the bank's tail (storage.c st_tail: after the payload, in
 * the rest of its sector: SLOOP and older versions never see it, their save erases it), with the fifth bit of slots
 * 1..6's sources (the record keeps four: LFO 3 and the macros are 15..19). A slot's bytes: v[0] 1 (set), v[1] the
 * fifth bits (slot k: bit k), then each value - its minimum; a slot without them loads their defaults */
#define UP_NT ((uint32_t)P_E0 - P_SPREAD)
#define UP_TAIL_MAGIC 0x30315055u                /* "UP10" */
typedef struct {
    uint32_t magic;
    uint8_t v[UP_PER_BANK][UP_NT + 2u];
    uint32_t crc;
} up_tail_t;
_Static_assert(UP_NT == 27u && sizeof(up_tail_t) + sizeof(up_bank_t) <= 3840u, "the user presets' tail fits the sector");
static up_tail_t up_tail[UP_LEGACY_SLOTS / UP_PER_BANK] __attribute__((section(".pool")));
static uint8_t up_xt[UP_NT + 2u];                /* the tail bytes of the record up_rec_set made last */
UI_SMALL static const uint8_t *up_tail_of(const up_rec_t *r)   /* a record's tail bytes, 0 = none */
{
    uint32_t b;
    for (b = 0; b < UP_LEGACY_SLOTS / UP_PER_BANK; b++)
        if (r >= up_bank[b].r && r < up_bank[b].r + UP_PER_BANK)
            return up_tail[b].magic == UP_TAIL_MAGIC && up_tail[b].v[r - up_bank[b].r][0] == 1u ? up_tail[b].v[r - up_bank[b].r] : 0;
    return up_xt[0] == 1u ? up_xt : 0;
}
UI_SMALL static const uint8_t *up_side_of(const up_rec_t *r)   /* a record's side bytes, 0 = none */
{
    uint32_t b;
    for (b = 0; b < UP_LEGACY_SLOTS / UP_PER_BANK; b++)
        if (r >= up_bank[b].r && r < up_bank[b].r + UP_PER_BANK)
            return up_side[b].magic == UP_SIDE_MAGIC ? up_side[b].v[r - up_bank[b].r] : 0;
    return up_xs;
}
UI_SMALL static int up_has_ms(const up_rec_t *r)          /* note / flags hold the MOD SEQ */
{
    uint32_t sh;
    const int16_t *w;
    if (up_xrec(r) != 6)
        return 0;
    w = up_xword((int16_t *)r->p, UP_XMS, &sh);
    return ((uint16_t)*w >> sh) & 1u;
}
UI_SMALL static void up_ms_put(up_rec_t *r, int8_t (*ms)[MSEQ_STEPS])   /* (after up_rec_set) */
{
    uint32_t n, sh;
    int16_t *w = up_xword(r->p, UP_XMS, &sh);
    for (n = 0; n < 32u; n++) {
        uint32_t lo = (uint32_t)clamp(ms[(2u * n) / MSEQ_STEPS][(2u * n) % MSEQ_STEPS] + 8, 0, 15);
        uint32_t hi = (uint32_t)clamp(ms[(2u * n + 1u) / MSEQ_STEPS][(2u * n + 1u) % MSEQ_STEPS] + 8, 0, 15);
        (n < 16u ? r->note : r->flags)[n % 16u] = (uint8_t)(lo | hi << 4);
    }
    *w = (int16_t)((uint16_t)*w | (uint16_t)(1u << sh));
}
UI_SMALL static void up_ms_get(const up_rec_t *r, int8_t (*ms)[MSEQ_STEPS])
{
    uint32_t n;
    for (n = 0; n < 32u; n++) {
        uint32_t b = (n < 16u ? r->note : r->flags)[n % 16u];
        ms[(2u * n) / MSEQ_STEPS][(2u * n) % MSEQ_STEPS] = (int8_t)((int32_t)(b & 15u) - 8);
        ms[(2u * n + 1u) / MSEQ_STEPS][(2u * n + 1u) % MSEQ_STEPS] = (int8_t)((int32_t)(b >> 4) - 8);
    }
}
#else
#define UP_E0V ((uint32_t)P_E0)
static up_bank_t up_bank[UP_LEGACY_SLOTS / UP_PER_BANK];
#endif

#if CLIPPER_SYNTH
/* Two 48-sound banks in the previously unused gap after the application. The original
 * 32 slots stay in their existing sectors. A compact slot keeps ÉTHER's sound and play
 * controls plus its Solo layer; the personal pattern is kept with the working project. */
#define UP_COMPACT_COUNT 48u
#define UP_COMPACT_BYTES 80u
static const uint8_t up_compact_ids[] = {
    P_E0,P_E1,P_E2,P_E3,P_E4,P_E5,P_E6,P_E7, P_ATK,P_DEC,P_SUS,P_REL,
    P_DIST,P_CHOR,P_DLY,P_REV,P_VINT,P_SPREAD,P_ITYPE,P_IA,P_IB,P_IC,P_IMIX,
    P_TFLT,P_LEVEL,P_PAN,P_VOICE,P_GLIDE, P_AMODE,P_ARATE,P_AOCT,P_AGATE,
    P_ASWING,P_APROB,P_AHOLD,P_AORDER,P_ROOT,P_SCALE,P_QUANT,P_CHORD,P_STRUM,
    P_VLEAD,P_SPICE,P_DICE,P_SLOOP,P_MAC1,P_MAC2,P_MAC3,P_MAC4,
};
static const uint8_t up_solo_ids[] = {
    P_E0,P_LYMODE,P_LYSPLIT,P_LYOCT,P_LEVEL,P_PAN,P_ATK,P_DEC,P_SUS,P_REL,P_REV,P_LYCH,P_LD_AMP,P_E1,P_E2,P_E3,P_GLIDE,
};
typedef struct {
    char name[12];
    uint8_t engine, has_solo;
    union {
        struct {
            int8_t value[NELEM(up_compact_ids)];
            int8_t solo[NELEM(up_solo_ids)];
        };
        uint8_t full[NELEM(up_compact_ids) + NELEM(up_solo_ids)];
    };
} up_compact_t;
_Static_assert(sizeof(up_compact_t) == UP_COMPACT_BYTES, "compact sound slots");
_Static_assert(UP_LEGACY_SLOTS + 2u * UP_COMPACT_COUNT == UP_SLOTS, "128 user slots");
static up_compact_t up_compact[2][UP_COMPACT_COUNT] __attribute__((section(".pool")));
/* Full ETHER snapshots use the existing record sizes and A/B flash sectors.
 * Old slots keep their original decoder. A versioned slot is rewritten only
 * when the player explicitly saves to that slot. */
#define UP_COMPACT_FULL_ENGINE 0xFEu
static const uint8_t up_sound_strings[] = {
    P_E0,P_E1,P_E2,P_E3,P_E4,P_E5,P_E6,P_E7, P_ATK,P_DEC,P_SUS,P_REL,
    P_PAN,P_LEVEL,P_IA,P_IB,P_IC,P_ITYPE,P_IMIX,P_DLY,P_CHOR,P_REV,
    P_VINT,P_SPREAD,P_ROOT,P_SCALE,P_CHORD,P_AHOLD,
};
static const uint8_t up_sound_solo[] = {
    P_E0,P_E1,P_E2,P_E3,P_E4,P_ATK,P_DEC,P_SUS,P_REL,P_LEVEL,P_PAN,
    P_LYMODE,P_LYSPLIT,P_LYOCT,P_VOICE,P_GLIDE,P_LD_AMP,P_REV,P_CHOR,P_DLY,
};
static const uint8_t up_sound_fx[] = {
    G_CRATE,G_CDEPTH,G_RTYPE,G_RSIZE,G_RDAMP,G_DMODE,G_DFDBK,G_DMIX,
};
typedef struct {
    int8_t strings[NELEM(up_sound_strings)];
    uint8_t solo[NELEM(up_sound_solo)];
    int8_t fx[NELEM(up_sound_fx)];
    int8_t strings_eq[NELEM(ether_eq_gain)], solo_eq[NELEM(ether_solo_eq_gain)];
    uint8_t flags, send, delay_lo, delay_hi;
} up_sound_t;
_Static_assert(sizeof(up_sound_t) <= sizeof(((up_compact_t *)0)->full), "full sound fits compact slots");
_Static_assert(sizeof(up_sound_t) <= sizeof(((up_rec_t *)0)->p), "full sound fits legacy slots");

static void up_sound_capture(up_sound_t *sound)
{
    uint32_t i;
    fm1_irq_off();
    for (i = 0; i < NELEM(up_sound_strings); i++)
        sound->strings[i] = (int8_t)trk[0].p[up_sound_strings[i]];
    for (i = 0; i < NELEM(up_sound_solo); i++)
        sound->solo[i] = (uint8_t)trk[1].p[up_sound_solo[i]];
    for (i = 0; i < NELEM(up_sound_fx); i++)
        sound->fx[i] = (int8_t)song.g[up_sound_fx[i]];
    for (i = 0; i < NELEM(ether_eq_gain); i++)
        sound->strings_eq[i] = (int8_t)ether_eq_gain[i];
    for (i = 0; i < NELEM(ether_solo_eq_gain); i++)
        sound->solo_eq[i] = (int8_t)ether_solo_eq_gain[i];
    sound->flags = (ether_eq_enabled ? 1u : 0u) | (ether_solo_eq_enabled ? 2u : 0u) |
        (trk[1].eng_req == ENGI_ETHER_SOLO ? 4u : 0u);
    sound->send = (uint8_t)ether_fx_send;
    sound->delay_lo = (uint8_t)ether_delay_ms;
    sound->delay_hi = (uint8_t)((uint16_t)ether_delay_ms >> 8);
    fm1_irq_on();
}

/* The caller holds the audio interrupt while applying a complete sound. */
static void up_sound_restore(const up_sound_t *sound)
{
    uint32_t i;
    for (i = 0; i < NELEM(up_sound_strings); i++)
        trk[0].p[up_sound_strings[i]] = sound->strings[i];
    if (sound->flags & 4u) {
        trk[1].eng_req = ENGI_ETHER_SOLO;
        for (i = 0; i < NELEM(up_sound_solo); i++) {
            uint32_t id = up_sound_solo[i];
            trk[1].p[id] = id == P_E0 ? (int16_t)sound->solo[i] : (int16_t)(int8_t)sound->solo[i];
        }
        trk[1].p[P_GLMODE] = trk[1].p[P_VOICE] == V_LEGATO;
        panic_req |= 2u;
    }
    for (i = 0; i < NELEM(up_sound_fx); i++)
        song.g[up_sound_fx[i]] = sound->fx[i];
    for (i = 0; i < NELEM(ether_eq_gain); i++)
        ether_eq_gain[i] = sound->strings_eq[i];
    for (i = 0; i < NELEM(ether_solo_eq_gain); i++)
        ether_solo_eq_gain[i] = sound->solo_eq[i];
    ether_eq_enabled = !!(sound->flags & 1u);
    ether_solo_eq_enabled = !!(sound->flags & 2u);
    ether_fx_send = sound->send;
    ether_delay_ms = (int16_t)(sound->delay_lo | ((uint16_t)sound->delay_hi << 8));
}

static up_rec_t up_compact_proxy;
static const up_compact_t *up_proxy_source;

static up_compact_t *up_compact_at(uint32_t k)
{
    uint32_t offset = k - UP_LEGACY_SLOTS;
    return &up_compact[offset / UP_COMPACT_COUNT][offset % UP_COMPACT_COUNT];
}
#endif

UI_SMALL static up_rec_t *up_rec(uint32_t k)
{
#if CLIPPER_SYNTH
    if (k >= UP_LEGACY_SLOTS) {
        const up_compact_t *slot = up_compact_at(k);
        up_proxy_source = slot;
        memset(&up_compact_proxy, 0, sizeof up_compact_proxy);
        up_compact_proxy.used = UP_USED;
        int full = slot->engine == UP_COMPACT_FULL_ENGINE;
        up_compact_proxy.ver = full ? UP_ETHER_FULL_VER : UP_VER;
        up_compact_proxy.engine = full ? ENGI_STRINGS : slot->engine;
        if (full)
            memcpy(up_compact_proxy.p, slot->full, sizeof(up_sound_t));
        up_compact_proxy.np = 8;
        memcpy(up_compact_proxy.name, slot->name, sizeof slot->name);
        return &up_compact_proxy;
    }
#endif
    return &up_bank[k / UP_PER_BANK].r[k % UP_PER_BANK];
}

UI_SMALL static int up_valid(const up_rec_t *r)
{
    return r->used == UP_USED &&
           (r->ver == UP_VER || (CLIPPER_SYNTH && r->ver == UP_ETHER_FULL_VER && r->engine == ENGI_STRINGS)) &&
           r->engine < NENGINES && r->np >= 8u && r->np <= UP_PMAX &&
           r->name[0];
}

UI_SMALL static int up_used(uint32_t k)
{
    if (k >= UP_SLOTS)
        return 0;
#if CLIPPER_SYNTH
    if (k >= UP_LEGACY_SLOTS) {
        const up_compact_t *slot = up_compact_at(k);
        return slot->name[0] && (slot->engine == ENGI_STRINGS || slot->engine == ENGI_ETHER_SOLO || slot->engine == UP_COMPACT_FULL_ENGINE);
    }
#endif
    return up_valid(up_rec(k));
}

/* today's values v (P_COUNT) into record r (np, p[]) */
UI_SMALL static void up_rec_set(up_rec_t *r, const int16_t *v)
{
    uint32_t i;
#if CLIPPER_SYNTH
    r->np = UP_NP;
    for (i = 0; i < UP_E0V; i++)
        r->p[i] = v[i];
    for (i = 0; i < 8u; i++)
        r->p[UP_E0V + i] = v[P_E0 + i];
    up_xpack(r->p, &v[UP_E0V]);
    up_xs[0] = 2;
    for (i = 0; i < UP_NS; i++)
        up_xs[1u + i] = (uint8_t)clamp(v[P_MSRATE + i] - TP[P_MSRATE + i].min, 0, 255);
    up_xt[0] = 1;                                       /* (1.0) the tail's */
    up_xt[1] = 0;
    for (i = 0; i < MX_SLOTS6; i++)
        if (clamp(v[mx_pid(i)], 0, MS_NSRC - 1) & 16)
            up_xt[1] |= (uint8_t)(1u << i);
    for (i = 0; i < UP_NT; i++)
        up_xt[2u + i] = (uint8_t)clamp(v[P_SPREAD + i] - TP[P_SPREAD + i].min, 0, 255);
#else
    r->np = P_COUNT;
    for (i = 0; i < P_COUNT; i++)
        r->p[i] = v[i];
#endif
}

/* the record's values in today's P_* order (mapped by count, see the top); def = the defaults */
UI_SMALL static void up_params(const up_rec_t *r, int16_t *out, const int16_t *def)
{
    uint32_t i, nc = r->np - 8u, ncm = nc < UP_E0V ? nc : UP_E0V;   /* (the common ones it has, by place) */
    for (i = 0; i < P_E0; i++)
        out[i] = i < ncm ? r->p[i] : def[i];
    for (i = 0; i < 8u; i++)
        out[P_E0 + i] = r->p[nc + i];
#if CLIPPER_SYNTH
    if (up_xrec(r))                                     /* Clipper's own: LFO 2, ENV 2, the matrix (0.6: the INSERT) */
        up_xunpack(r->p, &out[UP_E0V], up_xrec(r) == 6 ? UP_NX : UP_NX4);
    else if (r->np == UP_NP_V26)                        /* SLOOP 2.6's: its INSERT, the same types and values */
        for (i = 0; i < 5u; i++)
            out[P_ITYPE + i] = r->p[UP_E0V + i];
    {
        const uint8_t *sd = up_xrec(r) ? up_side_of(r) : 0;   /* (0.8) the MOD SEQ's and SPICE's: the side's */
        uint32_t nv = !sd ? 0u : sd[0] == 2u ? UP_NS : sd[0] == 1u ? UP_NS8 : 0u;   /* (0.8's: 6 of them) */
        for (i = 0; i < UP_NS; i++)
            out[P_MSRATE + i] = i < nv ? (int16_t)(sd[1u + i] + TP[P_MSRATE + i].min) : def[P_MSRATE + i];
    }
    {
        const uint8_t *tl = up_xrec(r) ? up_tail_of(r) : 0;   /* (1.0) SPREAD .. slot 12, the sources' fifth bits */
        for (i = 0; i < UP_NT; i++)
            out[P_SPREAD + i] = tl ? (int16_t)(tl[2u + i] + TP[P_SPREAD + i].min) : def[P_SPREAD + i];
        if (tl)
            for (i = 0; i < MX_SLOTS6; i++)
                if ((tl[1] >> i) & 1u)
                    out[mx_pid(i)] = (int16_t)(out[mx_pid(i)] | 16);
    }
#endif
}

UI_SMALL static void up_bank_check(uint32_t b, int len)  /* after loading bank b (len bytes, -1 = none): wrong shape -> empty */
{
    up_bank_t *bk = &up_bank[b];
    if (len != (int)sizeof *bk || bk->magic != UP_BANK_MAGIC || bk->rsize != sizeof(up_rec_t) ||
        bk->nslot != UP_PER_BANK)
        memset(bk, 0, sizeof *bk);
}
#if CLIPPER_SYNTH
/* a stored bank (len bytes of src, -1 = none) into bank b: today's as it is, Clipper 0.4's (232-byte records, np 86,
 * P_E0 at 78) made today's record by record. 1: it was 0.4's (to be written back, so SLOOP reads it too) */
UI_SMALL static int up_bank_import(uint32_t b, const uint8_t *src, int len)
{
    up_bank_t *bk = &up_bank[b];
    const up_bank_t *h = (const up_bank_t *)src;
    memset(&up_tail[b], 0, sizeof up_tail[b]);          /* (1.0: the tail is the sector's; up_boot loads it after) */
    if (len == (int)(8u + UP_PER_BANK * UP_RSIZE_04) && h->magic == UP_BANK_MAGIC && h->rsize == UP_RSIZE_04 &&
        h->nslot == UP_PER_BANK) {
        uint32_t k, i;
        memset(bk, 0, sizeof *bk);
        bk->magic = UP_BANK_MAGIC;
        bk->rsize = sizeof(up_rec_t);
        bk->nslot = UP_PER_BANK;
        for (k = 0; k < UP_PER_BANK; k++) {
            const uint8_t *o = src + 8u + k * UP_RSIZE_04;   /* used ver engine np, name[12], p[92], note, flags */
            up_rec_t *r = &bk->r[k];
            int16_t v[P_COUNT], op[92];
            memcpy(op, o + 16, sizeof op);
            if (o[0] != UP_USED || o[1] != UP_VER || o[3] != UP_P04)
                continue;                                /* (0.4 wrote np = its P_COUNT: anything else stays empty) */
            r->used = o[0], r->ver = o[1], r->engine = o[2];
            memcpy(r->name, o + 4, sizeof r->name);
            for (i = 0; i < P_COUNT; i++)                /* (0.4's layout: today's but the INSERT) */
                v[i] = i < P_ITYPE ? op[i] : i < P_E0 ? TP[i].def : op[i - P_E0 + UP_E004];
            up_rec_set(r, v);
            memcpy(r->note, o + 16 + sizeof op, 16);
            memcpy(r->flags, o + 32 + sizeof op, 16);
        }
        return 1;
    }
    memset(bk, 0, sizeof *bk);
    if (len > 0 && len <= (int)sizeof *bk)
        memcpy(bk, src, (uint32_t)len);
    up_bank_check(b, len);
    return 0;
}
#endif

UI_SMALL static int up_name_ok(const uint8_t *s, uint32_t n)   /* 1..12 printable ASCII */
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}

UI_SMALL static void up_name(uint32_t k, char *b)       /* upper case, 0-terminated: b holds 13 */
{
    const up_rec_t *r = up_rec(k);
    uint32_t i;
    for (i = 0; i < 12u && r->name[i]; i++)
        b[i] = r->name[i] >= 'a' && r->name[i] <= 'z' ? (char)(r->name[i] - 32) : r->name[i];
    b[i] = 0;
}

UI_SMALL static void up_pat_norm(uint8_t *note, uint8_t *flags)   /* tie: no note; rest: no flags */
{
    *note &= 127u;
    if (*flags & 4u) {
        *note = 0;
        *flags = 4;
    } else {
        *flags = *note ? (uint8_t)(*flags & (SF_ACCENT | SF_SLIDE)) : 0u;
    }
}

UI_SMALL static void up_pat_from(up_rec_t *r, const step_t *st)   /* the first 16 steps -> the pattern */
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        r->note[i] = st[i].time == ST_NOTE && st[i].n ? st[i].note[0] : 0u;
        r->flags[i] = st[i].time == ST_TIE ? 4u : st[i].flags;
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
}

UI_SMALL static int up_pat_empty(const up_rec_t *r)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (r->note[i])
            return 0;
    return 1;
}

/* UP_PUT arguments: slot, engine, name, P_COUNT x v14, 16 x (note, flags) -> *r (values not yet
 * clamped); 0 ok, 1 bad arguments. *slot gets the slot byte when there is one. */
UI_SMALL static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    uint32_t i, n, k;
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;                                  /* after the name's 0 */
    if (a[0] >= UP_SLOTS || a[1] >= NENGINES || 2u + n >= na || !up_name_ok(a + 2, n) ||
        na < k + 2u * P_COUNT + 32u)
        return 1;
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = a[1];
    for (i = 0; i < n; i++)
        r->name[i] = (char)a[2 + i];
    {
        int16_t v[P_COUNT];
        for (i = 0; i < P_COUNT; i++, k += 2u)
            v[i] = (int16_t)((int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192);
        up_rec_set(r, v);
    }
    for (i = 0; i < 16u; i++, k += 2u) {
        r->note[i] = a[k];
        r->flags[i] = a[k + 1];
        up_pat_norm(&r->note[i], &r->flags[i]);
    }
    return 0;
}

#ifndef UP_HOST
UI_SMALL static const param_desc_t *up_desc(uint32_t e, uint32_t i)
{
    return i >= P_E0 ? &ENGINES[e]->edit[i - P_E0] : &TP[i];
}

UI_SMALL static void up_values(const up_rec_t *r, int16_t *v)   /* mapped and clamped for its engine */
{
    int16_t def[P_COUNT];
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        def[i] = up_desc(r->engine, i)->def;
#if CLIPPER_SYNTH
    if (r == &up_compact_proxy) {
        memcpy(v, def, sizeof def);
        for (i = 0; i < NELEM(up_compact_ids); i++)
            v[up_compact_ids[i]] = up_proxy_source->value[i];
    } else
#endif
    up_params(r, v, def);
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int16_t)clamp(v[i], up_desc(r->engine, i)->min, up_desc(r->engine, i)->max);
}

UI_SMALL static void up_boot(void)                      /* persist_boot: the banks from flash */
{
#if FELUCCA_FLASH
    uint32_t b;
#if CLIPPER_SYNTH
    _Static_assert(sizeof up_compact[0] == ST_PAYLOAD_MAX, "one compact bank per sector");
    for (b = 0; b < NELEM(up_compact); b++)
        if (!flash_ok || st_load(OBJ_ETHER_USER0 + b, up_compact[b], sizeof up_compact[b]) != sizeof up_compact[b])
            memset(up_compact[b], 0, sizeof up_compact[b]);
#endif
    for (b = 0; b < UP_LEGACY_SLOTS / UP_PER_BANK; b++)
#if CLIPPER_SYNTH
    {
        memset(&up_side[b], 0, sizeof up_side[b]);
        if (up_bank_import(b, up_ld, flash_ok ? st_load(OBJ_UPRESET0 + b, up_ld, sizeof up_ld) : -1))
            st_save(OBJ_UPRESET0 + b, &up_bank[b], sizeof up_bank[b]);   /* (a 0.4 bank: written back as SLOOP reads it) */
        else if (flash_ok && (st_side_load(OBJ_UPRESET0 + b, &up_side[b], sizeof up_side[b]) ||
                              up_side[b].magic != UP_SIDE_MAGIC ||
                              up_side[b].crc != st_crc32(&up_side[b], sizeof up_side[b] - 4u))) {
            up_side8_t o;                               /* (none, another firmware's, or 0.8's: made 0.9's) */
            uint32_t k;
            memset(&up_side[b], 0, sizeof up_side[b]);
            if (!st_side_load(OBJ_UPRESET0 + b, &o, sizeof o) && o.magic == UP_SIDE_MAGIC8 &&
                o.crc == st_crc32(&o, sizeof o - 4u)) {
                up_side[b].magic = UP_SIDE_MAGIC;
                for (k = 0; k < UP_PER_BANK; k++)
                    memcpy(up_side[b].v[k], o.v[k], sizeof o.v[k]);   /* (v[0] 1: its 6 values) */
                up_side[b].crc = st_crc32(&up_side[b], sizeof up_side[b] - 4u);
            }
        }
        memset(&up_tail[b], 0, sizeof up_tail[b]);       /* (1.0) the tail, when it is ours and whole (inside the loop:
                                                         * each bank's; 1.0's first build ran it once, after the loop, on
                                                         * up_tail[2], past the array, and never read the tails back) */
        if (flash_ok && (st_tail_load(OBJ_UPRESET0 + b, &up_tail[b], sizeof up_tail[b]) ||
                         up_tail[b].magic != UP_TAIL_MAGIC || up_tail[b].crc != st_crc32(&up_tail[b], sizeof up_tail[b] - 4u)))
            memset(&up_tail[b], 0, sizeof up_tail[b]);
    }
#else
        up_bank_check(b, flash_ok ? st_load(OBJ_UPRESET0 + b, &up_bank[b], sizeof up_bank[b]) : -1);
#endif
#endif
}

#if CLIPPER_SYNTH
static int up_compact_put(uint32_t k, const up_compact_t *next)
{
    uint32_t b = (k - UP_LEGACY_SLOTS) / UP_COMPACT_COUNT;
    up_compact_t *slot = up_compact_at(k), previous = *slot;
    *slot = *next;
#if FELUCCA_FLASH
    if (flash_ok && st_save(OBJ_ETHER_USER0 + b, up_compact[b], sizeof up_compact[b])) {
        *slot = previous;
        return 2;
    }
#else
    (void)b;
    (void)previous;
#endif
    if (!next->name[0]) {
        uint32_t i;
        for (i = 0; i < NTRK; i++)
            if (trk[i].user == k + 1u)
                trk[i].user = 0;
    }
    up_gen++;
    return flash_ok ? 0 : 3;
}
#endif

/* record k = *r (0: erase), then the bank to flash: 0 ok, 2 flash error, 3 no flash (kept in RAM) */
UI_SMALL static int up_put(uint32_t k, const up_rec_t *r)
{
#if CLIPPER_SYNTH
    if (k >= UP_LEGACY_SLOTS) {
        const up_compact_t empty = {0};
        return r ? 2 : up_compact_put(k, &empty);
    }
#endif
    up_bank_t *bk = &up_bank[k / UP_PER_BANK];
    bk->magic = UP_BANK_MAGIC;
    bk->rsize = sizeof(up_rec_t);
    bk->nslot = UP_PER_BANK;
    if (r)
        *up_rec(k) = *r;
    else
        memset(up_rec(k), 0, sizeof(up_rec_t));
#if CLIPPER_SYNTH
    {   /* (0.8) its side bytes: up_rec_set's (made just before), none when erased */
        up_side_t *sd = &up_side[k / UP_PER_BANK];
        if (sd->magic != UP_SIDE_MAGIC)
            memset(sd, 0, sizeof *sd);
        sd->magic = UP_SIDE_MAGIC;
        if (r)
            memcpy(sd->v[k % UP_PER_BANK], up_xs, sizeof up_xs);
        else
            memset(sd->v[k % UP_PER_BANK], 0, sizeof sd->v[0]);
        sd->crc = st_crc32(sd, sizeof *sd - 4u);
    }
    {   /* (1.0) its tail bytes the same */
        up_tail_t *tl = &up_tail[k / UP_PER_BANK];
        if (tl->magic != UP_TAIL_MAGIC)
            memset(tl, 0, sizeof *tl);
        tl->magic = UP_TAIL_MAGIC;
        if (r)
            memcpy(tl->v[k % UP_PER_BANK], up_xt, sizeof up_xt);
        else
            memset(tl->v[k % UP_PER_BANK], 0, sizeof tl->v[0]);
        tl->crc = st_crc32(tl, sizeof *tl - 4u);
    }
#endif
    if (!r) {
        uint32_t i;
        for (i = 0; i < NTRK; i++)
            if (trk[i].user == k + 1u)
                trk[i].user = 0;
    }
    up_gen++;
#if FELUCCA_FLASH
    if (flash_ok) {
        int rc;
#if CLIPPER_SYNTH
        st_side = &up_side[k / UP_PER_BANK];
        st_side_len = sizeof(up_side_t);
        st_tail = &up_tail[k / UP_PER_BANK];
        st_tail_len = sizeof(up_tail_t);
#endif
        rc = st_save(OBJ_UPRESET0 + k / UP_PER_BANK, bk, sizeof *bk);
        st_side = 0;
        st_tail = 0;
        return rc ? 2 : 0;
    }
#endif
    return 3;
}

UI_SMALL static void up_slot_label(char *b, uint32_t k)  /* U01..U128 */
{
    uint32_t n = k + 1u, i = 0;
    b[i++] = 'U';
    if (n >= 100u)
        b[i++] = (char)('0' + n / 100u);
    b[i++] = (char)('0' + n / 10u % 10u);
    b[i++] = (char)('0' + n % 10u);
    b[i] = 0;
}

/* the selected part's sound -> slot k; name 0 or "": engine name + slot number ("ANALOG 07").
 * 1 = the drum track is selected (it has no sound to store) */
UI_SMALL static int up_store(uint32_t k, const char *name)
{
    up_rec_t r;
    uint32_t i;
    if (is_drum(TSEL))
        return 1;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.ver = UP_VER;
    r.engine = TSEL->eng_req;
    if (name && name[0]) {
        for (i = 0; i < 12u && name[i]; i++)
            r.name[i] = name[i];
    } else {
        char b[16], l[5];
        str_cpy(b, ENGINES[TSEL->eng_req]->name, 9);
        up_slot_label(l, k);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), l + 1, 4);
        for (i = 0; i < 12u && b[i]; i++)
            r.name[i] = b[i];
    }
#if CLIPPER_SYNTH
    if (TSEL == &trk[0] && r.engine == ENGI_STRINGS) {
        up_sound_t sound;
        up_sound_capture(&sound);
        if (k >= UP_LEGACY_SLOTS) {
            up_compact_t compact = {0};
            memcpy(compact.name, r.name, sizeof compact.name);
            compact.engine = UP_COMPACT_FULL_ENGINE;
            memcpy(compact.full, &sound, sizeof sound);
            return up_compact_put(k, &compact);
        }
        r.ver = UP_ETHER_FULL_VER;
        r.np = 8;
        memcpy(r.p, &sound, sizeof sound);
        memset(up_xs, 0, sizeof up_xs);
        memset(up_xt, 0, sizeof up_xt);
        return up_put(k, &r);
    }
    if (k >= UP_LEGACY_SLOTS) {
        up_compact_t compact = {0};
        if (r.engine != ENGI_STRINGS && r.engine != ENGI_ETHER_SOLO)
            return 1;
        memcpy(compact.name, r.name, sizeof compact.name);
        compact.engine = r.engine;
        compact.has_solo = TSEL == &trk[0] && r.engine == ENGI_STRINGS && trk[1].eng_req == ENGI_ETHER_SOLO;
        for (i = 0; i < NELEM(up_compact_ids); i++)
            compact.value[i] = (int8_t)clamp(TSEL->p[up_compact_ids[i]], -128, 127);
        if (compact.has_solo)
            for (i = 0; i < NELEM(up_solo_ids); i++) {
                uint32_t id = up_solo_ids[i];
                int32_t value = trk[1].p[id];
                /* Two wheel target bits leave room for the Solo legato flag. */
                if (id == P_E1) {
                    if (trk[1].p[P_VOICE] == V_LEGATO)
                        value |= 4;
                    value |= ((trk[1].p[P_E4] + 4) / 8 > 15 ? 15 : (trk[1].p[P_E4] + 4) / 8) << 3;
                }
                compact.solo[i] = id == P_E0 ? (int8_t)(uint8_t)clamp(value, 0, ES_MAX)
                    : (int8_t)clamp(value, -128, 127);
            }
        return up_compact_put(k, &compact);
    }
#endif
    up_rec_set(&r, TSEL->p);
#if CLIPPER_SYNTH
    up_ms_put(&r, TSEL->ms);                            /* (0.8) the MOD SEQ's steps where the pattern was */
#else
    up_pat_from(&r, TSEL->step);
#endif
    return up_put(k, &r);
}

/* slot k -> the selected part's sound: engine and every parameter except its mix (LEVEL,
 * PAN, MUTE: the TRACKS faders) and its pattern parameters (param_kept). LIVE: the pattern
 * stored in the record is not loaded: changing the sound never changes the sequence.
 * 0 ok, 1 empty (or the drum track is selected) */
UI_SMALL static int up_load_to(track_t *t, uint32_t k)
{
    const up_rec_t *r;
    int16_t v[P_COUNT];
    uint32_t i;
    int keep_arp = arp_user_on(t);                      /* (1.0: the player's arp only, seq.c arp_snd) */
    if (!up_used(k) || is_drum(t))
        return 1;
    r = up_rec(k);
#if CLIPPER_SYNTH
    if (t == &trk[0] && r->ver == UP_ETHER_FULL_VER && r->engine == ENGI_STRINGS) {
        up_sound_t sound;
        memcpy(&sound, r->p, sizeof sound);
        hist_before_load();
        sound_fade_begin(t);
        fm1_irq_off();
        t->eng_req = ENGI_STRINGS;
        up_sound_restore(&sound);
        t->preset = 0;
        panic_req |= 1u;
        fm1_irq_on();
        t->user = (uint8_t)(k + 1u);
        sync_reload = 1;
        ui.force = 1;
        return 0;
    }
#endif
    up_values(r, v);
    for (i = 0; i < P_COUNT; i++)                       /* (LEN etc. of a kept pattern changed too, and */
        if (param_kept(i) || (keep_arp && i >= P_AMODE && i <= P_AORDER) ||   /* a preset pattern then counted as */
            (i == P_AHOLD && !t->p[P_AMODE] && t->p[P_AHOLD]))   /* edited; 0.7: the arp that runs goes on, KBD HOLD */
            v[i] = t->p[i];                             /* stays on, ui.c apply_preset_to) */
    if (!v[P_AMODE] && !t->p[P_AMODE])
        v[P_AHOLD] = t->p[P_AHOLD];                     /* (0.7) KBD HOLD (HOLD with the arp OFF) is the part's, not the
                                                         * preset's (an older preset's HOLD meant nothing there) */
#if CLIPPER_SYNTH
    if (t == &trk[0])
        hist_before_load();                             /* (0.7: the edits a step of their own, ui_synth.c) */
#endif
    sound_fade_begin(t);
    if (keep_arp)
        arp_keep_req |= (uint8_t)(1u << trk_index(t));  /* (0.7: its notes too) */
    arp_snd[trk_index(t) % NTRK] = (uint8_t)(keep_arp ? 0 : v[P_AMODE]);
    panic_req |= (uint8_t)(1u << trk_index(t));
    fm1_irq_off();                                      /* the audio ISR must not see half a sound */
    t->eng_req = r->engine;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = v[i];
#if CLIPPER_SYNTH
    if (t == &trk[0] && k >= UP_LEGACY_SLOTS && up_compact_at(k)->has_solo) {
        const up_compact_t *slot = up_compact_at(k);
        trk[1].eng_req = ENGI_ETHER_SOLO;
        for (i = 0; i < NELEM(up_solo_ids); i++)
            trk[1].p[up_solo_ids[i]] = up_solo_ids[i] == P_E0 ? (uint8_t)slot->solo[i] : slot->solo[i];
        trk[1].p[P_VOICE] = trk[1].p[P_E1] & 4 ? V_LEGATO : V_POLY;
        trk[1].p[P_E4] = ((trk[1].p[P_E1] >> 3) & 15) * 8;
        trk[1].p[P_E1] &= 3;
        trk[1].p[P_GLMODE] = trk[1].p[P_VOICE] == V_LEGATO;
        panic_req |= 2u;
    }
    if (up_has_ms(r))                                   /* (0.8) its MOD SEQ, or the shapes to start from */
        up_ms_get(r, t->ms);
    else
        mseq_init(t);
#endif
    t->preset = 0;
    fm1_irq_on();
    fm6_track_loaded(t);                                /* FM6: a user preset holds the PTCH and the macros */
    t->user = (uint8_t)(k + 1u);
    sync_reload = 1;
    ui.force = 1;
    return 0;
}
UI_SMALL static int up_load(uint32_t k) { return up_load_to(TSEL, k); }

UI_SMALL static uint32_t up_count(void)                 /* used slots */
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

UI_SMALL static uint32_t up_nth(uint32_t n)             /* slot of the n-th used one (n < up_count()) */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && !n--)
            return k;
    return 0;
}

UI_SMALL static uint32_t up_rank(uint32_t slot)         /* used slots before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

/* SAVE > USER page actions, with the message in the top bar */
UI_SMALL static void up_ui(uint32_t op, uint32_t k)     /* 0 load, 1 erase, 2 save */
{
    char l[5];
    int rc;
    up_slot_label(l, k);
    if (op != 1u && is_drum(TSEL)) {
        ui_message("DRUM TRACK: NO SOUND");
        return;
    }
    if (op < 2u && !up_used(k)) {
        ui_message("EMPTY SLOT");
        return;
    }
    if (op == 0u) {
        up_load(k);
        ui_say("LOADED ", l);
        return;
    }
    if (song.playing || transport_req) {               /* a flash erase stops the audio ~50 ms */
        ui_message("STOP BEFORE SAVE");
        return;
    }
    rc = op == 1u ? up_put(k, 0) : up_store(k, 0);
    if (rc == 3)
        ui_message(op == 1u ? "ERASED (RAM)" : "SAVED (RAM)");
    else if (rc)
        ui_message(op == 1u ? "ERASE ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "ERASED " : "SAVED ", l);
    ui.force = 1;
}
#endif
