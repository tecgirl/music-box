/* Music Box v1.9.2 - the comb, the mechanism that turns the cylinder, and the arpeggiator.
 *
 * A tooth is a steel cantilever: a strong fundamental and a few inharmonic partials (6.27, 17.5 times it) that die at
 * once. Each partial is a two-pole resonator, struck from rest, so a note starts at zero and never clicks. Plucking a
 * tooth that still rings damps it first, as the feather under a real tooth does. */
#include "mb.h"
#include <string.h>

#define NV 20                            /* voices */
#define NP 8                             /* partials a voice */
#define BLK 32u                          /* events land on this grid: 0.7 ms */
#if defined(MB_FM1) && !defined(PLAT_HOST)
#define MB_POOL __attribute__((section(".pool")))
#else
#define MB_POOL
#endif

typedef struct {
    float a[NP], b[NP], y1[NP], y2[NP];
    float env, atk, pan, tick, buzz, gain;
    int32_t left;                        /* samples to go; 0 = free */
    int16_t note, tooth;                 /* tooth -1: a synth note */
    uint8_t np, held, damping, swell;    /* swell: blocks left of a gentle re-pluck */
    float sw[NP];                        /* .. and how much each partial grows by its end */
} voice_t;
static voice_t v[NV];

typedef struct { uint8_t on, tooth, n; float vel, tone; } roll_t;   /* mandolin: pins still to come */
static roll_t roll[MB_TEETH];
typedef struct { int32_t in; uint8_t tooth; float vel, tone; } late_t;     /* pins set a little behind their line */
static late_t late[64];
static int nlate;
static float tone = 1.0f;                /* how bright the pin now striking is */
static int32_t roll_in;                  /* samples to the next: one clock for every note, so a chord shimmers as one */

/* requests from the main loop, taken by the render: one writer (under the lock), one reader */
typedef struct { uint8_t kind, a; float vel; } ev_t;
static ev_t q[32];
static volatile uint32_t q_w, q_r;
enum { EV_TOOTH, EV_ON, EV_OFF, EV_ALLOFF };

#define L0 1447
#define L1 1789
#define L2 2203
#define L3 2659
static float fdn[L0 + L1 + L2 + L3] MB_POOL;
static uint32_t fi[4];
static float flp[4], lim_g = 1.0f, dcl, dcr, dxl, dxr;
static uint32_t seed = 0x1234567u;
static int fresh;                        /* a note of this same step is being trilled already */
static float stroke;                     /* a mandolin's pick: 0 down, 1 up */
static float patina, soft[2], thin[2], wood_l[2], wood_b[2];     /* the old box: how old, and its wood */
/* the warble: the sound read back through a short tape that is not drawn quite evenly */
#define TAPE 256u
static float tape[2][TAPE] MB_POOL;
static uint32_t tape_w;
static float sway_ph, flut_ph, warble;

static float rnd(void)                   /* -1 .. 1 */
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(int32_t)seed * (1.0f / 2147483648.0f);
}

/* 2^x and sin, small and good to about 1e-5 (no libm on the FM-1) */
static float exp2x(float x)
{
    union { float f; int32_t i; } u;
    int32_t n = (int32_t)(x < 0.0f ? x - 1.0f : x);
    float f = x - (float)n;
    if (n < -120)
        return 0.0f;
    u.i = (n + 127) << 23;
    return u.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f)))));
}
static float sinx(float x)               /* 0 .. pi */
{
    float y;
    if (x > 1.5707963f)
        x = 3.1415927f - x;
    y = x * x;
    return x * (1.0f + y * (-0.16666667f + y * (0.008333333f + y * (-0.00019841270f + y * 0.0000027557f))));
}

static float swing(float x)              /* a sine, once round for each 1 of x */
{
    x = 6.2831853f * (x - (float)(int)x);
    return x < 3.1415927f ? sinx(x) : -sinx(x - 3.1415927f);
}
static float played(const float *t, float d)     /* the tape, d samples ago, between the samples by a cubic */
{
    uint32_t n = (uint32_t)d, i = tape_w - n;
    float f = d - (float)n, a = t[(i + 1u) & (TAPE - 1u)], b = t[i & (TAPE - 1u)], c = t[(i - 1u) & (TAPE - 1u)], e = t[(i - 2u) & (TAPE - 1u)];
    float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}

static float rootx(float x)              /* square root */
{
    union { float f; int32_t i; } u;
    if (x <= 0.0f)
        return 0.0f;
    u.f = x;
    u.i = (u.i >> 1) + 0x1FBD1DF5;
    u.f = 0.5f * (u.f + x / u.f);
    return 0.5f * (u.f + x / u.f);
}

