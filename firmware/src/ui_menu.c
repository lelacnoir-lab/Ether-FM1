/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SLOOP menu (HOME held), in sections as the pages are (2.4): SCREEN (COLOR, ZOOM), LIGHTS (LIGHTS, KEYS, NOTES),
 * AUDIO (LOWCUT, USB AUDIO, USB SERIAL), SYSTEM (HARDWARE CALIBRATION, ABOUT). SELECT goes to the section
 * before / after (stopping at the ends), KNOB 1..3 set the section's settings in order (the knob's colour marks
 * its row), PRESETS moves the cursor; OCT+ steps the cursor's setting round or opens it (CALIBRATION, ABOUT),
 * OCT- closes (from ABOUT: back to the section). */
/* ------------------------------------------------------------ menu --- */
/* 0.7 (after SLOOP 2.7): SCREEN + KNOB ACCEL, AUDIO + USB RATE (four rows: the fourth takes the help's place), MIDI
 * (CLOCK OUT, MPE), SYS (2ND CORE, CALIBRATION, ABOUT) */
#ifndef UI_SMALL
#define UI_SMALL                                   /* (gfx.c: minsize on the device; a test alone: nothing) */
#endif
enum { MI_RX, MI_TX, MI_MPE, MI_SYNC, MI_CLKOUT, MI_ZOOM, MI_ACCEL, MI_USB, MI_RATE,
       MI_SERIAL, MI_LOWCUT, MI_DIAG_PEAK, MI_DIAG_LATE, MI_DIAG_SHED, MI_DIAG_RESET, MI_CPU1, MI_PANEL, MI_ABOUT, MI_COUNT,
       MI_COLOR, MI_LIGHTS, MI_KEYS, MI_NOTES, MI_ADV };
static const char *const MI_NAME[MI_COUNT] = {
    "CHANNEL RX", "CHANNEL TX", "MPE", "CLOCK SOURCE", "CLOCK OUT",
    "ZOOM", "KNOB ACCEL", "USB AUDIO", "USB RATE", "USB SERIAL", "LOW CUT",
    "PEAK LOAD", "DMA LATE", "SHED REQUESTS", "RESET COUNTERS",
    "SECOND CORE", "CALIBRATION", "ABOUT"
};
enum { MS_MIDI, MS_SYNC, MS_SCREEN, MS_AUDIO, MS_DIAG, MS_SYSTEM, MS_COUNT };
static const char *const MS_NAME[MS_COUNT] = {"MIDI", "SYNC", "SCREEN", "AUDIO / USB", "AUDIO DIAGNOSTIC", "SYSTEM"};
static const uint8_t MS_FIRST[MS_COUNT + 1] = {MI_RX, MI_SYNC, MI_ZOOM, MI_USB, MI_DIAG_PEAK, MI_CPU1, MI_COUNT};
UI_SMALL static int mi_cpu1_have(void)                      /* the second core is running (cpu1.c; the host tests have none) */
{
#if FELUCCA_CPU1
    return cpu1_state == CPU1_OK;
#else
    return 0;
#endif
}
static const char *const USB_RATE_NAME[3] = {"AUTO", "44.1 KHZ", "48 KHZ"};
static const char *const LIGHTS_NAME[LIGHTS_N] = {"OFF", "LOW", "MID", "HIGH"};   /* every button lit, the labels readable */
static const char *const KEYS_NAME[KEYS_N] = {"OFF", "C KEYS", "WHITE KEYS", "ALL KEYS"};      /* keys lit too, at the LIGHTS level */
#define MI_Y0 26                                   /* the first row, under the section tabs */
#define MI_DY 50                                   /* a row: the label, the value in large type */

UI_SMALL static uint32_t mi_sec(uint32_t i)                 /* the section of item i */
{
    uint32_t k = 0;
    while (k + 1u < MS_COUNT && i >= MS_FIRST[k + 1u])
        k++;
    return k;
}
UI_SMALL static uint32_t mi_row(uint32_t i) { return i - MS_FIRST[mi_sec(i)]; }   /* its row: KNOB 1 + row sets it */

