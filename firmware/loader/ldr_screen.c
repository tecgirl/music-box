/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* Music Box v3.1.0 - the update loader's screen: the cylinder is pinned as the firmware is written. It takes the place of
 * felucca-bsp's loader/ldr_screen.c (build.sh puts it there) and keeps that file's calls, states, timing and panel setup;
 * nothing here touches the flash or the USB. "Getting ready", with a note running along the comb, until the host starts;
 * then the percentage, the brass and its pins growing with it. A host silent for 2 s mid-install: "Cable unplugged", what is
 * done kept on show, and back again at its next frame. At the end "Ready to play". Drawn only when something changes.
 * Part of loader.c's single unit; every buffer is in RAM (the SPI DMA reads RAM only). */
#ifndef LDR_SCREEN_TEST
#include "../boards/fm1/fm1_lcd_hw.h"
#endif
#include "../boards/fm1/fm1_lcd_init.h"
#include "ldr_art.h"
#define C565(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define SCR_BG C565(24, 24, 24)
#define PAPER C565(240, 240, 232)
#define ASH C565(168, 168, 168)
#define BRASS C565(236, 184, 84)
#define ENAMEL C565(72, 214, 200)
#define SCR_BAR_X 24u                               /* the cylinder: 27 teeth wide */
#define SCR_BAR_W 192u
#define CYL_Y 76u
#define CYL_H 56u
#define COMB_Y 136u
#define COMB_H 24u
#define HEAD_Y 168u
#define LINE_H 20u
#define SCR_ROWS 21u
#define SCR_LOST_POLLS 4000u
#define SCR_SWEEP_POLLS 200u
static uint16_t scr_strip[240u * SCR_ROWS];
static uint8_t scr_small[14];
static uint32_t scr_shown, scr_pc, scr_quiet, scr_wait, scr_sweep;
static uint8_t scr_on, scr_armed, scr_state;

static void scr_cmd(uint8_t c)
{
    fm1_lcd_send_cmd(c);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}

static void scr_data(const void *p, uint32_t n)     /* n > 0 */
{
    fm1_lcd_send_data(p, n);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}

static void scr_window(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    scr_small[0] = (uint8_t)(x0 >> 8); scr_small[1] = (uint8_t)x0;
    scr_small[2] = (uint8_t)(x1 >> 8); scr_small[3] = (uint8_t)x1;
    scr_cmd(0x2A);
    scr_data(scr_small, 4);
    scr_small[4] = (uint8_t)(y0 >> 8); scr_small[5] = (uint8_t)y0;
    scr_small[6] = (uint8_t)(y1 >> 8); scr_small[7] = (uint8_t)y1;
    scr_cmd(0x2B);
    scr_data(scr_small + 4, 4);
    scr_cmd(0x2C);
}

static uint16_t scr_swap(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }


static uint16_t scr_mix(uint16_t a, uint16_t b, uint32_t k)      /* k of 16 */
{
    uint32_t r = ((a >> 11) * (16u - k) + (b >> 11) * k) >> 4, g = ((a >> 5 & 63u) * (16u - k) + (b >> 5 & 63u) * k) >> 4,
             l = ((a & 31u) * (16u - k) + (b & 31u) * k) >> 4;
    return (uint16_t)(r << 11 | g << 5 | l);
}

/* the picture: brass where the cylinder is pinned already, bare metal ahead of it, the comb under it */
static uint16_t scr_pixel(uint32_t x, uint32_t y)
{
    uint32_t in = x - SCR_BAR_X, t = in * 27u / SCR_BAR_W, lit = in < scr_shown;
    if (in >= SCR_BAR_W)
        return SCR_BG;
    if (y - CYL_Y < CYL_H) {
        static const uint8_t SHADE[14] = {4, 7, 10, 12, 14, 16, 16, 15, 13, 11, 9, 7, 5, 3};
        uint32_t r = y - CYL_Y, row = r / 7u, sh = SHADE[r / 4u], left = in - (t * SCR_BAR_W + 26u) / 27u;
        uint32_t h = (t * 73u + row * 151u + t * row * 29u) & 255u;
        if (lit && h < 74u && left >= 2u && left < 5u && r % 7u >= 2u && r % 7u < 5u)
            return scr_mix(SCR_BG, C565(255, 250, 235), sh < 8u ? 10u : 16u);      /* a pin */
        return scr_mix(SCR_BG, lit ? BRASS : C565(110, 104, 92), lit ? sh : sh * 5u / 8u);
    }
    if (y - COMB_Y < COMB_H) {
        uint32_t left = in - (t * SCR_BAR_W + 26u) / 27u, r = y - COMB_Y;
        if (r >= COMB_H - 7u)
            return C565(110, 120, 132);
        if (left < 1u || left > 5u)
            return SCR_BG;
        return scr_sweep == t + 1u ? ENAMEL : lit ? C565(190, 200, 208) : C565(84, 90, 98);
    }
    return SCR_BG;
}

