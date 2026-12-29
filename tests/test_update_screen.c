/* Music Box v3.1.0 - the update screen (firmware/loader/ldr_screen.c) on a model of the panel: what is shown in each state,
 * when it changes, and that nothing is sent when nothing does. build.sh runs it; with a folder as argument it writes the
 * screens there. cc -I base/bsp/loader -I firmware/loader tests/test_update_screen.c */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint16_t frame[240][240];
static uint32_t win[4], wx, wy, sent, bad;
static uint8_t cmd;
static void fm1_lcd_hw_init(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_lcd_wait(void) {}
static void fm1_lcd_deselect(void) {}
static void fm1_lcd_send_cmd(uint8_t c)
{
    cmd = c, sent++;
    if (c == 0x2C)
        wx = win[0], wy = win[2];
}
static void fm1_lcd_send_data(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    sent += n;
    if (cmd == 0x2A || cmd == 0x2B) {
        uint32_t *w = win + (cmd == 0x2B ? 2 : 0);
        w[0] = (uint32_t)b[0] << 8 | b[1], w[1] = (uint32_t)b[2] << 8 | b[3];
        bad += w[1] < w[0] || w[1] > 239u;
    } else if (cmd == 0x2C)
        for (uint32_t i = 0; i + 1 < n; i += 2) {
            if (wx < 240 && wy < 240)
                frame[wy][wx] = (uint16_t)(b[i] << 8 | b[i + 1]);
            else
                bad++;
            if (++wx > win[1])
                wx = win[0], wy++;
        }
}
#define LDR_SCREEN_TEST 1
#include "../base/bsp/loader/ldr_screen.c"
static int fails;
#define OK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t brass(void) { uint32_t n = 0; for (uint32_t x = 0; x < SCR_BAR_W; x++) n += frame[CYL_Y + 21][SCR_BAR_X + x] == scr_mix(SCR_BG, BRASS, 16); return n; }
static uint32_t count(uint32_t y, uint32_t h, uint16_t c) { uint32_t n = 0; for (uint32_t j = y; j < y + h; j++) for (uint32_t x = 0; x < 240; x++) n += frame[j][x] == c; return n; }
static uint32_t ink(uint32_t y, uint32_t h) { return 240u * h - count(y, h, SCR_BG); }
static void ticks(uint32_t n) { while (n--) ldr_screen_tick(); }
static void shot(const char *dir, int n)
{
    char p[300];
    FILE *f;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/update%d.ppm", dir, n);
    if (!(f = fopen(p, "wb"))) return;
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 57600; i++) { uint32_t c = frame[i / 240][i % 240]; fputc((int)((c >> 11) * 255 / 31), f); fputc((int)((c >> 5 & 63) * 255 / 63), f); fputc((int)((c & 31) * 255 / 31), f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    static uint16_t was[240][240];
    const char *dir = argc > 1 ? argv[1] : 0;
    uint32_t s, d, most = 0, b = 0, total = 602112;
    ldr_screen_tick(); ldr_screen_progress(1, 2); ldr_screen_done();
    OK(!sent, "nothing before the panel is set up");
    scr_state = 0;
    ldr_screen_init();
    OK(ink(26, 32) > 1000 && ink(HEAD_Y, 20) > 150 && ink(191, 20) > 150 && ink(210, 20) > 150, "the name and three lines");
    OK(!brass(), "a bare cylinder");
    ticks(200 * 60);
    OK(count(COMB_Y, COMB_H, ENAMEL) == 5u * (COMB_H - 7u), "one tooth sounding while it waits, not %u px", count(COMB_Y, COMB_H, ENAMEL));
    OK(scr_state == 0, "waiting is not a lost cable");
    shot(dir, 0);
    ldr_screen_progress(0, 1);
    OK(!count(COMB_Y, COMB_H, ENAMEL), "the note stops when the install starts");
    for (d = 0; d <= total * 61 / 100; d += 4096) {
        s = sent; ldr_screen_progress(d, total); ldr_screen_heard();
        if (sent - s > most) most = sent - s;
        OK(brass() >= b, "the brass only grows"); b = brass();
    }
    OK(b > 90 && b < 120, "61 %%: %u of 192 columns less their pins", b);
    OK(most < 2600, "%u bytes at most a step", most);
    shot(dir, 1);
    s = sent; ldr_screen_progress(total / 2, total); ldr_screen_progress(total / 100, total); ldr_screen_heard(); ticks(3999);
    OK(sent == s, "nothing drawn when nothing changes, nor when a resumed install starts lower");
    memcpy(was, frame, sizeof was);
    ticks(1);
    OK(scr_state == 1 && count(HEAD_Y, 20, ENAMEL) > 60, "2 s of silence: the cable");
    OK(!memcmp(was, frame, sizeof(uint16_t) * 240 * HEAD_Y), "the picture stays");
    shot(dir, 2);
    s = sent; ticks(20000); OK(sent == s, "said once");
    ldr_screen_heard();
    OK(!memcmp(was, frame, sizeof was), "and back exactly as it was");
    for (; d < total; d += 4096) ldr_screen_progress(d, total);
    ldr_screen_done();
    OK(scr_pc == 100 && scr_shown == SCR_BAR_W && count(HEAD_Y, 20, ENAMEL) > 60 && !ink(210, 20), "done: all pinned, no warning");
    shot(dir, 3);
    s = sent; ticks(20000); OK(sent == s && scr_state == 2, "nothing after the end");
    OK(!bad, "%u pixels or windows off the panel", bad);
    printf(fails ? "update screen: %d FAILED\n" : "ok: update screen\n", fails);
    return fails != 0;
}
