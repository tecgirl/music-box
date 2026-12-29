/* Music Box v3.1.1 - the portable core: tunes, sound, mechanism, arpeggiator, screen.
 * No platform code here: the FM-1 (firmware/app.c) and the browser (web/glue.c) both compile these same files. */
#pragma once
#include <stdint.h>

#define MB_VERSION "3.1.1"
#define MB_TEETH 27
#define MB_MINLEN 20
#define MB_MAXLEN 128                    /* steps once round the cylinder */
#define MB_TURNS 7                       /* times round, the cylinder moving along by one each time: a longer tune */
#define MB_STEPS (MB_MAXLEN * MB_TURNS)
#define MB_NAME 40                       /* 39 characters and the end */
#define MB_NOTE_LO 48                    /* C3 */
#define MB_NOTE_HI 95                    /* B6 */
#define MB_NPRESET 16
#define MB_NUSER 24
#define MB_NSONG (MB_NPRESET + MB_NUSER)
#define MB_RATE 44100.0f
#if defined(MB_FM1) && !defined(PLAT_HOST)   /* big buffers: the FM-1's second RAM (zero at the start, as .bss) */
#define MB_POOL __attribute__((section(".pool")))
#else
#define MB_POOL
#endif

enum { TEX_COMB, TEX_MANDOLIN, TEX_PIANO, TEX_HARP, TEX_ZITHER, MB_NTEX };

typedef struct {
    char name[MB_NAME];
    uint8_t len, spb, tex, turns;        /* steps once round; steps a beat; TEX_*; times round (0, before 3.0: 1) */
    uint16_t bpm, rsv2;
    uint8_t tune[MB_TEETH], pad;         /* each tooth's note, C3 .. B6 */
    uint32_t pins[MB_STEPS];             /* bit t: a pin for tooth t; one turn after the other */
} mb_song_t;
static inline int mb_steps(const mb_song_t *s) { return s->len * s->turns; }


typedef struct {
    const char *name, *by;
    uint16_t bpm;
    uint8_t len, spb, tex, turns;
    uint8_t tune[MB_TEETH];
    const uint32_t *pins;
} mb_preset_t;
extern const mb_preset_t mb_preset[MB_NPRESET];

/* settings, all 0..127 or a small choice; one byte each so they save, and travel over MIDI, as they are */
enum { P_DECAY, P_BRIGHT, P_SPACE, P_MECH, P_ARP, P_PATTERN, P_OCTAVES, P_RATE, P_LATCH, P_GATE, P_DAMP, P_OCT,
       P_MIDIOUT, P_CLOCK, P_BLE, P_ATTACK, P_DETUNE, P_AGE, MB_NPARAM };
enum { ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_RANDOM, ARP_PLAYED, MB_NPAT };
#define MB_NRATE 6

/* the panel, in fm1-base's order (plat.h B_*, EN_*) */
enum { MBB_FX, MBB_SEL, MBB_ENV, MBB_LFO, MBB_EDIT, MBB_GLO, MBB_HOME, MBB_SAVE, MBB_ARP, MBB_SEQ, MBB_PLAY, MBB_REC,
       MBB_OCTDN, MBB_OCTUP, MBB_N };
enum { MBE_SELECT, MBE_ALGO, MBE_PRESET, MBE_K1, MBE_K2, MBE_K3, MBE_K4, MBE_N };
enum { PG_BOX, PG_EDIT, PG_COMB, PG_SOUND, PG_SYNTH, PG_ARP, PG_SONGS, PG_LINK, MB_NPAGE };

typedef struct {
    mb_song_t song;                      /* the cylinder on the machine */
    uint8_t par[MB_NPARAM];
    int32_t slot;                        /* 0..MB_NSONG-1: where it came from */
    uint8_t dirty, page, rec;
    volatile uint8_t playing;
    volatile uint32_t phase;             /* within the step, 0..2^32 */
    volatile int32_t step;
    volatile uint32_t rev;               /* +1 at every change of the song */
    volatile uint32_t plucks[MB_TEETH];  /* +1 at every pluck of a tooth (the screen's vibration) */
    volatile uint32_t lit;               /* teeth plucked since the lights were last drawn */
    int32_t cursor, sel_a, sel_b;        /* the editor: the step, and a phrase (-1: none) */
    int32_t tooth;                       /* the tooth being tuned */
    uint32_t buttons_lit, keys_lit;
} mb_state_t;
extern mb_state_t mb;