/* a texture's partials: ratio, level, seconds to -60 dB at C5 */
typedef struct { float ratio, amp, t60; } part_t;
static const part_t PARTS[MB_NTEX][NP] = {
    [TEX_COMB] = {{1.0f, 1.0f, 4.2f}, {2.003f, 0.09f, 1.6f}, {6.27f, 0.20f, 0.45f}, {17.5f, 0.06f, 0.06f}, {3.004f, 0, 1.3f}},
    /* a steel string picked a seventh of its length from the bridge, so the seventh is missing; the upper ones are gone in
     * a moment, which is why a mandolin has to be picked again and again, and why each pick is heard */
    [TEX_MANDOLIN] = {{1.0f, 0.90f, 2.0f}, {2.001f, 0.50f, 1.3f}, {3.003f, 0.32f, 0.80f}, {4.007f, 0.20f, 0.50f},
                      {5.013f, 0.11f, 0.32f}, {6.022f, 0.05f, 0.23f}, {8.05f, 0.02f, 0.13f}, {0, 0, 0}},
    [TEX_PIANO] = {{1.0f, 1.0f, 6.0f}, {2.004f, 0.30f, 2.8f}, {3.012f, 0.13f, 1.5f}, {4.03f, 0.05f, 0.9f}, {6.27f, 0.14f, 0.3f}},
    [TEX_HARP] = {{1.0f, 0.75f, 7.0f}, {1.0022f, 0.55f, 6.4f}, {2.002f, 0.34f, 4.5f}, {2.0062f, 0.22f, 4.0f}, {6.27f, 0.03f, 0.3f}},
    [TEX_ZITHER] = {{1.0f, 1.0f, 1.9f}, {2.0f, 0.55f, 1.25f}, {3.0f, 0.42f, 0.95f}, {4.0f, 0.27f, 0.7f}, {5.0f, 0.19f, 0.5f}},
};

static voice_t *take(int note, int tooth)
{
    int i, best = 0;
    int32_t least = 0x7FFFFFFF;
    for (i = 0; i < NV; i++)
        if (v[i].left && v[i].note == note && v[i].tooth == tooth)
            return &v[i];
    for (i = 0; i < NV; i++) {
        int32_t s = v[i].left + (v[i].held ? 1000000 : 0);
        if (s < least) {
            least = s;
            best = i;
        }
    }
    return &v[best];
}

/* what the years did to a tooth, its own and always the same: 0 .. 1 */
static float worn(int tooth, int what)
{
    uint32_t h = mb_pin_hand(200 + what, tooth);
    return (float)(h >> 8 & 1023u) * (1.0f / 1023.0f);
}

/* a mandolin's body: its first modes, 320 to 420 Hz, stand out; then even, and falling off above 2.5 kHz */
static float bowl(float f)
{
    float a = (f - 370.0f) * (1.0f / 130.0f), b = f * (1.0f / 3400.0f);
    return (0.72f + 0.55f / (1.0f + a * a)) / (1.0f + b * b * b);
}