static void scr_paint(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint32_t i, j, rows = 240u * SCR_ROWS / w;
    scr_window(x, y, x + w - 1u, y + h - 1u);
    for (j = 0; j < h; j += rows) {
        uint32_t n = h - j < rows ? h - j : rows;
        for (i = 0; i < w * n; i++)
            scr_strip[i] = scr_swap(scr_pixel(x + i % w, y + j + i / w));
        scr_data(scr_strip, w * n * 2u);
    }
}

/* text in the strip x0 .. x0 + w of a line, from x: the rest of the strip cleared, so nothing of the last is left */
static void scr_text(uint32_t x0, uint32_t w, uint32_t y, uint32_t big, uint32_t x, const char *s, uint16_t c)
{
    const art_t *f = big ? ART_M : ART_S;
    const uint8_t *px = big ? ART_M_PX : ART_S_PX;
    uint32_t i, j, k, nf = big ? ART_M_N : ART_S_N;
    for (i = 0; i < w * LINE_H; i++)
        scr_strip[i] = scr_swap(SCR_BG);
    for (; *s; s++) {
        const art_t *g = f;
        const uint8_t *q;
        for (i = 0; i < nf && f[i].c != *s; i++)
            ;
        if (i == nf)
            continue;
        g = &f[i];
        q = px + g->at;
        for (k = j = 0; j < g->h; j++)
            for (i = 0; i < g->w; i++, k++) {
                uint32_t a = k & 1u ? q[k >> 1] & 15u : q[k >> 1] >> 4, X = x + (uint32_t)g->x + i - x0, Y = (uint32_t)g->y + j;
                if (a && X < w && Y < LINE_H)
                    scr_strip[Y * w + X] = scr_swap(scr_mix(SCR_BG, c, a + (a >> 3)));
            }
        x += g->adv;
    }
    scr_window(x0, y, x0 + w - 1u, y + LINE_H - 1u);
    scr_data(scr_strip, w * LINE_H * 2u);
}
static void scr_line(uint32_t y, uint32_t big, const char *s, uint16_t c)     /* a whole line, centred */
{
    uint32_t n = 0;
    while (s[n])
        n++;
    scr_text(0, 240, y, big, (240u - n * (big ? 8u : 7u)) / 2u, s, c);
}

static void scr_logo(uint32_t y)
{
    uint32_t j, i, k = 0;
    for (j = 0; j < LOGO_H; j++) {
        for (i = 0; i < LOGO_W; i++, k++) {
            uint32_t a = k & 1u ? LOGO[k >> 1] & 15u : LOGO[k >> 1] >> 4;
            scr_strip[i] = scr_swap(scr_mix(SCR_BG, BRASS, a + (a >> 3)));
        }
        scr_window((240u - LOGO_W) / 2u, y + j, (240u - LOGO_W) / 2u + LOGO_W - 1u, y + j);
        scr_data(scr_strip, LOGO_W * 2u);
    }
}

/* the words, large (M_) and small (S_): tools/gen_update_art.py reads these lines for the letters it has to bring */
#define M_WAIT "Getting ready"
#define M_GO "Installing"
#define M_LOST "Cable unplugged"
#define M_DONE "Ready to play"
#define S_GO "Keep it plugged in"
#define S_LOST "Plug it back in to carry on"
#define S_DONE "Starting Music Box"
#define S_WARN "Do not switch it off"