/* item i's value as shown, and its colour */
UI_SMALL static const char *mi_value(uint32_t i, uint16_t *c)
{
    static char channel[4], counter[16];
    *c = C_HI;
    switch (i) {
#if CLIPPER_SYNTH
    case MI_RX: return N_MIN_CH[midi_in_ch % 17u];
    case MI_TX: fmt_int(channel, 1 + (midi_out_ch & 15u)); return channel;
#endif
    case MI_SYNC: return N_SYNC[(uint32_t)song.g[G_SYNC] % NELEM(N_SYNC)];
    case MI_COLOR: return PALETTES[settings.palette].name;
    case MI_ZOOM: return settings.zoom ? "ON" : "OFF";
    case MI_LIGHTS: return LIGHTS_NAME[lights_lvl % LIGHTS_N];
    case MI_KEYS:
        *c = lights_lvl ? C_HI : C_DIM;               /* (needs LIGHTS) */
        return KEYS_NAME[lights_keys % KEYS_N];
    case MI_NOTES: return lights_notes ? "ON" : "OFF";
    case MI_LOWCUT: return settings.lowcut ? "ON" : "OFF";
    case MI_USB: return usb_full ? "FULL" : "MASTER";
    case MI_SERIAL: return usb_serial ? "ON" : "OFF";
    case MI_ACCEL: return knob_accel_off ? "OFF" : "ON";   /* (0.7) the knobs speed up with a fast turn */
    case MI_RATE: return USB_RATE_NAME[usb_rate % 3u];     /* (0.7) for hosts that record one rate badly */
    case MI_DIAG_PEAK:
        fmt_int(counter, (int32_t)diag_peak);
        str_cpy(counter + str_len(counter), "%", 2);
        return counter;
    case MI_DIAG_LATE:
        fmt_int(counter, (int32_t)diag_late);
        return counter;
    case MI_DIAG_SHED:
        fmt_int(counter, (int32_t)diag_shed);
        return counter;
    case MI_CPU1: return cpu1_off ? "OFF" : "ON";          /* (0.7) the second core renders half the voices */
    case MI_CLKOUT: return clk_out ? "ON" : "OFF";         /* (0.7) the MIDI clock out on USB while SYNC is INT */
    case MI_ADV: return step_adv_off ? "OFF" : "ON";       /* (1.0) the NOTES page's cursor moves on when the keys are let go */
#if CLIPPER_SYNTH
    case MI_MPE: return MPE_NAME[mpe_mode % MPE_MODES];
#endif
    default:
        *c = C_DIM;
        return "";                                    /* (an action: OCT+ opens it) */
    }
}

UI_SMALL static void draw_menu(void)
{
    const uint16_t bg = RGB(27, 19, 33), card = RGB(37, 27, 43);
    uint32_t sec = mi_sec(ui.menu_sel % MI_COUNT), i, h = ui.menu * 31u + ui.menu_sel;
    cv_oy = 0;
    for (i = MS_FIRST[sec]; i < MS_FIRST[sec + 1u]; i++) {
        uint16_t colour;
        h = str_hash(h, mi_value(i, &colour));
    }
    if (!ui.force && h == ui.menu_sig)
        return;
    ui.menu_sig = h;
    cv_begin(240, 57, bg);
    cv_text(9, 8, &FONT_S, "ETHER / SYSTEM", RGB(255, 85, 167));
    cv_line(12, 7, 15, 5, RGB(255, 85, 167));
    cv_rect(9, 27, 222, 1, RGB(91, 55, 82));
    cv_text(9, 34, &FONT_S, ui.menu == 2 ? "ABOUT" : MS_NAME[sec], RGB(249, 236, 245));
    cv_blit(0, 0);
    cv_begin(240, 116, bg);
    if (ui.menu == 2) {
        cv_text(9, 6, &FONT_S, FELUCCA_VERSION, RGB(249, 236, 245));
        cv_text(9, 32, &FONT_S, "STRING SYNTHESIZER", RGB(199, 181, 197));
        cv_text(9, 60, &FONT_S, "CLIPPER / SLOOP / FELUCCA", RGB(199, 181, 197));
        cv_text(9, 83, &FONT_S, "GPL-3.0", RGB(199, 181, 197));
    } else for (i = MS_FIRST[sec]; i < MS_FIRST[sec + 1u]; i++) {
        static const uint16_t knobs[] = {RGB(255, 85, 167), RGB(217, 147, 192), RGB(165, 160, 233), RGB(125, 203, 209)};
        uint32_t r = i - MS_FIRST[sec];
        int32_t y = (int32_t)r * 28, width;
        uint16_t colour;
        const char *value = mi_value(i, &colour);
        char k[] = {'K', (char)('1' + r), 0};
        if (!value[0])
            value = "OCT+";
        width = text_w(&FONT_S, value);
        cv_rect(9, y, 222, 26, card);
        cv_text(15, y + 3, &FONT_S, k, knobs[r]);
        cv_text(40, y + 3, &FONT_S, MI_NAME[i], RGB(249, 236, 245));
        cv_text(225 - width, y + 3, &FONT_S, value, RGB(249, 236, 245));
        if (i == ui.menu_sel)
            cv_rect(15, y + 22, 210, 1, knobs[r]);
    }
    cv_blit(0, 57);
    cv_begin(240, 67, bg);
    cv_text(9, 6, &FONT_S, "SELECT: PAGES", RGB(199, 181, 197));
    cv_text(9, 27, &FONT_S, "OCT-: BACK", RGB(199, 181, 197));
    cv_blit(0, 173);
}