#define SWELL 8                          /* blocks: 6 ms */
static void strike(int note, int tooth, float vel, int held)
{
    const part_t *p = PARTS[mb.song.tex];
    float old = tooth < 0 ? 0.0f : (float)mb.par[P_AGE] * (1.0f / 127.0f), old2 = old * old;
    /* rust and filing put the teeth out of tune with each other: up to 30 cents flat, or 14 sharp, at the oldest */
    float f0 = 440.0f * exp2x(((float)note - 69.0f + (tooth < 0 ? 0.0f : old2 * (0.44f * worn(tooth, 0) - 0.30f))) * (1.0f / 12.0f));
    float dull = tooth < 0 ? 1.0f : 1.0f - 0.45f * old * worn(tooth, 1);      /* .. took the edge off some, and their ring */
    float bright = (float)mb.par[P_BRIGHT] * (1.0f / 64.0f);              /* 1 in the middle */
    float dec = exp2x(((float)mb.par[P_DECAY] - 64.0f) * (1.0f / 24.0f)); /* x 1/6 .. 6 */
    float hi = exp2x((72.0f - (float)note) * (1.0f / 22.0f));             /* high teeth ring shorter */
    voice_t *s = take(note, tooth);
    float keep = s->left && s->note == note ? 0.25f : 0.0f, t60 = 0.0f, det = (float)mb.par[P_DETUNE] * 0.02f;
    int k, n = 0;
    float vb = 0.35f + 0.65f * vel;      /* a harder pluck is brighter */
    /* a mandolin's next tooth takes over the note in step with the one before: struck out of step, the two would
     * pull against each other, and a chord of them would warble */
    int join = keep > 0.0f && mb.song.tex == TEX_MANDOLIN;
    s->swell = 0;
    for (k = 0; k < NP; k++) {
        float f = f0 * p[k].ratio, t = p[k].t60 * dec * hi * dull, r, w, am = p[k].amp;
        /* the tone of an old comb: the glassy strike (the partials past the fifth) goes, and the octave and the twelfth
         * come up under the note, more in some teeth than others: from a bell towards a small wooden organ */
        if (p[k].ratio > 5.5f)
            am *= 1.0f - 0.88f * old;
        else if (p[k].ratio > 2.5f)
            am += p[k].ratio < 3.5f && am < 0.36f ? (0.36f - am) * old * (0.55f + 0.7f * worn(tooth, 2)) : 0.0f;
        else if (p[k].ratio > 1.5f && am < 0.62f)     /* (a comb that has them already gets less: the note stays the note) */
            am += (0.62f - am) * old * (0.55f + 0.7f * worn(tooth, 3));
        if (p[k].ratio > 1.5f && p[k].ratio < 3.5f)
            t *= 1.0f + (mb.song.tex == TEX_COMB || mb.song.tex == TEX_MANDOLIN ? 1.2f : 0.2f) * old;      /* .. and stay with it as it rings */
        if (am < 0.0005f || f > 17000.0f)
            continue;
        if (k == 1 && mb.song.tex != TEX_HARP && mb.song.tex != TEX_MANDOLIN && det > 0.01f)
            f += det * 0.4f;             /* a slow beat against the fundamental's octave */
        if (k)
            am *= bright * vb * tone * (0.4f + 0.6f * dull);
        if (mb.song.tex == TEX_MANDOLIN)
            am *= (k ? bowl(f) : 0.5f + 0.5f * bowl(f)) * (k ? 1.0f + 0.10f * stroke : 1.0f);
        w = 6.2831853f * f / MB_RATE;
        r = exp2x(-9.965784f / (t * MB_RATE));   /* -60 dB = 2^-9.97 */
        s->a[n] = 2.0f * r * (1.0f - 2.0f * sinx(w * 0.5f) * sinx(w * 0.5f));   /* 2 r cos w */
        s->b[n] = -r * r;
        s->sw[n] = 0.0f;
        if (join && n < s->np) {
            float y1 = s->y1[n], y2 = s->y2[n], sn = sinx(w);
            float now = rootx(y1 * y1 + y2 * y2 - y1 * y2 * s->a[n]) / sn, want = am * vel;
            if (now > want * 0.25f) {    /* still ringing: brought up to its level, never cut down */
                if (want > now) {
                    s->sw[n] = want / now - 1.0f;
                    s->swell = SWELL;
                }
            } else                       /* gone quiet (the bright partials): struck afresh */
                s->y2[n] = y2 - want * sn / r;
        } else {
            s->y1[n] *= keep;
            s->y2[n] = s->y2[n] * keep - am * vel * sinx(w) / r;
        }
        if (t > t60)
            t60 = t;
        n++;
    }
    s->np = (uint8_t)n;
    s->note = (int16_t)note;
    s->tooth = (int16_t)tooth;
    s->env = keep > 0.0f ? s->env : 0.0f;
    s->atk = 1.0f / (1.0f + (mb.song.tex == TEX_HARP ? 260.0f : 10.0f) + (float)mb.par[P_ATTACK] * 90.0f);
    s->gain = 1.0f;
    s->tick = mb.song.tex == TEX_HARP || mb.song.tex == TEX_ZITHER ? 0.02f * vel : (join ? 0.0f : mb.song.tex == TEX_MANDOLIN ? 0.035f : 0.10f) * vel * bright;
    s->tick *= 1.0f - 0.85f * old;
    s->buzz = mb.song.tex == TEX_ZITHER ? 0.35f + 0.17f * bright : 0.0f;    /* 0.35 .. 0.69 */
    s->pan = ((float)note - 71.5f) * (0.62f / 48.0f);
    s->left = (int32_t)(t60 * MB_RATE);
    s->held = (uint8_t)held;
    s->damping = 0;
}

/* between a mandolin's plucks: about twelve a second, a whole number to each step so they fall with the tune */
static int32_t roll_gap(void)
{
    float step = 60.0f * MB_RATE / ((float)mb.song.bpm * (float)mb.song.spb);
    int32_t k = (int32_t)(step * (12.0f / MB_RATE) + 0.5f);
    float g = step / (float)(k < 1 ? 1 : k);
    return g < 2400.0f ? 3400 : (int32_t)g;
}

/* a pin meets a tooth, the way this texture's cylinder is made */
static void pin_hits(int t, float vel)
{
    int i, note = mb.song.tune[t];
    mb.plucks[t]++;
    mb.lit |= 1u << t;
    switch (mb.song.tex) {
    case TEX_MANDOLIN:                   /* four teeth of one pitch, plucked in turn */
        stroke = 0.0f;
        /* one line sings: the highest note is trilled, and the rest are plucked once, as the boxes leave their bass and
         * chords. A new note of the line takes the pick from the last */
        for (i = 0; i < MB_TEETH; i++)
            if (roll[i].on && i != t && (mb.song.tune[i] > note + 7 || (fresh && mb.song.tune[i] > note)))
                break;
        if (note < 55 || i < MB_TEETH) {
            roll[t].on = 0;
            strike(note, t, vel * 0.27f, 0);     /* under the tune, not over it */
            break;
        }
        strike(note, t, vel, 0);
        for (i = 0; i < MB_TEETH; i++)
            roll[i].on = 0;
        fresh = 1;
        roll_in = roll_gap();            /* its next stroke a whole beat of the wrist away: never on top of the pin */
        roll[t].tooth = (uint8_t)t;
        roll[t].n = 0;
        roll[t].vel = vel;
        roll[t].tone = tone;
        roll[t].on = 1;
        break;
    case TEX_PIANO:                      /* the forte comb is the treble two thirds, the piano comb the rest */
        strike(note, t, t >= 9 ? vel : vel * 0.45f, 0);
        break;
    case TEX_ZITHER:
        strike(note, t, vel, 0);
        break;
    default:
        strike(note, t, vel, 0);
    }
}

