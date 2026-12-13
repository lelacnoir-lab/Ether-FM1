/* SPDX-License-Identifier: GPL-3.0-only */
/* ÉTHER's square LCD. Control positions and reading order follow the web panel. */
typedef struct {
    const char *label;
    char value[20];
    int32_t fill;
} ether_control_t;

static const uint16_t ether_knob_colour[4] = {
    RGB(255, 92, 178), RGB(255, 158, 214), RGB(185, 176, 255), RGB(119, 233, 241),
};
#define ETHER_TEXT RGB(255, 253, 255)
#define ETHER_MUTED RGB(221, 208, 221)
#define ETHER_LINE RGB(87, 67, 87)

static void ether_strip_text(int32_t x, int32_t y, int32_t width, const char *text, uint16_t colour)
{
    char clipped[30];
    str_cpy(clipped, text, sizeof clipped);
    while (clipped[0] && text_w(&FONT_S, clipped) > width)
        clipped[str_len(clipped) - 1u] = 0;
    cv_text(x, y, &FONT_S, clipped, colour);
}

static void ether_get_control(const page_t *pg, uint32_t k, ether_control_t *out)
{
    int16_t *value = 0;
    const param_desc_t *desc;
    const char *unit;
    char formatted[12];
    out->label = "";
    out->value[0] = 0;
    out->fill = -1;
    if (!ui.home && pg->graph == GR_BROWSE) {
        uint32_t total, pos;
        if (k == 0) {
            pos = preset_pos(&total);
            out->label = "PRESET";
            fmt_int(out->value, (int32_t)pos + 1);
        } else if (k == 1) {
            out->label = "BANK";
            str_cpy(out->value, br_eng == NENGINES ? "USER" : "FACTORY", sizeof out->value);
        } else if (k == 3) {
            out->label = "FAVOURITE";
            str_cpy(out->value, fav_has(fav_key()) ? "ON" : "OFF", sizeof out->value);
        }
        return;
    }
    if (!ui.home && pg->graph == GR_USER) {
        static const char *const labels[] = {"SLOT", "LOAD", "ERASE", "SAVE"};
        if (TSEL->eng_req == ENGI_STRINGS && k) {
            if (k == 1) {
                out->label = "POSITION";
                fmt_int(out->value, ether_save_pos + 1);
                out->fill = ether_save_pos * 1000 / 11;
            } else if (k == 2) {
                out->label = "CHARACTER";
                if (ether_save_name[ether_save_pos] == ' ')
                    str_cpy(out->value, "SPACE", sizeof out->value);
                else {
                    out->value[0] = ether_save_name[ether_save_pos];
                    out->value[1] = 0;
                }
            }
            return;
        }
        out->label = labels[k];
        if (k == 0) {
            up_slot_label(out->value, ui.uslot);
            out->fill = 1000 * (int32_t)ui.uslot / (UP_SLOTS - 1u);
        }
        return;
    }
    if (!ui.home && pg->scope == SC_STEP)
        return;
    desc = ui.home ? home_param(k, &value) : page_desc(pg, k, &value);
    if (!desc || !value || !desc->label || desc->label[0] == '-')
        return;
    out->label = desc->label;
    if (!ui.home && pg->scope == SC_SYN && pg->id[k] == X_ETHER_TONE) {
        str_cpy(out->value, es_tone_names[es_nearest_tone(*value)], sizeof out->value);
        out->fill = RATIO(desc, *value);
        return;
    }
    if (!ui.home && pg->graph == GR_ETHER_EQ && pg->id[k] >= X_EQ_100 && pg->id[k] <= X_EQ_8000) {
        int32_t half_db = *value;
        fmt_int(out->value, half_db / 2);
        if (half_db == -1)
            str_cpy(out->value, "-0", sizeof out->value);
        str_cpy(out->value + str_len(out->value), half_db & 1 ? ".5 DB" : " DB",
                sizeof out->value - str_len(out->value));
        out->fill = RATIO(desc, *value);
        return;
    }
    if (!ui.home && pg->scope == SC_SYN && pg->id[k] == X_SOLO_TIME)
        out->label = trk[1].p[P_SUS] ? "RELEASE" : "DECAY";
    param_format(desc, *value, formatted, &unit);
    str_cpy(out->value, formatted, sizeof out->value);
    str_cpy(out->value + str_len(out->value), unit, sizeof out->value - str_len(out->value));
    if (desc->max > desc->min)
        out->fill = RATIO(desc, *value);
}