UI_SMALL static void enc_drop(void)                             /* knob turns nobody takes */
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
}

UI_SMALL static void menu_close(void)
{
    if (song.playing || transport_req)
        settings_later = 1;                            /* (a flash write stops the audio: once stopped) */
    else
        settings_save();                               /* palette / panel table, if changed */
    ui.menu = 0;
    ui.force = 1;
    go_home();
}

/* item i: a knob turned s (> 0 right, < 0 left), or 0: OCT+ (steps round, toggles, or opens) */
UI_SMALL static void mi_set(uint32_t i, int32_t s)
{
    switch (i) {
#if CLIPPER_SYNTH
    case MI_RX:
        midi_in_ch = (uint8_t)(s ? clamp((int32_t)midi_in_ch + (s > 0 ? 1 : -1), 0, 16)
                                  : (midi_in_ch + 1u) % 17u);
        break;
    case MI_TX:
        midi_out_ch = (uint8_t)(s ? clamp((int32_t)midi_out_ch + (s > 0 ? 1 : -1), 0, 15)
                                   : (midi_out_ch + 1u) % 16u);
        break;
#endif
    case MI_SYNC:
        song.g[G_SYNC] = (int16_t)(s ? clamp(song.g[G_SYNC] + (s > 0 ? 1 : -1), 0, 2)
                                   : (song.g[G_SYNC] + 1u) % 3u);
        break;
    case MI_COLOR:                                     /* both ways round; OCT+ the next */
        settings.palette = (settings.palette + (s < 0 ? NPALETTES - 1u : 1u)) % NPALETTES;
        palette_set(settings.palette);
        break;
    case MI_ZOOM:
    case MI_LOWCUT: {                                  /* right ON, left OFF; OCT+ toggles */
        uint32_t *v = i == MI_LOWCUT ? &settings.lowcut : &settings.zoom;
        *v = s > 0 ? 1u : s < 0 ? 0u : !*v;
        fx_lowcut = (uint8_t)(settings.lowcut != 0);
        break;
    }
    case MI_USB:                                       /* right FULL, left MASTER */
        usb_full = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !usb_full);
        break;
    case MI_SERIAL:
        usb_serial = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !usb_serial);
        break;
    case MI_ACCEL:                                     /* (0.7) right ON, left OFF; OCT+ toggles */
        knob_accel_off = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !knob_accel_off);
        break;
    case MI_RATE:                                      /* (0.7) AUTO, 44.1, 48 (stops at the ends); OCT+ steps round */
        if (s > 0 && usb_rate < 2u)
            usb_rate++;
        else if (s < 0 && usb_rate > 0u)
            usb_rate--;
        else if (!s)
            usb_rate = (uint8_t)((usb_rate + 1u) % 3u);
        break;
    case MI_ADV:                                       /* (1.0) right ON, left OFF; OCT+ toggles */
        step_adv_off = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !step_adv_off);
        break;
    case MI_CLKOUT:                                    /* (0.7) right ON, left OFF; OCT+ toggles */
        clk_out = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !clk_out);
        break;
    case MI_CPU1:                                      /* (0.7) right ON, left OFF; OCT+ toggles: live (the next block) */
        cpu1_off = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !cpu1_off);
        cpu1_units = cpu1_off ? 0 : -1;
        if (!cpu1_off && !cpu1_on())                   /* (core 1 starts at power-on only) */
            ui_message("AT THE NEXT POWER-ON");
        break;