static void synth_on(int note, float vel) { strike(note, -1, vel, 1); }
static void synth_off(int note)
{
    int i;
    for (i = 0; i < NV; i++)
        if (v[i].left && v[i].tooth < 0 && v[i].note == note && v[i].held) {
            v[i].held = 0;
            v[i].damping = mb.par[P_DAMP] > 0;
        }
}

/* ------------------------------------------------------------------ arpeggiator --- */
static uint8_t held[16];                 /* in the order they were pressed */
static uint8_t down[16];                 /* 1: the key is still down (latch keeps the rest) */
static int nheld, arp_i, arp_note = -1, arp_dir;
static uint32_t arp_ph, arp_off;

static void arp_quiet(void)
{
    if (arp_note >= 0) {
        synth_off(arp_note);
        if (mb.par[P_MIDIOUT])
            mbp_midi(0x80, (uint8_t)arp_note, 0);
        arp_note = -1;
    }
}

static void held_add(int note)
{
    int i, any = 0;
    for (i = 0; i < nheld; i++)
        any |= down[i];
    if (!any)
        nheld = 0;                       /* the first key of a new chord: the latched one goes */
    for (i = 0; i < nheld; i++)
        if (held[i] == note) {
            down[i] = 1;
            return;
        }
    if (!nheld) {
        arp_i = -1;
        arp_dir = 1;
        arp_ph = 0xFFFFFFFFu;            /* at once */
    }
    if (nheld < 16) {
        held[nheld] = (uint8_t)note;
        down[nheld++] = 1;
    }
}

static void held_del(int note)
{
    int i, j;
    for (i = 0; i < nheld; i++)
        if (held[i] == note) {
            down[i] = 0;
            if (!mb.par[P_LATCH]) {
                for (j = i; j < nheld - 1; j++) {
                    held[j] = held[j + 1];
                    down[j] = down[j + 1];
                }
                nheld--;
            }
            return;
        }
}

static void arp_step(void)
{
    static const uint8_t VEL[4] = {110, 82, 94, 82};
    static uint32_t count;
    uint8_t s[16];
    int i, j, total, k, n;
    float vel;
    arp_quiet();
    if (!nheld)
        return;
    memcpy(s, held, (uint32_t)nheld);
    if (mb.par[P_PATTERN] != ARP_PLAYED)
        for (i = 1; i < nheld; i++)
            for (j = i; j > 0 && s[j] < s[j - 1]; j--) {
                uint8_t t = s[j];
                s[j] = s[j - 1];
                s[j - 1] = t;
            }
    total = nheld * (mb.par[P_OCTAVES] + 1);
    switch (mb.par[P_PATTERN]) {
    case ARP_DOWN:
        arp_i = arp_i <= 0 || arp_i >= total ? total - 1 : arp_i - 1;
        break;
    case ARP_UPDOWN:
        if (arp_i < 0)
            arp_dir = 1;
        arp_i += arp_dir;
        if (arp_i >= total) {
            arp_dir = -1;
            arp_i = total > 1 ? total - 2 : 0;
        } else if (arp_i < 0) {
            arp_dir = 1;
            arp_i = total > 1 ? 1 : 0;
        }
        break;
    case ARP_RANDOM:
        arp_i = (int)((rnd() * 0.5f + 0.5f) * (float)total) % total;
        break;
    default:
        arp_i = (arp_i + 1) % total;
    }
    k = arp_i;
    n = s[k % nheld] + 12 * (k / nheld);
    while (n > 108)
        n -= 12;
    vel = (float)VEL[count++ & 3u] / 127.0f;
    synth_on(n, vel);
    arp_note = n;
    if (mb.par[P_MIDIOUT])
        mbp_midi(0x90, (uint8_t)n, VEL[(count - 1u) & 3u]);
}

/* ------------------------------------------------------------------ requests --- */
static void push(int kind, int a, float vel)
{
    uint32_t f = mbp_lock();
    if (q_w - q_r < 32u) {
        q[q_w & 31u].kind = (uint8_t)kind;
        q[q_w & 31u].a = (uint8_t)a;
        q[q_w & 31u].vel = vel;
        q_w++;
    }
    mbp_unlock(f);
}
void mb_pluck_tooth(int t, float vel) { push(EV_TOOTH, t, vel); }
void mb_note_on(int note, float vel) { push(EV_ON, note & 127, vel); }
void mb_note_off(int note) { push(EV_OFF, note & 127, 0.0f); }
void mb_all_off(void) { push(EV_ALLOFF, 0, 0.0f); }