#define PC_X 148u                                   /* "Installing" and up to four more: the words stand still */
static void scr_percent(void)
{
    char t[5];
    uint32_t n = 0;
    if (scr_pc >= 100u)
        t[n++] = '1';
    if (scr_pc >= 10u)
        t[n++] = (char)('0' + scr_pc / 10u % 10u);
    t[n++] = (char)('0' + scr_pc % 10u);
    t[n++] = '%';
    t[n] = 0;
    scr_text(PC_X, 32, HEAD_Y, 1, PC_X, t, PAPER);
}
static void scr_lines(void)
{
    if (scr_state)
        scr_line(HEAD_Y, 1, scr_state == 1u ? M_LOST : M_DONE, ENAMEL);
    else if (!scr_armed)
        scr_line(HEAD_Y, 1, M_WAIT, PAPER);
    else {
        scr_text(0, 240, HEAD_Y, 1, PC_X - 88u, M_GO, PAPER);
        scr_percent();
    }
    scr_line(191, 0, scr_state == 1u ? S_LOST : scr_state == 2u ? S_DONE : S_GO, scr_state == 1u ? PAPER : ASH);
    scr_line(210, 0, scr_state == 2u ? "" : S_WARN, ASH);
}
static void scr_sweep_step(void)                    /* waiting: a note runs along the comb */
{
    uint32_t was = scr_sweep;
    scr_sweep = scr_sweep % 27u + 1u;
    if (was) scr_paint(SCR_BAR_X + (was - 1u) * SCR_BAR_W / 27u, COMB_Y, 8, COMB_H - 7u);
    scr_paint(SCR_BAR_X + (scr_sweep - 1u) * SCR_BAR_W / 27u, COMB_Y, 8, COMB_H - 7u);
}

static void ldr_screen_init(void)
{
    uint32_t i, k;
    fm1_lcd_hw_init();                              /* pins, backlight on, SPI1 */
    fm1_delay_ms(20);
    for (i = 0; i < sizeof FM1_LCD_INIT; i += 2u + FM1_LCD_INIT[i + 1u]) {   /* the panel's setup */
        const uint8_t *c = &FM1_LCD_INIT[i];
        if (c[0] == FM1_LCD_INIT_WAIT) {
            fm1_delay_ms(c[2]);
            continue;
        }
        scr_cmd(c[0]);
        for (k = 0; k < c[1]; k++)                  /* to RAM first: the SPI DMA reads RAM only */
            scr_small[k] = c[2u + k];
        if (c[1])
            scr_data(scr_small, c[1]);
    }
    scr_paint(0, 0, 240, 240);
    scr_logo(26);
    scr_lines();
    scr_cmd(0x29);                                  /* DISPON */
    scr_on = 1;
}

/* the pinning and the percentage only grow: a resumed install starts below what is shown and keeps it */
static void ldr_screen_progress(uint32_t done, uint32_t total)
{
    uint32_t px, pc, was = scr_sweep, first = !scr_armed;
    if (!scr_on || !total)
        return;
    scr_armed = 1;
    if (was) {                                      /* the install starts: the running note goes */
        scr_sweep = 0;
        scr_paint(SCR_BAR_X + (was - 1u) * SCR_BAR_W / 27u, COMB_Y, 8, COMB_H - 7u);
    }
    px = done >= total ? SCR_BAR_W : done * SCR_BAR_W / total;     /* < 2^32: total <= 2 MiB */
    pc = done >= total ? 100u : done * 100u / total;
    if (px > scr_shown) {
        uint32_t from = scr_shown;
        scr_shown = px;
        scr_paint(SCR_BAR_X + from, CYL_Y, px - from, COMB_Y + COMB_H - 7u - CYL_Y);
    }
    if (first)
        scr_lines();
    if (pc > scr_pc) {
        scr_pc = pc;
        if (!scr_state)
            scr_percent();
    }
}

static void ldr_screen_heard(void)
{
    scr_quiet = 0;
    if (scr_state == 1u) {
        scr_state = 0;
        scr_lines();
    }
}

static void ldr_screen_tick(void)
{
    if (!scr_on)
        return;
    if (!scr_armed) {
        if (++scr_wait >= SCR_SWEEP_POLLS) {
            scr_wait = 0;
            scr_sweep_step();
        }
        return;
    }
    if (scr_state || ++scr_quiet < SCR_LOST_POLLS)
        return;
    scr_state = 1;
    scr_lines();
}

static void ldr_screen_done(void)
{
    if (!scr_on)
        return;
    ldr_screen_progress(1, 1);
    scr_state = 2;
    scr_lines();
}