static void ether_ribbon(int32_t x, int32_t y, uint32_t width, uint32_t height, int animate)
{
    static uint32_t phase;
    static const uint16_t colours[] = {RGB(92, 23, 74), RGB(164, 40, 120), RGB(239, 72, 154)};
    uint32_t ribbon, i;
    if (animate && ui.frame % 3u == 0)
        phase += 1u << 25;
    for (ribbon = 0; ribbon < 3; ribbon++) {
        int32_t previous = y;
        for (i = 0; i < width; i++) {
            uint32_t angle = phase + i * (3102000000u / width) + ribbon * 0x12600000u;
            int32_t next = y + osc_sine(angle) * (int32_t)(height * (2u + ribbon)) / 32768;
            if (i)
                cv_line(x + (int32_t)i - 1, previous, x + (int32_t)i, next, colours[ribbon]);
            previous = next;
        }
    }
}

static void ether_draw(void)
{
    static uint32_t previous[3];
    const page_t *pg = cur_page();
    static const char *const family[] = {"HOME","ENV","LFO","FX","SEL","EDIT","GLO","SAVE","ARP","SEQ","TRACK"};
    ether_control_t controls[4];
    char title[24], heading[24] = "ETHER / ", counter[16];
    uint32_t k, h, index = 1, total = 1;
    uint16_t bg = RGB(6, 4, 9), card = RGB(19, 13, 23);
    uint32_t factory_split = 0;
    static uint8_t visualizer_drawn;
    if (!ui.home && pg->graph == GR_ETHER_DELAY)
        bg = RGB(8, 20, 25);
    if (!ui.home && pg->fam == FAM_ENV && pg->graph == GR_ETHER_SOLO)
        bg = RGB(24, 11, 20);
    if ((ui.home || pg->graph == GR_BROWSE) && user_of(TSEL) >= UP_SLOTS) {
        uint32_t slot = base_pos(&k);
        factory_split = slot < NBANK && BANK[slot].split;
    }
    if (!ui.home && pg->graph == GR_ETHER_FX_SEND) {
        uint32_t amount = (uint32_t)ether_fx_send;
        uint32_t fill = amount * 145u / 100u;
        static uint32_t last = 101u;
        uint32_t update = ui.force || amount != last;
        if (ui.force)
            lcd_fill(0, 0, 240, 240, bg);
        if (update) {
            char value[8];
            last = amount;
            fmt_int(value, (int32_t)amount);
            cv_begin(240, 57, bg);
            cv_text(12, 12, &FONT_L, "GLOBAL FX SEND", ETHER_TEXT);
            cv_text(187, 14, &FONT_S, value, ETHER_TEXT);
            cv_text(12, 38, &FONT_S, "K1 AMOUNT", ETHER_MUTED);
            cv_blit(0, 0);
        }
        if (update) {
            uint32_t strip;
            for (strip = 0; strip < 3u; strip++) {
                cv_begin(240, 52, bg);
                cv_rect(114, 0, 12, 52, ETHER_LINE);
                {
                    uint32_t bottom = (3u - strip) * 52u;
                    uint32_t height = fill > bottom - 52u ? fill - (bottom - 52u) : 0;
                    if (height > 52u) height = 52u;
                    if (height) cv_rect(114, 52u - height, 12, height, ether_knob_colour[0]);
                }
                cv_blit(0, 60u + strip * 52u);
            }
        }
        return;
    }
    if (ether_visualizer_on && TSEL->eng_req == ENGI_STRINGS) {
        if (!visualizer_drawn) {
            lcd_fill(0, 0, 240, 240, bg);
            visualizer_drawn = 1;
        }
        if (ui.force || ui.frame % 3u == 0) {
            cv_begin(240, 80, bg);
            ether_ribbon(8, 40, 224, 8, 1);
            cv_blit(0, 80);
        }
        return;
    }
    if (visualizer_drawn) {
        visualizer_drawn = 0;
        ui.force = 1;
    }
    const char *hint = !ui.home && pg->graph == GR_ETHER_EQ
        ? (ether_eq_enabled ? "EQ ON     OCT+ TOGGLE" : "EQ OFF    OCT+ TOGGLE")
        : ui.msg_t ? ui.msg : "";
    int motion = !ui.home && pg->fam == FAM_SEQ && TSEL->p[P_AMODE] == AM_ETHER_MOTION;
    int grid = !ui.home && pg->graph == GR_ETHER_MOTION_EDIT;
    int selector = !ui.home && pg->graph == GR_ETHER_MODE;
    int arp = !ui.home && pg->fam == FAM_ARP;
    int zoom = settings.zoom && ui.hot_t && !grid && !selector && !ui.msg_t;
    int32_t card_height = grid ? 24 : 28;
    cv_oy = 0;
    if (motion)
        bg = RGB(4, 9, 10), card = RGB(13, 22, 24);
    else if (arp && TSEL->p[P_AMODE])
        bg = RGB(5, 6, 13), card = RGB(15, 17, 28);
    else if (arp)
        bg = RGB(9, 4, 10), card = RGB(23, 13, 26);
    if (ui.home || pg->graph == GR_BROWSE) {
        const engine_t *e = ENGINES[TSEL->eng_req];
        if (!ui.home && br_eng == NENGINES && !up_count())
            str_cpy(title, "EMPTY BANK", sizeof title);
        else if (user_of(TSEL) < UP_SLOTS)
            up_name(user_of(TSEL), title);
        else if (e->npresets)
            str_cpy(title, e->presets[TSEL->preset % e->npresets].name, sizeof title);
        else
            str_cpy(title, "ETHER", sizeof title);
        if (ui.home || br_eng != NENGINES || up_count()) {
            uint32_t slot = user_of(TSEL), number;
            char named[24];
            uint32_t ignored;
            int user = slot < UP_SLOTS;
            number = user ? slot + 1u : base_pos(&ignored) + 1u;
            if (user || number <= NBANK) {
                named[0] = user ? 'U' : 'F';
                named[1] = (char)('0' + (number / 100u) % 10u);
                named[2] = (char)('0' + (number / 10u) % 10u);
                named[3] = (char)('0' + number % 10u);
                named[4] = ' ';
                str_cpy(named + 5, title, sizeof named - 5);
                str_cpy(title, named, sizeof title);
            }
        }
        if (!hint[0] && ui.home)
            hint = TSEL->p[P_CHORD]
                ? (TSEL->p[P_AHOLD] ? "CHORD / HOLD ON" : "CHORD / HOLD OFF")
                : (TSEL->p[P_AHOLD] ? "NOTE / HOLD ON" : "NOTE / HOLD OFF");
    } else {
        uint32_t i;
        index = total = 0;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].fam == pg->fam && !page_hidden(i)) {
                total++;
                if (i == ui.page)
                    index = total;
            }
        str_cpy(title, pg->title, sizeof title);
        if (pg->graph == GR_USER && TSEL->eng_req == ENGI_STRINGS) {
            str_cpy(title, ether_save_name, sizeof title);
            if (!hint[0])
                hint = "OCT+ TO SAVE";
        }
    }
    str_cpy(heading + 8, ui.home ? "HOME" : family[pg->fam], sizeof heading - 8);
    fmt_int(counter, (int32_t)index);
    str_cpy(counter + str_len(counter), "/", 2);
    fmt_int(counter + str_len(counter), (int32_t)total);
    h = str_hash((uint32_t)bg + factory_split, title);
    h = str_hash(str_hash(h, heading), counter);
    if (ui.force || h != previous[0] || (ui.home && ui.frame % 3u == 0 && TSEL->peak > 64)) {
        previous[0] = h;
        cv_begin(240, 57, bg);
        cv_text(9, 8, &FONT_S, heading, ether_knob_colour[0]);
        cv_text(231 - text_w(&FONT_S, counter), 8, &FONT_S, counter, ETHER_MUTED);
        cv_rect(9, 27, 222, 1, ETHER_LINE);
        if (ui.home && text_w(&FONT_L, title) <= 142)
            cv_text(9, 26, &FONT_L, title, ETHER_TEXT);
        else
            ether_strip_text(9, 34, ui.home ? 146 : 222, title, ETHER_TEXT);
        if (factory_split)
            cv_text(155, 43, &FONT_S, "SPLIT PRESET", ether_knob_colour[0]);
        else if (ui.home)
            ether_ribbon(160, 42, 66, 2, TSEL->peak > 64);
        cv_blit(0, 0);
    }
    h = bg;
    for (k = 0; k < 4; k++) {
        ether_get_control(pg, k, &controls[k]);
        h = str_hash(str_hash(h * 31u + controls[k].fill, controls[k].label), controls[k].value);
    }
    h += (uint32_t)card_height * 173u;
    if (ui.force || h != previous[1]) {
        previous[1] = h;
        cv_begin(240, 116, bg);
        for (k = 0; k < 4; k++) {
            const ether_control_t *d = &controls[k];
            int32_t y = card_height * (int32_t)k;
            int32_t text_wide = text_w(&FONT_S, d->value);
            char knob[] = {'K', (char)('1' + k), 0};
            if (!d->label[0])
                continue;
            cv_rect(9, y, 222, card_height - 2, card);
            cv_text(15, y + 2, &FONT_S, knob, ether_knob_colour[k]);
            ether_strip_text(40, y + 2, 185 - text_wide, d->label, ETHER_TEXT);
            cv_text(225 - text_wide, y + 2, &FONT_S, d->value, ETHER_TEXT);
            if (d->fill >= 0) {
                int32_t length = d->fill * 203 / 1000;
                cv_rect(16, y + card_height - 8, 204, 3, ETHER_LINE);
                if (length)
                    cv_rect(16, y + card_height - 8, length, 3, ether_knob_colour[k]);
                cv_rect(15 + length, y + card_height - 9, 4, 5, ether_knob_colour[k]);
            }
        }
        cv_blit(0, 57);
    }
    h = str_hash((uint32_t)bg, hint) + (uint32_t)selector * 19u;
    if (zoom)
        h = str_hash(str_hash(h + 223u, controls[ui.hot_col & 3u].label), controls[ui.hot_col & 3u].value);
    if (grid) {
        h += (uint32_t)xv[X_ETHER_STEP];
        for (k = 0; k < motion_steps(); k++)
            h = h * 31u + motion_mask(k);
    }
    if (ui.force || h != previous[2]) {
        previous[2] = h;
        cv_begin(240, 67, bg);
        if (grid) {
            uint32_t i, row, count = motion_steps();
            for (i = 0; i < count; i++) {
                int32_t x = 9 + (int32_t)(222u * i / count);
                int32_t w = (int32_t)(222u * (i + 1u) / count) - x + 8;
                uint32_t mask = motion_mask(i);
                for (row = 0; row < 4; row++)
                    cv_rect(x, 7 + (int32_t)(3u - row) * 10, w, 8,
                            mask & (1u << row) ? ether_knob_colour[row] : card);
                if (i + 1u == (uint32_t)xv[X_ETHER_STEP])
                    cv_rect(x, 49, w, 3, ETHER_TEXT);
            }
        } else if (selector) {
            for (k = 0; k < 4; k++)
                cv_rect(43, 32 - 6 * k, 154, 4, ether_knob_colour[TSEL->p[P_CHORD] ? 2 : 0]);
            ether_strip_text(9, 46, 222, TSEL->p[P_CHORD] ? "SEL FOR HARMONY" : "K1 FOR CHORD", ETHER_MUTED);
        } else if (zoom) {
            const ether_control_t *d = &controls[ui.hot_col & 3u];
            ether_strip_text(9, 3, 222, d->label, ETHER_MUTED);
            if (text_w(&FONT_L, d->value) <= 222)
                cv_text(9, 25, &FONT_L, d->value, ETHER_TEXT);
            else
                ether_strip_text(9, 27, 222, d->value, ETHER_TEXT);
        } else if (hint[0]) {
            ether_strip_text(9, 3, 222, hint, ETHER_MUTED);
        }
        cv_blit(0, 173);
    }
}