/* a tune recorded as it is played: the nearest step; a note no tooth has retunes one the tune does not use */
static void record_tooth(int t)
{
    int s = (mb.step + (mb.phase >> 31)) % mb.song.len;
    if (mb.rec && mb.playing) {
        mb.song.pins[s] |= 1u << t;
        mb.dirty = 1;
        mb.rev++;
    }
}
static void record_note(int note)
{
    int t, i, spare = -1;
    uint32_t used = 0;
    if (!mb.rec || !mb.playing || note < MB_NOTE_LO || note > MB_NOTE_HI)
        return;
    for (t = 0; t < MB_TEETH; t++)
        if (mb.song.tune[t] == note) {
            record_tooth(t);
            return;
        }
    for (i = 0; i < mb.song.len; i++)
        used |= mb.song.pins[i];
    for (t = 0; t < MB_TEETH; t++)       /* the free tooth nearest in pitch */
        if (!(used >> t & 1u)) {
            int d = mb.song.tune[t] - note, e = spare < 0 ? 999 : mb.song.tune[spare] - note;
            if ((d < 0 ? -d : d) < (e < 0 ? -e : e))
                spare = t;
        }
    if (spare >= 0) {
        mb.song.tune[spare] = (uint8_t)note;
        record_tooth(spare);
    }
}

static void events(void)
{
    while (q_r != q_w) {
        ev_t e = q[q_r & 31u];
        q_r++;
        switch (e.kind) {
        case EV_TOOTH:
            if (e.a < MB_TEETH) {
                pin_hits(e.a, e.vel);
                record_tooth(e.a);
            }
            break;
        case EV_ON:
            if (mb.par[P_ARP])
                held_add(e.a);
            else
                synth_on(e.a, e.vel);
            record_note(e.a);
            break;
        case EV_OFF:
            if (mb.par[P_ARP])
                held_del(e.a);
            else
                synth_off(e.a);
            break;
        default:
            nheld = 0;
            arp_quiet();
        }
    }
}

/* ------------------------------------------------------------------ the mechanism --- */
static uint32_t sent;                    /* teeth whose note-on went out over MIDI */
static uint8_t sent_note[MB_TEETH];
static float ext_target;                 /* MIDI clock: how far the cylinder should have turned, in steps */
static uint32_t ext_gap, ext_since;
static volatile uint32_t ticks_in;

static void midi_release(void)
{
    int t;
    for (t = 0; t < MB_TEETH; t++)
        if (sent >> t & 1u)
            mbp_midi(0x80, sent_note[t], 0);
    sent = 0;
}

static int due(int t)                    /* is this tooth about to be pinned again anyway? Then no stroke just before it */
{
    int i;
    for (i = 0; i < nlate; i++)
        if (late[i].tooth == t)
            return 1;
    if (!mb.playing || mb.phase < 0xA0000000u)
        return 0;
    return (float)(0u - mb.phase) / (4294967296.0f * (float)mb.song.bpm * (float)mb.song.spb / 60.0f) < 0.055f &&
           (mb.song.pins[(mb.step + 1) % mb.song.len] >> t & 1u);
}

static void rolls(void)                  /* the next tooth of every group that is still going */
{
    int i;
    roll_in = roll_gap();
    for (i = 0; i < MB_TEETH; i++)
        if (roll[i].on && !due(i)) {
            /* down, up, down, up: the up stroke a shade lighter. Held for a while, then let go */
            float v = roll[i].vel * (roll[i].n & 1u ? 1.0f : 0.94f);
            roll[i].vel *= roll[i].n < 8u ? 0.985f : 0.88f;
            stroke = roll[i].n & 1u ? 0.0f : 1.0f;
            tone = roll[i].tone;
            strike(mb.song.tune[i], i, v, 0);
            tone = 1.0f;
            stroke = 0.0f;
            mb.plucks[i]++;
            if (++roll[i].n >= 13u || roll[i].vel < 0.07f)
                roll[i].on = 0;
        }
}

/* where in its turn the cylinder is, -1 .. 1: no arbor is quite true, so it leans on the comb once a turn */
static float lean(void)
{
    float x = 6.2831853f * ((float)mb.step + (float)(mb.phase >> 8) * (1.0f / 16777216.0f)) / (float)mb.song.len;
    x = x >= 6.2831853f ? 0.0f : x;
    return x < 3.1415927f ? sinx(x) : -sinx(x - 3.1415927f);
}

static void pin_now(int t, float vel, float tn)
{
    tone = tn;
    pin_hits(t, vel);
    tone = 1.0f;
    if (mb.par[P_MIDIOUT]) {
        sent |= 1u << t;
        sent_note[t] = mb.song.tune[t];
        mbp_midi(0x90, mb.song.tune[t], (uint8_t)(vel * 127.0f));
    }
}