#if CLIPPER_SYNTH
    case MI_MPE:                                       /* OFF, then the bend range; OCT+ steps round */
        if (s > 0 && mpe_mode + 1u < MPE_MODES)
            mpe_mode++;
        else if (s < 0 && mpe_mode > 0u)
            mpe_mode--;
        else if (!s)
            mpe_mode = (uint8_t)((mpe_mode + 1u) % MPE_MODES);
        mpe_reset();
        break;
#endif
    case MI_NOTES:
        lights_notes = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !lights_notes);
        break;
    case MI_LIGHTS:
    case MI_KEYS: {                                    /* brighter / dimmer (stops at the ends); OCT+ steps round */
        uint8_t *v = i == MI_LIGHTS ? &lights_lvl : &lights_keys;
        uint32_t n = i == MI_LIGHTS ? LIGHTS_N : KEYS_N;
        if (s > 0 && *v + 1u < n)
            (*v)++;
        else if (s < 0 && *v > 0u)
            (*v)--;
        else if (!s)
            *v = (uint8_t)((*v + 1u) % n);
        if (i == MI_KEYS && lights_keys && !lights_lvl)
            lights_lvl = LIGHTS_LOW;                   /* keys lit need a level: the lowest */
        break;
    }
    case MI_DIAG_RESET:
        if (!s) {
            fm1_irq_off();
            diag_peak = diag_late = diag_shed = 0;
            fm1_irq_on();
            ui.force = 1;
        }
        break;
    case MI_PANEL:                                     /* actions: OCT+ only */
        if (!s) {
            panel_setup();
            ui.force = 1;
        }
        break;
    case MI_ABOUT:
        if (!s) {
            ui.menu = 2;
            ui.force = 1;
        }
        break;
    default:
        break;
    }
}

/* menu: SELECT the section, KNOB 1..3 its settings, PRESETS the cursor, OCT+ ok, OCT- close (ABOUT -> the section) */
UI_SMALL static void menu_input(uint32_t pressed)
{
    int32_t s;
    uint32_t k, ok = (pressed >> panel.btn[B_OCTUP]) & 1u, back = (pressed >> panel.btn[B_OCTDN]) & 1u;
    uint32_t sel = ui.menu_sel % MI_COUNT, sec = mi_sec(sel), n = MS_FIRST[sec + 1u] - MS_FIRST[sec];
    if (back) {
        if (ui.menu == 2)
            ui.menu = 1, ui.force = 1;
        else
            menu_close();
        return;
    }
    if (ui.menu != 1) {
        enc_drop();
        return;
    }
    if ((s = panel_enc(EN_SELECT)) != 0) {             /* the section before / after (stops at the ends) */
        int32_t to = clamp((int32_t)sec + (s > 0 ? 1 : -1), 0, MS_COUNT - 1);
        if ((uint32_t)to != sec) {
            ui.menu_sel = MS_FIRST[to];
            ui.force = 1;
        }
        enc_drop();
        return;
    }
    if ((s = panel_enc(EN_PRESET)) != 0)               /* the cursor, round the section's rows */
        ui.menu_sel = (uint8_t)(MS_FIRST[sec] + (sel - MS_FIRST[sec] + (s > 0 ? 1u : n - 1u)) % n);
    for (k = 0; k < 4u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0 && k < n) {
            ui.menu_sel = (uint8_t)(MS_FIRST[sec] + k);   /* (the cursor follows the knob turned) */
            mi_set(MS_FIRST[sec] + k, s);
        }
    if (ok)
        mi_set(ui.menu_sel % MI_COUNT, 0);
    enc_drop();                                        /* swallow the rest while the menu is up */
}
