/* SPDX-License-Identifier: GPL-3.0-only */
/* ETHER's approved logo at twice its compact stored resolution. */
#include "ether_boot_logo.inc"

static void ether_splash(void)
{
    const uint16_t bg = RGB(16, 16, 18);
    uint32_t row;
    lcd_fill(0, 0, 240, 240, bg);
    for (row = 0; row < ETHER_BOOT_H; row += 34u) {
        uint32_t lo = row * ETHER_BOOT_W, hi = lo + 34u * ETHER_BOOT_W;
        uint32_t pos = 0, i;
        cv_begin(ETHER_BOOT_W * 2u, 68u, bg);
        for (i = 0; i < sizeof ETHER_BOOT_RLE && pos < hi; i++) {
            uint32_t run = (ETHER_BOOT_RLE[i] >> 4) + 1u;
            uint16_t colour = swap16(ETHER_BOOT_PALETTE[ETHER_BOOT_RLE[i] & 15u]);
            uint32_t p = pos > lo ? pos : lo, end = pos + run < hi ? pos + run : hi;
            for (; p < end; p++) {
                uint32_t x = (p % ETHER_BOOT_W) * 2u;
                uint32_t y = ((p - lo) / ETHER_BOOT_W) * 2u;
                uint32_t k = y * cv_w + x;
                cv_px[k] = cv_px[k + 1] = cv_px[k + cv_w] = cv_px[k + cv_w + 1] = colour;
            }
            pos += run;
        }
        cv_blit(4, 44u + row * 2u);
    }
}

static void ether_boot_progress(uint32_t stage)
{
    const char *label = "LOADING ETHER";
    const uint16_t bg = RGB(16, 16, 18);
    cv_begin(240, 40, bg);
    cv_text((240 - text_w(&FONT_S, label)) / 2, 4, &FONT_S, label, C_WHITE);
    cv_rect(24, 25, 192, 5, RGB(54, 38, 56));
    if (stage)
        cv_rect(24, 25, 48u * stage, 5, RGB(240, 24, 145));
    cv_blit(0, 187);
}