static void at_step(void)
{
    uint32_t w;
    int t, beat = mb.step % (mb.song.spb ? mb.song.spb : 1) == 0;
    midi_release();
    if (mb.step >= mb.song.len)
        mb.step = 0;
    fresh = 0;
    w = mb.song.pins[mb.step];
    for (t = 0; w; t++, w >>= 1)
        if (w & 1u) {
            float vel = (beat ? 0.86f : 0.74f) + 0.05f * rnd();
            /* the pin as it was set by hand: a little late, proud or short, square or skewed. Its own, so it comes
             * round the same at every turn */
            float age = (float)mb.par[P_AGE] * (1.0f / 127.0f), tn, d, most;
            uint32_t h = mb_pin_hand(mb.step, t);
            vel *= 1.0f + age * (0.55f * ((float)(h >> 10 & 1023u) * (1.0f / 511.5f) - 1.0f) + 0.14f * lean());
            vel = vel < 0.12f ? 0.12f : vel;
            vel = vel > 1.0f ? 1.0f : vel;
            tn = 1.0f + age * 0.9f * ((float)(h >> 20) * (1.0f / 511.5f) - 1.0f);
            d = age * (float)(h & 1023u) * (0.055f * MB_RATE / 1023.0f);
            most = 0.35f * 60.0f * MB_RATE / ((float)mb.song.bpm * (float)mb.song.spb);
            d = d > most ? most : d;
            if (d < (float)BLK || nlate >= 64)
                pin_now(t, vel, tn);
            else {
                late[nlate].in = (int32_t)d;
                late[nlate].tooth = (uint8_t)t;
                late[nlate].vel = vel;
                late[nlate++].tone = tn;
            }
        }
}

void mb_play(int on)
{
    uint32_t f = mbp_lock();
    if (on && !mb.playing) {
        mb.phase = 0xFFFFFFFFu;          /* the step under the comb sounds at once */
        mb.step = (mb.step + mb.song.len - 1) % mb.song.len;
        ext_target = -(float)mb.song.spb / 24.0f;    /* the first tick after Start is step 1 itself */
    } else if (!on && mb.playing) {
        nlate = 0;
        midi_release();
    }
    mb.playing = (uint8_t)(on != 0);
    mbp_unlock(f);
}

void mb_clock_tick(void) { ticks_in++; }

static uint32_t step_inc(void)           /* phase a sample */
{
    return (uint32_t)(4294967296.0f * (float)mb.song.bpm * (float)mb.song.spb * (1.0f / (60.0f * MB_RATE)));
}

static void mechanism(uint32_t n)
{
    static const uint8_t RATE[MB_NRATE] = {1, 2, 3, 4, 6, 8};    /* notes a beat */
    uint32_t inc = step_inc(), was, ar, tk = ticks_in;
    ext_since += n;
    if (tk) {                            /* the clock's tempo, and its place */
        uint32_t f = mbp_lock();
        ticks_in = 0;
        mbp_unlock(f);
        if (mb.par[P_CLOCK]) {
            ext_gap = ext_gap && ext_since < 8000u ? (ext_gap * 15u + ext_since * 256u / tk) >> 4 : ext_since * 256u / tk;
            ext_since = 0;
            if (ext_gap > 256u * 80u && ext_gap < 256u * 6000u) {
                uint32_t bpm = (uint32_t)(60.0f * MB_RATE * 256.0f / (24.0f * (float)ext_gap) + 0.5f);
                if (bpm >= 20u && bpm <= 300u)
                    mb.song.bpm = (uint16_t)bpm;
            }
            if (mb.playing)
                ext_target += (float)tk * (float)mb.song.spb / 24.0f;
        }
    }
    {
        int i = 0;
        while (i < nlate)
            if ((late[i].in -= (int32_t)n) <= 0) {
                late_t p = late[i];
                late[i] = late[--nlate];
                pin_now(p.tooth, p.vel, p.tone);
            } else
                i++;
    }
    if (mb.playing) {
        if (!mb.par[P_CLOCK])            /* and the turn itself is not quite even: up to 4 % either way, none over a whole turn */
            inc = (uint32_t)((float)inc * (1.0f + 0.04f * (float)mb.par[P_AGE] * (1.0f / 127.0f) * lean()));
        if (mb.par[P_CLOCK]) {
            float e = ext_target;        /* (steps owed: grows with the clock, shrinks as the cylinder turns) */
            float k = 1.0f + e * 0.25f;
            k = k < 0.0f ? 0.0f : k > 2.0f ? 2.0f : k;
            inc = (uint32_t)((float)inc * k);
            ext_target -= (float)inc * (float)n * (1.0f / 4294967296.0f);
            if (ext_target < -2.0f || ext_target > 4.0f)
                ext_target = 0.0f;
        }
        was = mb.phase;
        mb.phase += inc * n;
        if (mb.phase < was) {
            mb.step = mb.step + 1 >= mb.song.len ? 0 : mb.step + 1;
            at_step();
        }
    }
    if (mb.par[P_ARP] && (nheld || arp_note >= 0)) {
        ar = (uint32_t)(4294967296.0f * (float)mb.song.bpm * (float)RATE[mb.par[P_RATE]] * (1.0f / (60.0f * MB_RATE)));
        arp_off = (uint32_t)mb.par[P_GATE] << 25;
        was = arp_ph;
        arp_ph += ar * n;
        if (arp_ph < was)
            arp_step();
        else if (arp_note >= 0 && was < arp_off && arp_ph >= arp_off)
            arp_quiet();
    }
    if ((roll_in -= (int32_t)n) <= 0) {
        if (mb.song.tex == TEX_MANDOLIN)
            rolls();
        else {
            memset(roll, 0, sizeof roll);
            roll_in = 4000;
        }
    }
}

