/* Music Box v3.1.0 - the FM-1 around the core: sound out, MIDI, the panel, the screen, storage, Bluetooth.
 * Part of fm1-base's unity build (device/unity.c). SPDX-License-Identifier: MPL-2.0 */

/* the panel's order is the core's: refuse to build if fm1-base ever changes it */
typedef char tune_fits_check[sizeof(mb_song_t) <= PLAT_STORE_MAX ? 1 : -1];
typedef char panel_order_check[(int)B_FX == (int)MBB_FX && (int)B_SAVE == (int)MBB_SAVE && (int)B_OCTUP == (int)MBB_OCTUP &&
                               (int)EN_SELECT == (int)MBE_SELECT && (int)EN_K4 == (int)MBE_K4 && NKEYS == MB_TEETH ? 1 : -1];

#define SET_MAGIC 0x3230424Du            /* "MB02" */
static struct { uint32_t magic; uint8_t par[MB_NPARAM]; } set;
static uint32_t par_changed;             /* when: 0 nothing to save */
static uint8_t ble_change;               /* 1 off, 2 on: asked for, done by the main loop */

/* ------------------------------------------------------------------ for the core --- */
uint32_t mbp_ms(void) { return plat_ms(); }
uint32_t mbp_lock(void) { return plat_lock(); }
void mbp_unlock(uint32_t f) { plat_unlock(f); }
int mbp_load(int i, mb_song_t *s)
{
    return mb_song_kept(s, plat_store_load(OBJ_SONG0 + (uint32_t)i, s, sizeof *s)) ? 0 : -1;
}
int mbp_save(int i, const mb_song_t *s) { return plat_store_save(OBJ_SONG0 + (uint32_t)i, s, mb_song_bytes(s)); }
int mbp_erase(int i) { return plat_store_save(OBJ_SONG0 + (uint32_t)i, "", 0); }     /* (an empty object is none: device/storage.c) */
void mbp_save_params(void) { par_changed = plat_ms() | 1u; }
void mbp_midi(uint8_t st, uint8_t d1, uint8_t d2)
{
    plat_midi_send((uint32_t)(st >> 4) | (uint32_t)st << 8 | (uint32_t)d1 << 16 | (uint32_t)d2 << 24, TO_USB | TO_BLE);
}
void mbp_sysex(const uint8_t *p, uint32_t n)     /* main loop */
{
    static uint8_t f[660];
    if (n + 2u > sizeof f)
        return;
    f[0] = 0xF0;
    memcpy(f + 1, p, n);
    f[n + 1u] = 0xF7;
    (void)plat_sysex_send(f, n + 2u);
}
void mbp_ble(int on) { ble_change = on ? 2 : 1; }

static int spk;                          /* the speaker chosen in the list */
static char spk_name[20];
void mbp_speaker(int what)
{
#if FM1B_BT_AUDIO
    int st = plat_bta_state();
    if (what == 0) {
        if (!mb.par[P_BLE])
            mb_param(P_BLE, 1);
        plat_bta_on(1);
        plat_bta_scan(1);
        spk = 0;
    } else if (what == 2) {
        if (st == PLAT_BTA_STREAMING || st == PLAT_BTA_LINKED || st == PLAT_BTA_SETUP)
            plat_bta_hangup();
        else if (plat_bta_found(spk, spk_name))
            plat_bta_pick(spk);
        else if (plat_bta_known(0, spk_name)) {
            plat_bta_on(1);
            (void)plat_bta_reconnect(0);
        } else
            mb_say("Press SEL", "to look");
    } else if (spk + what >= 0 && plat_bta_found(spk + what, spk_name))
        spk += what;
#else
    (void)what;
    (void)spk;
    (void)spk_name;
#endif
}
const char *mbp_link(int row)
{
    if (row == 0)
        return plat_usb_alive() ? "Connected: audio and MIDI" : "Not connected";
    if (row == 1)
        return !mb.par[P_BLE] ? "Off" : plat_ble_connected() ? "Connected" : plat_ble_state() == BLE_FAILED ? "Did not start" : "Ready to pair";
#if FM1B_BT_AUDIO
    switch (plat_bta_state()) {
    case PLAT_BTA_SCANNING:
    case PLAT_BTA_FOUND:
        return plat_bta_found(spk, spk_name) ? spk_name : "Looking...";
    case PLAT_BTA_NONE: return "None found";
    case PLAT_BTA_PAGING:
    case PLAT_BTA_LINKED:
    case PLAT_BTA_SETUP: return "Connecting...";
    case PLAT_BTA_STREAMING: return "Playing";
    case PLAT_BTA_REFUSED:
    case PLAT_BTA_FAILED: return "Could not connect";
    default: return plat_bta_known(0, spk_name) ? spk_name : "Press SEL to look";
    }
#else
    return "Not in this build";
#endif
}