/* sound (audio interrupt) */
void mb_dsp_init(void);
void mb_render(float *l, float *r, uint32_t n);
void mb_panic(void);
void mb_pluck_tooth(int t, float vel);   /* any context, as the rest of these */
void mb_key(int note, float vel);        /* a key plucks the comb at a note; one no tooth has sounds all the same */
void mb_note_on(int note, float vel);    /* the synth: through the arpeggiator when it is on */
void mb_note_off(int note);
void mb_all_off(void);
void mb_midi_in(uint8_t st, uint8_t d1, uint8_t d2);
void mb_clock_tick(void);                /* MIDI clock, 24 a beat */

/* tunes */
void mb_init(void);
void mb_play(int on);
void mb_song_load(int slot);
int mb_song_save(int slot);              /* 0 = kept */
int mb_song_delete(int slot);            /* a tune of yours; if it is the one on the machine, the cylinder is left blank. 0 = gone */
void mb_songs_look(void);                /* the store was changed from outside: read the names again */
int mb_song_used(int slot);
void mb_song_name(int slot, char out[MB_NAME]);
void mb_song_new(void);
int mb_song_ok(mb_song_t *s);            /* clamps what can be clamped; 0 = not a song */
uint32_t mb_pin_hand(int step, int tooth);   /* 30 bits that are this pin's own: how the hand that set it slipped */
void mb_pin(int step, int tooth, int on);
int mb_tooth_for(int note, int make);    /* the tooth of a note, or -1; make: tune one the tune does not use to it */
void mb_set_len(int n);
void mb_set_turns(int n);
uint32_t mb_song_bytes(const mb_song_t *s);  /* what a store has to keep of it */
int mb_song_kept(mb_song_t *s, int n);   /* n bytes came back from a store: 1 = that is a tune, of this version or an older one */
void mb_changed(void);
void mb_copy(void);
void mb_paste(void);
void mb_clear_phrase(void);
void mb_param(int id, int v);

/* SysEx (the bytes between F0 and F7), the same from the page, the emulator and a cable. 1 = ours */
int mb_sysex(const uint8_t *p, uint32_t n);
uint32_t mb_song_pack(const mb_song_t *s, int slot, uint8_t *out);   /* 7D 4D 42 02 slot ... */
#define MB_WIRE (5 + 6 + MB_NAME + MB_TEETH + 1 + 4 * MB_STEPS + 1)

/* screen and panel (main loop) */
extern uint16_t mb_fb[240 * 240];        /* RGB565, native order */
void mb_ui_input(uint32_t buttons, uint32_t keys, const int32_t enc[MBE_N]);
void mb_ui_draw(void);
void mb_ui_open(void);                   /* the lid that opens at switch-on: open at once */
void mb_say(const char *a, const char *b);

/* what the platform gives the core */
uint32_t mbp_ms(void);
uint32_t mbp_lock(void);
void mbp_unlock(uint32_t f);
int mbp_load(int slot, mb_song_t *s);    /* user slot 0..MB_NUSER-1: 0 = there */
int mbp_save(int slot, const mb_song_t *s);
int mbp_erase(int slot);
void mbp_save_params(void);
void mbp_midi(uint8_t st, uint8_t d1, uint8_t d2);
void mbp_sysex(const uint8_t *p, uint32_t n);    /* without F0 / F7 */
void mbp_ble(int on);
const char *mbp_link(int row);           /* the LINK page's lines: 0 USB, 1 Bluetooth MIDI, 2 the speaker */
void mbp_speaker(int what);              /* 0 look, -1 / +1 choose, 2 connect or let go */