/* ------------------------------------------------------------------ the sound --- */
void mb_render(float *ol, float *or_, uint32_t n)
{
    float space = (float)mb.par[P_SPACE] * (1.0f / 127.0f), fb = 0.55f + 0.36f * space, wet = space * space * 0.55f + space * 0.12f;
    float mech = (float)mb.par[P_MECH] * (1.0f / 127.0f), age = (float)mb.par[P_AGE] * (1.0f / 127.0f);
    float damp = mb.par[P_DAMP] ? 1.0f - 0.0002f - 0.000022f * (float)mb.par[P_DAMP] : 1.0f;
    uint32_t done = 0;
    while (done < n) {
        uint32_t m = n - done > BLK ? BLK : n - done, i;
        float *l = ol + done, *r = or_ + done;
        int k, p;
        float lp, blend, lift;
        patina += (age - patina) * 0.02f;
        lp = 1.0f - exp2x(-9.0647f * (2300.0f + 9000.0f * (1.0f - patina) * (1.0f - patina)) / MB_RATE);
        blend = patina < 0.2f ? patina * 5.0f : 1.0f;
        lift = 1.0f / (1.0f + 0.62f * patina);
        events();
        mechanism(m);
        for (i = 0; i < m; i++)
            l[i] = r[i] = 0.0f;
        for (k = 0; k < NV; k++) {
            voice_t *s = &v[k];
            float t[BLK], gl, gr, e, g;
            if (!s->left)
                continue;
            for (i = 0; i < m; i++)
                t[i] = 0.0f;
            if (s->swell) {              /* a little each block, too small a step to hear */
                float at = (float)(SWELL - s->swell);
                for (p = 0; p < s->np; p++) {
                    float w = s->sw[p] * (1.0f / SWELL), f = (1.0f + w * (at + 1.0f)) / (1.0f + w * at);
                    s->y1[p] *= f;
                    s->y2[p] *= f;
                }
                s->swell--;
            }
            for (p = 0; p < s->np; p++) {
                float a = s->a[p], b = s->b[p], y1 = s->y1[p], y2 = s->y2[p];
                for (i = 0; i < m; i++) {
                    float y = a * y1 + b * y2;
                    y2 = y1;
                    y1 = y;
                    t[i] += y;
                }
                s->y1[p] = y1;
                s->y2[p] = y2;
            }
            if (s->buzz > 0.0f)          /* the zither's tissue roll lies on one side of the comb: the tooth meets it once a
                                          * swing, so the buzz is in the note's own harmonics, and goes as the swing dies */
                for (i = 0; i < m; i++) {
                    float d = t[i] - 0.10f;
                    if (d > 0.0f)
                        t[i] -= d * s->buzz;
                }
            if (s->tick > 0.0005f)       /* the pin's scrape */
                for (i = 0; i < m; i++) {
                    t[i] += rnd() * s->tick;
                    s->tick *= 0.985f;
                }
            e = s->env;
            g = s->gain;
            gl = 0.5f * (1.0f - s->pan);
            gr = 0.5f * (1.0f + s->pan);
            for (i = 0; i < m; i++) {
                float x;
                e += (1.0f - e) * s->atk;
                if (s->damping)
                    g *= damp;
                x = t[i] * e * g;
                l[i] += x * gl;
                r[i] += x * gr;
            }
            s->env = e;
            s->gain = g;
            s->left = s->left > (int32_t)m && g > 0.0005f ? s->left - (int32_t)m : 0;
            if (!s->left)
                for (p = 0; p < NP; p++)
                    s->y1[p] = s->y2[p] = 0.0f;
        }
        for (i = 0; i < m; i++) {
            float x = l[i] + r[i], d0, d1, d2, d3, h, wl, wr, pk;
            {                            /* the room: four delays into each other */
                float *f0 = fdn, *f1 = fdn + L0, *f2 = fdn + L0 + L1, *f3 = fdn + L0 + L1 + L2;
                d0 = f0[fi[0]]; d1 = f1[fi[1]]; d2 = f2[fi[2]]; d3 = f3[fi[3]];
                flp[0] += 0.45f * (d0 - flp[0]); flp[1] += 0.45f * (d1 - flp[1]);
                flp[2] += 0.45f * (d2 - flp[2]); flp[3] += 0.45f * (d3 - flp[3]);
                h = 0.5f * (flp[0] + flp[1] + flp[2] + flp[3]);
                f0[fi[0]] = x * 0.5f + fb * (flp[0] - h) + 1e-20f;
                f1[fi[1]] = x * 0.5f + fb * (flp[1] - h) + 1e-20f;
                f2[fi[2]] = -x * 0.5f + fb * (flp[2] - h) + 1e-20f;
                f3[fi[3]] = -x * 0.5f + fb * (flp[3] - h) + 1e-20f;
                if (++fi[0] >= L0) fi[0] = 0;
                if (++fi[1] >= L1) fi[1] = 0;
                if (++fi[2] >= L2) fi[2] = 0;
                if (++fi[3] >= L3) fi[3] = 0;
                wl = d0 + d2;
                wr = d1 + d3;
            }
            wl = (l[i] + wl * wet) * 0.55f;
            wr = (r[i] + wr * wet) * 0.55f;
            dcl = wl - dxl + 0.9985f * dcl; dxl = wl;    /* no DC, no rumble */
            dcr = wr - dxr + 0.9985f * dcr; dxr = wr;
            {                            /* the governor does not hold the speed quite steady: a slow sway, and a flutter on it.
                                          * Every tooth bends together, so a chord stays in tune with itself */
                float d0, w0, w1, x0 = dcl, x1 = dcr;
                warble += (mech - warble) * 0.0003f;
                tape[0][tape_w & (TAPE - 1u)] = x0;
                tape[1][tape_w & (TAPE - 1u)] = x1;
                if (warble > 0.0005f) {
                    sway_ph += 1.1f / MB_RATE;
                    if (sway_ph >= 1.0f) sway_ph -= 1.0f;
                    flut_ph += (5.6f + 0.8f * swing(sway_ph)) / MB_RATE;
                    if (flut_ph >= 1.0f) flut_ph -= 1.0f;
                    w0 = swing(sway_ph);
                    w1 = swing(flut_ph);
                    d0 = 2.0f + warble * (46.0f + 34.0f * w0 + 7.0f * w1);
                    x0 = played(tape[0], d0) * (1.0f + warble * 0.07f * w1);
                    x1 = played(tape[1], d0) * (1.0f + warble * 0.07f * w1);
                }
                tape_w++;
                l[i] = x0;
                r[i] = x1;
                if (patina <= 0.001f) {  /* new: nothing left in the wood to thump when it starts to age */
                    soft[0] = soft[1] = thin[0] = thin[1] = wood_l[0] = wood_l[1] = wood_b[0] = wood_b[1] = 0.0f;
                } else {   /* and the box round it, dried out: softer at the top, thin at the bottom, and it hums along in the middle */
                    for (p = 0; p < 2; p++) {
                        float *o = p ? &r[i] : &l[i], in = *o, hi;
                        soft[p] += lp * (in - soft[p]);
                        thin[p] += 0.040f * (soft[p] - thin[p]);   /* a small thin board gives little below 280 Hz */
                        wood_l[p] += 0.114f * wood_b[p];           /* and most of all round 800 */
                        hi = soft[p] - wood_l[p] - 0.8f * wood_b[p];
                        wood_b[p] += 0.114f * hi;
                        *o = in + blend * ((soft[p] - 0.75f * patina * thin[p] + 0.8f * patina * wood_b[p]) * lift - in);
                    }
                }
            }
            pk = l[i] < 0.0f ? -l[i] : l[i];
            h = r[i] < 0.0f ? -r[i] : r[i];
            pk = (pk > h ? pk : h) * lim_g;
            if (pk > 0.89f)
                lim_g *= 0.89f / pk;     /* a limiter: down at once, back in about 0.2 s */
            else
                lim_g += (1.0f - lim_g) * 0.0001f;
            l[i] *= lim_g;
            r[i] *= lim_g;
        }
        done += m;
    }
}