/* ------------------------------------------------------------------ the platform's calls --- */
int app_ble_wanted(void) { return mb.par[P_BLE]; }

void app_init(void)
{
    memset(mb.par, 255, sizeof mb.par);  /* (out of range: mb_init puts the defaults) */
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) == (int)sizeof set && set.magic == SET_MAGIC)
        memcpy(mb.par, set.par, MB_NPARAM);
    mb.par[P_ARP] = 0;
    mb_init();
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)      /* audio interrupt */
{
    static float l[APP_BLOCK], r[APP_BLOCK], g;
    float to = (float)master_q12 * (8000000.0f / 4096.0f);
    uint32_t pkt, i;
    int port;
    while (plat_midi_in(&pkt, &port))
        mb_midi_in((uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16 & 0x7Fu), (uint8_t)(pkt >> 24 & 0x7Fu));
    while (n) {
        uint32_t m = n > APP_BLOCK ? APP_BLOCK : n;
        mb_render(l, r, m);
        for (i = 0; i < m; i++) {
            g += (to - g) * 0.004f;      /* MASTER turned without a step */
            *lr++ = (int32_t)(l[i] * g);
            *lr++ = (int32_t)(r[i] * g);
        }
        n -= m;
    }
}
void app_panic(void) { mb_panic(); }
void app_say(const char *a, const char *b) { mb_say(a ? a : "", b ? b : ""); }
int app_sysex(const uint8_t *p, uint32_t n) { return mb_sysex(p, n); }

void app_ui_init(void)
{
    plat_usb_audio_full(1);              /* the recording at full level, whatever MASTER is */
    lcd_fill(0, 0, 240, 240, C_BLACK);
}

static void input(void)
{
    int32_t e[MBE_N];
    uint32_t i, lit;
    for (i = 0; i < MBE_N; i++)
        e[i] = plat_enc((int)i);
    mb_ui_input(plat_buttons(), plat_keys(), e);
    lit = mb.buttons_lit;
    if (lit >> B_PLAY & 1u)              /* PLAY turns green */
        lit = (lit & ~(1u << B_PLAY)) | LED_PLAY_GREEN;
    plat_lights(lit, mb.keys_lit, (1u << NB) - 1u, 0, 2);
}
void app_input_only(void) { input(); }

/* the frame goes to the panel in ten strips, and only those that changed */
#define ROWS 24u
static uint16_t strip[2][240u * ROWS] PLAT_POOL;
static void show(void)
{
    static uint32_t was[240u / ROWS];
    static uint8_t which;
    uint32_t s, i;
    for (s = 0; s < 240u / ROWS; s++) {
        const uint16_t *p = mb_fb + s * 240u * ROWS;
        uint32_t h = 2166136261u;
        for (i = 0; i < 240u * ROWS; i++)
            h = (h ^ p[i]) * 16777619u;
        if (h == was[s])
            continue;
        was[s] = h;
        which ^= 1u;
        lcd_sync();                      /* the strip before may still be on its way */
        for (i = 0; i < 240u * ROWS; i++)
            strip[which][i] = swap16(p[i]);
        lcd_blit(0, s * ROWS, 240, ROWS, strip[which]);
        input();                         /* the keys stay quick while the screen is busy */
    }
}

void app_frame(void)
{
    static uint32_t drawn;
    uint32_t now = plat_ms();
    input();
    if (ble_change) {
        uint8_t c = ble_change;
        ble_change = 0;
        plat_ble_enable(c == 2);
    }
    /* settings a while after the last change, and never while a tune plays: a save silences the sound for a moment */
    if (par_changed && now - par_changed > 3000u && !mb.playing) {
        par_changed = 0;
        set.magic = SET_MAGIC;
        memcpy(set.par, mb.par, MB_NPARAM);
        (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    }
    if (now - drawn < 33u)
        return;
    drawn = now;
    mb_ui_draw();
    show();
}
