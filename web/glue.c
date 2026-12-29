/* Music Box v3.1.1 - the core in a browser (and in the tests): the FM-1's panel, screen and storage, simulated */
#include "../firmware/core/mb.h"
#include <string.h>
#define X __attribute__((used, visibility("default")))

static uint32_t now, btn, keys, frames;
static int32_t enc[MBE_N];
static float L[1024], R[1024];
X mb_song_t w_user[MB_NUSER];            /* the user tunes; the page keeps this block in the browser */
static uint32_t writes, par_writes;
static uint8_t in[MB_WIRE + 16], sx[8192], md[3072];
static uint32_t sx_n, md_n;

uint32_t mbp_ms(void) { return now; }
uint32_t mbp_lock(void) { return 0; }
void mbp_unlock(uint32_t f) { (void)f; }
int mbp_load(int i, mb_song_t *s) { if (!w_user[i].len) return -1; *s = w_user[i]; return 0; }
int mbp_save(int i, const mb_song_t *s) { w_user[i] = *s; writes++; return 0; }
int mbp_erase(int i) { memset(&w_user[i], 0, sizeof w_user[i]); writes++; return 0; }
void mbp_save_params(void) { par_writes++; }
void mbp_midi(uint8_t a, uint8_t b, uint8_t c) { if (md_n + 3 <= sizeof md) { md[md_n++] = a; md[md_n++] = b; md[md_n++] = c; } }
void mbp_sysex(const uint8_t *p, uint32_t n)
{
    if (sx_n + n + 2 > sizeof sx) return;
    sx[sx_n++] = 0xF0; memcpy(sx + sx_n, p, n); sx_n += n; sx[sx_n++] = 0xF7;
}
void mbp_ble(int on) { (void)on; }
void mbp_speaker(int w) { (void)w; mb_say("Speaker:", "on the FM-1 only"); }
const char *mbp_link(int r) { return r == 0 ? "In the browser" : r == 1 ? "On the FM-1 only" : "On the FM-1 only"; }

X void w_init(void) { memset(mb.par, 255, sizeof mb.par); mb_init(); }
X uint8_t *w_in(void) { return in; }
X float *w_l(void) { return L; }
X float *w_r(void) { return R; }
X uint16_t *w_fb(void) { return mb_fb; }
X uint8_t *w_users(void) { return (uint8_t *)w_user; }
X void w_users_look(void) { mb_songs_look(); }
X uint32_t w_users_size(void) { return sizeof w_user; }
X uint8_t *w_params(void) { return mb.par; }
X uint32_t w_writes(void) { return writes; }
X uint32_t w_par_writes(void) { return par_writes; }
X void w_render(uint32_t n) { mb_render(L, R, n); frames += n; }
X void w_btn(uint32_t m) { btn = m; }
X void w_keys(uint32_t m) { keys = m; }
X void w_enc(int e, int d) { enc[e] += d; }
X void w_input(uint32_t ms) { now = ms; mb_ui_input(btn, keys, enc); memset(enc, 0, sizeof enc); }
X void w_rewind(void) { mb.step = 0; mb.phase = 0; }
X void w_new(void) { mb_song_new(); }
X void w_open(void) { mb_ui_open(); }
X void w_draw(void) { mb_ui_draw(); }
X void w_sysex(uint32_t n) { mb_sysex(in, n); }
X void w_midi(uint32_t a, uint32_t b, uint32_t c) { mb_midi_in((uint8_t)a, (uint8_t)b, (uint8_t)c); }
X uint8_t *w_sx(void) { return sx; }
X uint32_t w_sx_n(void) { uint32_t n = sx_n; sx_n = 0; return n; }
X uint8_t *w_md(void) { return md; }
X uint32_t w_md_n(void) { uint32_t n = md_n; md_n = 0; return n; }
X uint8_t *w_pack(int slot)              /* a tune as its SysEx: length (2 bytes) first */
{
    static uint8_t b[MB_WIRE + 2];
    static mb_song_t t;
    uint32_t n;
    if (slot < 0) t = mb.song;
    else if (slot < MB_NUSER && w_user[slot].len) t = w_user[slot];
    else { b[0] = b[1] = 0; return b; }
    if (!mb_song_ok(&t)) { b[0] = b[1] = 0; return b; }
    n = mb_song_pack(&t, 0x7F, b + 2);
    b[0] = (uint8_t)n; b[1] = (uint8_t)(n >> 8);
    return b;
}
X int32_t *w_state(void)
{
    static int32_t s[16 + MB_TEETH];
    int i;
    s[0] = mb.step; s[1] = (int32_t)(mb.phase >> 1); s[2] = mb.playing; s[3] = mb.slot; s[4] = mb.dirty; s[5] = mb.page;
    s[6] = (int32_t)mb.rev; s[7] = (int32_t)mb.buttons_lit; s[8] = (int32_t)mb.keys_lit; s[9] = mb.rec; s[10] = mb.cursor;
    s[11] = mb.sel_a; s[12] = mb.sel_b; s[13] = mb.song.bpm; s[14] = mb.tooth; s[15] = (int32_t)frames;
    for (i = 0; i < MB_TEETH; i++) s[16 + i] = (int32_t)mb.plucks[i];
    return s;
}