void mb_panic(void)
{
    memset(v, 0, sizeof v);
    memset(roll, 0, sizeof roll);
    memset(fdn, 0, sizeof fdn);
    memset(tape, 0, sizeof tape);
    nheld = 0;
    nlate = 0;
    arp_note = -1;
    mb.playing = 0;
}

void mb_dsp_init(void)
{
    mb_panic();
    q_r = q_w = 0;
    lim_g = 1.0f;
}

void mb_midi_in(uint8_t st, uint8_t d1, uint8_t d2)
{
    switch (st & 0xF0) {
    case 0x90:
        if (d2) {
            mb_note_on(d1, (float)d2 / 127.0f);
            break;
        }
        /* fall through */
    case 0x80:
        mb_note_off(d1);
        break;
    case 0xB0:
        if (d1 == 72)
            mb_param(P_DECAY, d2);
        else if (d1 == 1 || d1 == 74)
            mb_param(P_BRIGHT, d2);
        else if (d1 == 91)
            mb_param(P_SPACE, d2);
        else if (d1 == 73)
            mb_param(P_ATTACK, d2);
        else if (d1 == 120 || d1 == 123)
            mb_all_off();
        break;
    case 0xF0:
        if (st == 0xF8)
            mb_clock_tick();
        else if (st == 0xFA && mb.par[P_CLOCK]) {
            mb.step = 0;
            mb_play(1);
        } else if (st == 0xFB && mb.par[P_CLOCK])
            mb_play(1);
        else if (st == 0xFC && mb.par[P_CLOCK])
            mb_play(0);
        break;
    }
}
