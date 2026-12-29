/* Music Box v3.1.1 - the 240 x 240 screen and the panel */
#include "mb.h"
#include "mb_font.h"
#include "mb_mem.h"

#if defined(MB_FM1) && !defined(PLAT_HOST)
uint16_t mb_fb[240 * 240] __attribute__((section(".pool")));
#else
uint16_t mb_fb[240 * 240];
#endif

#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define SLATE RGB(40, 40, 40)            /* the pages: dark grey */
#define DEEP RGB(24, 24, 24)
#define EDGE RGB(88, 88, 88)
#define PAPER RGB(240, 240, 232)         /* the tune sheet's paper */
#define ASH RGB(168, 168, 168)
#define BRASS RGB(236, 184, 84)
#define ENAMEL RGB(72, 214, 200)         /* what is sounding, or being touched */
#define STEEL RGB(190, 200, 208)
#define STEELD RGB(110, 120, 132)

static const char *const TEX[MB_NTEX] = {"Single Comb", "Mandolin", "Pianoforte", "Harp-Aeolian", "Zither"};
static const char *const TEXSUB[MB_NTEX] = {"one comb, one pluck a pin", "teeth in unison, singing", "a loud comb and a soft one",
                                            "a second comb, an octave up", "a tissue roll on the teeth"};
static const char *const PAT[MB_NPAT] = {"UP", "DOWN", "UP-DN", "RANDOM", "PLAYED"};
static const char *const RATES[MB_NRATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* the 27 keys start on F: 1 = black */
static const uint8_t BLACK[MB_TEETH] = {0,1,0,1,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0,0,1,0,1,0,0,1,0};

static struct {
    uint32_t btn, keys, msg_until, guard_until, kill_until, seen[MB_TEETH], hit[MB_TEETH];
    int8_t note[MB_TEETH];               /* what each held key started: -1 a tooth, else its synth note */
    char m1[MB_NAME], m2[MB_NAME];
    int guard, scale, list, sel_used, slide, sel_new, kill;
    uint32_t knob_until;                 /* HOME: the knobs' strip is up until then */
} ui;

/* ------------------------------------------------------------------ drawing --- */
static int bound(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint16_t mix(uint16_t a, uint16_t b, uint32_t k)   /* k 0..16: a to b */
{
    uint32_t x = (a | (uint32_t)a << 16) & 0x07E0F81Fu, y = (b | (uint32_t)b << 16) & 0x07E0F81Fu;
    x = ((x * (32u - 2u * k) + y * (2u * k)) >> 5) & 0x07E0F81Fu;
    return (uint16_t)(x | x >> 16);
}
static int org;                          /* rows everything is drawn lower by */
static void px(int x, int y, uint16_t c)
{
    y += org;
    if ((unsigned)x < 240u && (unsigned)y < 240u)
        mb_fb[y * 240 + x] = c;
}
static void rect(int x, int y, int w, int h, uint16_t c)
{
    int i, j;
    y += org;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 240) h = 240 - y;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            mb_fb[(y + j) * 240 + x + i] = c;
}
static void frame(int x, int y, int w, int h, uint16_t c)
{
    rect(x, y, w, 1, c);
    rect(x, y + h - 1, w, 1, c);
    rect(x, y, 1, h, c);
    rect(x + w - 1, y, 1, h, c);
}
static int text_w(const font_t *f, const char *s)
{
    int w = 0;
    for (; *s; s++)
        w += f->g[(*s < 32 || *s > 126 ? '?' : *s) - 32].adv;
    return w;
}
static int text(int x, int y, const font_t *f, const char *s, uint16_t c)
{
    for (; *s; s++) {
        const glyph_t *g = &f->g[(*s < 32 || *s > 126 ? '?' : *s) - 32];
        const uint8_t *p = f->px + g->at;
        int i, j, n = 0;
        for (j = 0; j < g->h; j++)
            for (i = 0; i < g->w; i++, n++) {
                uint32_t a = n & 1 ? p[n >> 1] & 15u : p[n >> 1] >> 4;
                int X = x + g->x + i, Y = y + org + g->y + j;
                if (a && (unsigned)X < 240u && (unsigned)Y < 240u)
                    mb_fb[Y * 240 + X] = mix(mb_fb[Y * 240 + X], c, a + (a >> 3));
            }
        x += g->adv;
    }
    return x;
}
static void text_c(int cx, int y, const font_t *f, const char *s, uint16_t c) { text(cx - text_w(f, s) / 2, y, f, s, c); }
static void text_r(int rx, int y, const font_t *f, const char *s, uint16_t c) { text(rx - text_w(f, s), y, f, s, c); }

static char *cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
    return d;
}
static void cat_n(char *d, const char *s)  /* a name's length at most */
{
    int i;
    for (i = 0; i < MB_NAME - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
static char *num(char *b, int v)
{
    char t[12], *o = b;
    int n = 0, u = v < 0 ? -v : v;
    do t[n++] = (char)('0' + u % 10); while (u /= 10);
    if (v < 0) *o++ = '-';
    while (n) *o++ = t[--n];
    *o = 0;
    return b;
}
static char *note_name(char *b, int n)
{
    char t[16];
    b[0] = 0;
    cat(b, NOTE[n % 12]);
    cat(b, num(t, n / 12 - 1));
    return b;
}

static float sine(float x)               /* any angle */
{
    float s = 1.0f, y;
    while (x < 0.0f) x += 6.2831853f;
    while (x >= 6.2831853f) x -= 6.2831853f;
    if (x > 3.1415927f) { x -= 3.1415927f; s = -1.0f; }
    if (x > 1.5707963f) x = 3.1415927f - x;
    y = x * x;
    return s * x * (1.0f + y * (-0.1666667f + y * (0.0083333f - y * 0.0001984f)));
}
#define COSINE(x) sine((x) + 1.5707963f)

void mb_say(const char *a, const char *b)
{
    ui.m1[0] = ui.m2[0] = 0;
    cat_n(ui.m1, a);
    cat_n(ui.m2, b);
    ui.msg_until = mbp_ms() + 1400u;
}

/* a tune's name in w pixels round the line whose top is y, whole: smaller if it must be, then on two lines */
static void name_in(int x, int y, int w, const char *s, uint16_t c)
{
    char a[MB_NAME];
    int i, cut = 0, most = w / 7;        /* the small face is 7 wide */
    if (text_w(&F_M, s) <= w) {
        text(x, y, &F_M, s, c);
        return;
    }
    if (text_w(&F_S, s) <= w) {
        text(x, y + 2, &F_S, s, c);
        return;
    }
    cat_n(a, s);
    for (i = 0; a[i]; i++)
        if (a[i] == ' ' && i <= most)
            cut = i;
    if (!cut || i - cut - 1 > most)      /* no space in a good place: break the word */
        cut = most;
    text(x, y + 6, &F_S, s + cut + (s[cut] == ' '), c);
    a[cut] = 0;
    text(x, y - 4, &F_S, a, c);
}
static void header(const char *title, const char *right)
{
    rect(0, 0, 240, 24, DEEP);
    if (mbp_ms() < ui.msg_until) {
        int x;
        if (!ui.m2[0]) {
            name_in(8, 3, 226, ui.m1, PAPER);
            return;
        }
        x = text(8, 3, &F_M, ui.m1, PAPER);
        text(x + 6, 3, &F_M, ui.m2, ENAMEL);
        return;
    }
    name_in(8, 3, right[0] ? 218 - text_w(&F_S, right) : 226, title, PAPER);
    if (right[0]) {
        text_r(234, 5, &F_S, right, mb.playing ? ENAMEL : ASH);
    }
}
static void knob(int i, const char *label, const char *val)
{
    int x = i * 60;
    rect(x, 204, 60, 36, DEEP);
    if (i)
        rect(x, 209, 1, 26, EDGE);
    text_c(x + 30, 206, &F_S, label, ASH);
    text_c(x + 30, 219, &F_M, val, PAPER);
}
static void knob_n(int i, const char *label, int v)
{
    char t[12];
    knob(i, label, num(t, v));
}
static void knob_pct(int i, const char *label, int v) { knob_n(i, label, (v * 100 + 63) / 127); }

static void knob_whirr(void)             /* the tempo's swing, in beats a minute */
{
    char t[16] = "+/-", d[12];
    cat(t, num(d, (mb.par[P_MECH] * 15 + 63) / 127));
    knob(3, "WHIRR", t);
}

/* ------------------------------------------------------------------ the box --- */
#define CX 56
#define TW 6                             /* a tooth's pitch across, pixels */
#define TIP 124                          /* where the pins meet the teeth */
#define PHI 0.61f                        /* .. that far round from the front, downwards (0.87, less the box's tilt of 15 degrees) */

static const uint8_t METAL[MB_NTEX][3][3] = {   /* dark, body, highlight */
    {{70, 38, 8}, {206, 146, 50}, {255, 240, 190}},
    {{82, 30, 20}, {214, 128, 88}, {255, 228, 208}},
    {{58, 36, 14}, {190, 142, 62}, {255, 236, 186}},
    {{52, 56, 66}, {168, 178, 188}, {250, 252, 255}},
    {{66, 44, 12}, {198, 156, 74}, {255, 244, 206}},
};

/* walnut: rings cut lengthwise, their edges wandering along the board */
static uint16_t ring[256];               /* the wood: its colors, and how the grain wanders */
static int16_t bend[240], lean[240];
static void walnut(int y0, int h)
{
    int x, y, i;
    if (!ring[0]) {
        for (i = 0; i < 256; i++) {
            float a = (float)i * (6.2831853f / 256.0f), g = 0.5f + 0.26f * sine(a) + 0.16f * sine(3.0f * a + 1.0f) + 0.10f * sine(11.0f * a);
            ring[i] = mix(RGB(44, 27, 17), RGB(112, 72, 44), (uint32_t)(bound(16 * (int)(g * 64.0f) / 64, 0, 16)));
        }
        for (x = 0; x < 240; x++) {
            float a = (float)x;
            bend[x] = (int16_t)(38.0f * sine(a * 0.017f) + 14.0f * sine(a * 0.051f + 2.0f) + 3.0f * sine(a * 0.31f));
            lean[x] = (int16_t)(24.0f * sine(a * 0.011f + 1.3f));
        }
    }
    for (y = y0; y < y0 + h; y++)
        for (x = 0; x < 240; x++)
            mb_fb[y * 240 + x] = ring[(y * 5 + bend[x] + y * lean[x] / 64) & 255];
}

static float rooty(float x)              /* square root, 0 .. 1 */
{
    float g = 0.5f + 0.5f * x;
    int i;
    for (i = 0; i < 5; i++)
        g = 0.5f * (g + x / g);
    return g;
}
/* a round, its edge smoothed */
static void spot(float x, float y, float r, uint16_t c)
{
    int Y, X;
    for (Y = (int)(y - r); Y <= (int)(y + r); Y++) {
        float d = (float)Y + 0.5f - y, q = 1.0f - d * d / (r * r), w, l, e;
        if (q <= 0.0f || Y + org < 0 || Y + org > 239)
            continue;
        w = r * rooty(q);
        l = x - w;
        e = x + w;
        for (X = (int)l; X <= (int)e; X++) {
            float in = (float)(X + 1) - l, out = e - (float)X;
            float k = in < out ? in : out;
            if (X >= 0 && X < 240)
                mb_fb[(Y + org) * 240 + X] = k >= 1.0f ? c : mix(mb_fb[(Y + org) * 240 + X], c, (uint32_t)(k > 0.0f ? k * 16.0f : 0.0f));
        }
    }
}
static void bolt(int x, int y, int lean)  /* a slotted screw */
{
    spot((float)x + 1.2f, (float)y + 1.4f, 3.7f, RGB(56, 36, 14));
    spot((float)x + 0.5f, (float)y + 0.5f, 3.5f, STEEL);
    rect(x - 2, y - lean, 3, 1, DEEP);
    rect(x + 1, y + lean, 2, 1, DEEP);
}
/* The movement, laid out as a real one is: on a brass bedplate, the spring's barrel at the left, driving the toothed wheel on
 * the cylinder's end; in front of it the governor, a worm and a fan off the same wheel; the stop lever; the far bracket.
 * All of it stands clear of the screen's edges, with the wood of the case round it */
#define PX0 7
#define PX1 233
#define PY0 36
#define PY1 198
static void movement(float turned, float cy, float R)
{
    static float at;                     /* the cylinder's turn; each part's follows from it by its teeth */
    const uint16_t br = RGB(200, 148, 62), lt = RGB(246, 214, 142), dk = RGB(104, 68, 22);
    const float bx = 30.0f, by = 72.0f;
    int i, y, r0, in;
    float a, f;
    at += turned;
    while (at >= 18.849556f) at -= 18.849556f;       /* three turns: whole turns of everything */
    while (at < 0.0f) at += 18.849556f;
    for (y = PY0; y < PY1; y++) {        /* the plate, brushed, its corners rounded */
        i = y - PY0 < PY1 - 1 - y ? y - PY0 : PY1 - 1 - y;
        in = i == 0 ? 4 : i == 1 ? 2 : i < 4 ? 1 : 0;
        rect(PX0 + in + 2, y + 4, PX1 - PX0 - 2 * in, 1, RGB(16, 8, 4));      /* its shadow; the next rows cover the rest */
        rect(PX0 + in, y, PX1 - PX0 - 2 * in, 1, i ? mix(RGB(142, 98, 38), y & 1 ? dk : lt, (uint32_t)(1 + (y * 7 & 1))) : y == PY0 ? lt : dk);
    }
    rect(PX0 + 2, PY1 - 2, PX1 - PX0 - 4, 1, dk);
    spot(15.0f, 190.0f, 2.2f, DEEP);
    spot(225.0f, 190.0f, 2.2f, DEEP);
    /* the barrel: the great wheel round its foot, the housing, the ratchet that holds the winding, and the square for the key */
    a = -at * (2.0f / 3.0f);
    spot(bx + 3.0f, by + 7.0f, 20.0f, RGB(74, 48, 16));
    for (i = 0; i < 36; i++) {
        float k = a + 6.2831853f * (float)i / 36.0f;
        spot(bx + 1.0f + 19.0f * COSINE(k), by + 3.5f + 19.0f * sine(k), 1.3f, lt);
    }
    spot(bx + 1.0f, by + 3.5f, 18.6f, dk);
    spot(bx, by + 0.5f, 17.0f, RGB(150, 104, 40));
    spot(bx, by - 0.8f, 16.8f, lt);
    spot(bx + 0.3f, by, 16.0f, br);
    for (i = 0; i < 3; i++) {
        float k = a + 2.0943951f * (float)i;
        spot(bx + 13.0f * COSINE(k), by + 13.0f * sine(k), 1.5f, RGB(66, 40, 14));
    }
    spot(bx + 0.8f, by + 1.2f, 9.8f, dk);
    for (i = 0; i < 14; i++) {
        float k = 0.4487990f * (float)i;
        spot(bx + 8.8f * COSINE(k), by + 8.8f * sine(k), 1.4f, STEEL);
    }
    spot(bx, by, 8.6f, STEELD);
    spot(bx - 0.4f, by - 0.6f, 8.0f, STEEL);
    spot(bx, by, 4.0f, br);
    rect((int)bx - 2, (int)by - 2, 4, 4, PAPER);
    /* the arbor, the far bracket, and the wheel on the near end, its teeth going by */
    rect(46, (int)cy - 2, 180, 4, STEELD);
    rect(46, (int)cy - 1, 180, 1, STEEL);
    rect(221, (int)cy - 17, 8, 35, dk);
    rect(221, (int)cy - 17, 7, 33, br);
    rect(221, (int)cy - 17, 7, 1, lt);
    bolt(224, (int)cy - 11, 1);
    bolt(224, (int)cy + 10, 0);
    r0 = (int)R + 1;
    rect(49, (int)cy - r0, 5, 2 * r0 + 1, dk);
    for (i = 0; i < 40; i++) {
        float k = -at + 0.1570796f * (float)i, c = COSINE(k);
        if (c > 0.0f)
            rect(49, (int)(cy + (R + 1.0f) * sine(k)), 5, c > 0.6f ? 2 : 1, mix(br, lt, (uint32_t)(16.0f * c)));
    }
    /* the governor */
    rect(13, 133, 34, 45, dk);
    rect(13, 133, 33, 43, mix(br, lt, 4));
    rect(13, 133, 33, 1, lt);
    bolt(38, 146, 0);
    bolt(38, 166, 1);
    rect(20, 122, 33, 2, STEEL);
    rect(20, 124, 33, 1, STEELD);
    rect(16, 117, 3, 13, br);
    rect(25, 117, 3, 13, br);
    rect(20, 106, 5, 30, STEEL);         /* its worm: the thread runs along it for ever */
    rect(24, 106, 1, 30, STEELD);
    f = at * 8.0f;                       /* threads: 80 a turn of the cylinder would only flicker here */
    f -= (float)(int)f;
    for (y = 0; y < 8; y++) {
        int v = 106 + (int)(4.0f * ((float)y + f));
        if (v < 135) {
            rect(20, v + 1, 3, 1, STEELD);
            rect(22, v, 3, 1, STEELD);
        }
    }
    f = COSINE(at * 80.0f - 6.2831853f * (float)(int)(at * 80.0f / 6.2831853f));
    i = 1 + (int)(7.0f * (f < 0.0f ? -f : f));
    rect(22, 136, 1, 36, STEELD);
    rect(23 - i, 143, 2 * i, 22, f < 0.0f ? PAPER : lt);
    rect(23 - i, 143, 2 * i, 1, dk);
    rect(23 - i, 165, 2 * i, 1, dk);
    rect(22, 143, 1, 22, STEELD);
    rect(19, 103, 7, 3, dk);
    rect(19, 170, 7, 3, dk);
}

static void draw_box(void)
{
    const mb_song_t *s = &mb.song;
    float R = 18.0f + 0.265f * (float)s->len, cy = (float)TIP - R * sine(PHI);
    float pos = (float)mb.step + (float)(mb.phase >> 8) * (1.0f / 16777216.0f), dth = 6.2831853f / (float)s->len;
    int y, y_on, k, t, x, y0 = (int)(cy - R), y1 = (int)(cy + R), all = mb_steps(s);
    float along;                         /* which turn is under the comb: the cylinder moves on sideways as one ends */
    uint32_t now = mbp_ms();
    const uint8_t (*m)[3] = METAL[s->tex];
    uint16_t dk = RGB(m[0][0], m[0][1], m[0][2]), bd = RGB(m[1][0], m[1][1], m[1][2]), hi = RGB(m[2][0], m[2][1], m[2][2]);
    if (!mb.playing)
        pos = (float)mb.step;
    walnut(24, 216);
    for (y = 33; y < 240; y++)           /* the floor of the case, in the shade of its walls */
        for (x = 3; x < 237; x++)
            mb_fb[y * 240 + x] = mix(mb_fb[y * 240 + x], RGB(16, 8, 4), y < 40 || x < 6 ? 9 : 5);
    rect(0, 24, 240, 1, RGB(144, 100, 64));
    rect(3, 32, 234, 1, RGB(16, 8, 4));
    /* the knobs' strip comes up when one is touched, and the box slides up out of its way: nothing is ever behind it */
    ui.slide += now < ui.knob_until ? (ui.slide > 0 ? -3 : 0) : ui.slide < 18 ? 3 : 0;
    org = ui.slide;
    {
        static float was;
        float d = pos - was;
        was = pos;
        d += d < -0.5f * (float)all ? (float)all : d > 0.5f * (float)all ? -(float)all : 0.0f;
        movement(d * dth, cy, R);
    }
    for (y = y0; y <= y1; y++) {         /* the cylinder, lit from above and in front */
        float a = ((float)y + 0.5f - cy) / R, c2 = 1.0f - a * a, c, b;
        uint16_t col;
        int i;
        if (c2 <= 0.0f)
            continue;
        c = c2 > 0.5f ? 0.7f + 0.3f * c2 : 1.4f * c2;    /* near enough to a square root, for a shade */
        b = c * 0.95f - a * 0.42f;
        b = b < 0.0f ? 0.0f : b > 1.2f ? 1.2f : b;
        i = (int)(b * 16.0f);
        col = i <= 11 ? mix(dk, bd, (uint32_t)(i * 16 / 11)) : mix(bd, hi, (uint32_t)((i - 11) * 16 / 9));
        rect(CX - 2, y, MB_TEETH * TW + 4, 1, col);
        if (s->tex == TEX_PIANO)         /* two combs: the cylinder is pinned in two parts */
            px(CX + 9 * TW - 1, y, dk);
    }
    {
        int at = (int)pos / s->len;
        float left = (float)((at + 1) * s->len) - pos;
        along = (float)at + (left < 1.5f ? 1.0f - left / 1.5f : 0.0f);
    }
    /* what is on it: beat lines, the seam where the tune begins, and the pins */
    for (k = (int)((PHI - 1.5f) / dth) - 1; k <= (int)((PHI + 1.5f) / dth) + 1; k++) {
        int st = (int)pos + k, off = 0;
        float ph, sn, cs;
        uint32_t w;
        ph = PHI - ((float)st - pos) * dth;
        if (ph < -1.5f || ph > 1.5f)
            continue;
        sn = sine(ph);
        cs = COSINE(ph);
        if (s->turns > 1) {              /* the next turn's pins stand half a tooth to the side until then */
            float o = 3.0f * ((float)((st + s->len) / s->len - 1) - along);
            off = (int)(o + (o < 0.0f ? -0.5f : 0.5f));
        }
        st %= all;
        if (st < 0)
            st += all;
        y = (int)(cy + R * sn);
        if (st % s->len == 0)
            for (x = CX - 2; x < CX + MB_TEETH * TW + 2; x++)
                px(x, y, mix(mb_fb[(y + org) * 240 + x], hi, 9));
        else if (s->spb > 1 && st % s->spb == 0)
            for (x = CX - 2; x < CX + MB_TEETH * TW + 2; x += 2)
                px(x, y, mix(mb_fb[(y + org) * 240 + x], dk, 6));
        y_on = (int)(cy + (R + 2.0f) * sn);
        for (w = s->pins[st], t = 0; w; w >>= 1, t++) {
            int h = cs > 0.55f ? 3 : 2, hot = k == 0 && mb.playing;
            uint16_t c = hot ? ENAMEL : mix(dk, RGB(255, 250, 235), (uint32_t)(6.0f + 10.0f * cs));
            if (!(w & 1u))
                continue;
            x = CX + t * TW + 1 + off;
            y = y_on - (int)((mb_pin_hand(st, t) & 1023u) * mb.par[P_AGE] / 43000u);    /* late: still above the comb */
            if (s->tex == TEX_PIANO && t < 9) {
                rect(x + 1, y, 2, 2, c);
            } else {
                rect(x, y + 1, 4, h, dk);
                rect(x, y, 4, h, c);
            }
        }
    }
    /* the comb: long teeth low, short teeth high, out of one piece of steel screwed to the plate */
    rect(CX, 172, MB_TEETH * TW + 1, 3, RGB(74, 48, 16));
    for (t = 0; t < MB_TEETH; t++) {
        int root = 156 - t / 2, dy = 0, w = s->tex == TEX_PIANO && t < 9 ? 1 : 0;
        uint32_t since;
        uint16_t c = STEEL;
        if (mb.plucks[t] != ui.seen[t]) {
            ui.seen[t] = mb.plucks[t];
            ui.hit[t] = now | 1u;
        }
        since = now - ui.hit[t];
        if (ui.hit[t] && since < 420u) {
            c = mix(ENAMEL, STEEL, since * 16u / 420u);
            dy = since < 260u && (since / 30u & 1u) ? 1 : 0;
        }
        x = CX + t * TW;
        rect(x, root, TW, 172 - root, mix(STEEL, STEELD, 7));
        rect(x, root, TW, 1, STEEL);
        rect(x + 1, root + 4, TW - 1, 1, mix(STEEL, STEELD, 5));
        x += 1 - w;
        rect(x, TIP + 4, 5, root - TIP - 4, RGB(48, 30, 12));                 /* the dark between the teeth */
        rect(x + 1, TIP + 2 + dy, 2, 3, c);
        rect(x, TIP + 5 + dy, 4, root - TIP - 5 - dy, c);
        rect(x + 3, TIP + 5 + dy, 1, root - TIP - 5 - dy, mix(c, STEELD, 10));
        if (s->tex == TEX_HARP)          /* the second comb, an octave up */
            rect(x + 1, TIP + 1 + dy, 2, 9, c == STEEL ? BRASS : c);
    }
    if (s->tex == TEX_ZITHER) {          /* the paper roll, held on the teeth by its bar */
        rect(CX - 3, 131, MB_TEETH * TW + 6, 6, PAPER);
        rect(CX - 3, 136, MB_TEETH * TW + 6, 1, ASH);
        spot((float)(CX - 3), 134.0f, 3.0f, PAPER);
        spot((float)(CX + MB_TEETH * TW + 3), 134.0f, 3.0f, PAPER);
    }
    if (s->tex == TEX_PIANO)
        rect(CX + 9 * TW - 1, 152, 1, 20, DEEP);
    for (t = 0; t < 4; t++)
        bolt(CX + 20 + t * 40, 166 - t, t & 1);
    rect(50, 131, 3, 59, STEEL);         /* start and stop */
    rect(52, 134, 1, 56, STEELD);
    rect(53, 139, 2, 3, STEEL);
    {                                    /* engraved, a lit lower edge and then the cut: who wrote it (the name is at the top) */
        const char *by = "Music Box";
        int i;
        char b[24] = "Turn ", d[8];
        for (t = 0; t < MB_NPRESET; t++)
            for (i = 0; s->name[i] == mb_preset[t].name[i]; i++)
                if (!s->name[i]) {
                    by = mb_preset[t].by;
                    break;
                }
        if (s->turns > 1) {
            cat(b, num(d, mb.step / s->len + 1));
            cat(b, " of ");
            cat(b, num(d, s->turns));
            by = b;
        }
        text_c(CX + MB_TEETH * TW / 2 + 1, 178, &F_S, by, RGB(214, 170, 92));
        text_c(CX + MB_TEETH * TW / 2, 177, &F_S, by, RGB(40, 24, 8));
    }
    org = 0;
}

/* ------------------------------------------------------------------ the editor --- */
static int in_sel(int s)
{
    int a = mb.sel_a < mb.sel_b ? mb.sel_a : mb.sel_b, b = mb.sel_a < mb.sel_b ? mb.sel_b : mb.sel_a;
    return mb.sel_a >= 0 && s >= a && s <= b;
}
static void draw_edit(void)
{
    int r, t, every = mb.song.spb;       /* a number every beat, but not closer than every other row */
    while (every < 2)
        every += mb.song.spb;
    rect(0, 24, 240, 180, SLATE);
    for (r = -7; r <= 8; r++) {          /* the cylinder unrolled: later steps are higher, as they come round */
        int s = mb.cursor + r, y = 114 - r * 10;
        uint16_t bg;
        char b[16];
        if (s < 0 || s >= mb_steps(&mb.song))
            continue;
        bg = in_sel(s) ? RGB(24, 96, 98) : s % mb.song.spb == 0 ? RGB(64, 64, 64) : RGB(48, 48, 48);
        rect(24, y, 216, 9, bg);
        if (mb.playing && s == mb.step)
            rect(24, y + 8, 216, 1, ENAMEL);
        if (s && s % mb.song.len == 0)   /* a turn begins */
            rect(0, y + 9, 240, 1, BRASS);
        if (!r || (s % mb.song.len % every == 0 && r != 1 && r != -1))
            text_r(21, y - 4, &F_S, num(b, s % mb.song.len + 1), r ? ASH : PAPER);
        for (t = 0; t < MB_TEETH; t++) {
            int on = mb.song.pins[s] >> t & 1u, x = 24 + t * 8;
            if (on) {
                rect(x + 1, y + 2, 6, 6, RGB(120, 74, 14));
                rect(x + 1, y + 1, 6, 6, r ? BRASS : ENAMEL);
            } else {
                rect(x + 3, y + 4, 2, 2, EDGE);
            }
        }
        if (!r)
            frame(22, y - 1, 218, 11, ENAMEL);
    }
    for (t = 0; t < MB_TEETH; t++) {     /* the FM-1's own keys: key 1 is tooth 1 */
        int held = ui.keys >> t & 1u;
        rect(24 + t * 8, 186, 7, BLACK[t] ? 10 : 16, held ? ENAMEL : BLACK[t] ? DEEP : PAPER);
    }
}

static void draw_comb(void)
{
    int t;
    char b[16];
    rect(0, 24, 240, 180, SLATE);
    for (t = 0; t < MB_TEETH; t++) {
        int h = 20 + (mb.song.tune[t] - MB_NOTE_LO) * 2, on = t == mb.tooth;
        rect(12 + t * 8, 198 - h, 6, h, on ? ENAMEL : BLACK[(mb.song.tune[t] + 7) % 12] ? STEELD : STEEL);
    }
    text(12, 30, &F_L, note_name(b, mb.song.tune[mb.tooth]), ENAMEL);
    text(80, 40, &F_S, "tooth", ASH);
    text(122, 38, &F_M, num(b, mb.tooth + 1), PAPER);
}

static void draw_sound(void)
{
    int i;
    rect(0, 24, 240, 180, SLATE);
    for (i = 0; i < MB_NTEX; i++) {
        int y = 30 + i * 34, on = i == mb.song.tex;
        if (on)
            rect(6, y, 228, 33, PAPER);
        rect(12, y + 9, 14, 14, RGB(METAL[i][1][0], METAL[i][1][1], METAL[i][1][2]));
        text(34, y, &F_M, TEX[i], on ? SLATE : PAPER);
        text(34, y + 16, &F_S, TEXSUB[i], on ? RGB(88, 88, 88) : ASH);
    }
}

static void draw_keys(int y, uint32_t lit)
{
    static const uint8_t WH[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    int i, w = 0;
    for (i = 0; i < 16; i++)
        rect(9 + i * 14, y, 13, 64, lit >> WH[i] & 1u ? ENAMEL : PAPER);
    for (i = 0; i < MB_TEETH; i++) {
        if (!BLACK[i])
            w++;
        else
            rect(9 + w * 14 - 5, y, 9, 40, lit >> i & 1u ? ENAMEL : DEEP);
    }
}
static int key_note(int k) { return 53 + k + 12 * ((int)mb.par[P_OCT] - 2); }

static void draw_synth(int arp)
{
    char b[24], t[16];
    int i, x;
    rect(0, 24, 240, 180, SLATE);
    text(12, 28, &F_L, arp ? (mb.par[P_ARP] ? "Arp on" : "Arp off") : "Synth", mb.par[P_ARP] || !arp ? ENAMEL : ASH);
    if (arp)
        text_r(228, 40, &F_S, mb.par[P_LATCH] ? "LATCHED" : "SEL to latch", mb.par[P_LATCH] ? ENAMEL : ASH);
    else
        text_r(228, 40, &F_S, TEX[mb.song.tex], ASH);
    for (i = 0, x = 12, b[0] = 0; i < MB_TEETH; i++)      /* the notes held */
        if (ui.keys >> i & 1u && ui.note[i] >= 0 && x < 210)
            x = text(x, 72, &F_M, note_name(b, ui.note[i]), PAPER) + 8;
    if (x == 12) {
        b[0] = 0;
        cat(b, note_name(t, key_note(0)));
        cat(b, " to ");
        cat(b, note_name(t, key_note(MB_TEETH - 1)));
        text(12, 72, &F_M, b, ASH);
    }
    draw_keys(116, ui.keys);
}

static void draw_songs(void)
{
    int i, first = mb.slot - 3;
    char n[MB_NAME], b[16];
    if (first < 0) first = 0;
    if (first > MB_NSONG - 8) first = MB_NSONG - 8;
    rect(0, 24, 240, 180, PAPER);        /* the tune sheet in the lid */
    for (i = 0; i < 8; i++) {
        int s = first + i, y = 27 + i * 22, on = s == mb.slot;
        if (on)
            rect(4, y, 232, 22, SLATE);
        mb_song_name(s, n);
        text_r(30, y + 4, &F_S, num(b, s < MB_NPRESET ? s + 1 : s - MB_NPRESET + 1), on ? ASH : RGB(112, 112, 112));
        name_in(38, y + 2, 194, n, on ? PAPER : SLATE);
        if (mb_song_used(s) && s >= MB_NPRESET && text_w(&F_M, n) < 150)
            text_r(230, y + 4, &F_S, "yours", on ? ENAMEL : RGB(112, 112, 112));
    }
}

static void draw_link(void)
{
    static const char *const L[3] = {"USB", "BLUETOOTH MIDI", "BLUETOOTH SPEAKER"};
    int i;
    rect(0, 24, 240, 180, SLATE);
    for (i = 0; i < 3; i++) {
        text(12, 32 + i * 48, &F_S, L[i], ASH);
        text(12, 46 + i * 48, &F_M, mbp_link(i), PAPER);
        rect(12, 76 + i * 48, 216, 1, EDGE);
    }
    text(12, 180, &F_S, "SEL look  SELECT pick  REC join", ASH);
}

/* ------------------------------------------------------------------ switching on: the lid opens */
static uint32_t lid_at;
static uint8_t lid;                      /* 0 shut, 1 opening, 2 open */
void mb_ui_open(void) { lid = 2; }       /* any key opens it at once */

#ifdef MB_TEST
uint8_t lid_state(int set) { if (set >= 0) lid = (uint8_t)set; return lid; }
#endif

static uint32_t inlay(int x, int y)      /* the name, 0 .. 15 */
{
    uint32_t n;
    if ((unsigned)x >= LOGO_W || (unsigned)y >= LOGO_H)
        return 0;
    n = (uint32_t)y * LOGO_W + (uint32_t)x;
    return n & 1u ? LOGO[n >> 1] & 15u : LOGO[n >> 1] >> 4;
}
static const char VERSION[] = "v" MB_VERSION, BYLINE[] = "Made with <3 by tecgirl";
static uint32_t inlay_text(int x, int y, const char *s, int n_chars)     /* a line in the small face, 0 .. 15 */
{
    const glyph_t *g;
    int i = x / 7;                       /* the small face is 7 wide */
    uint32_t n;
    if (x < 0 || y < 0 || y >= 16 || i >= n_chars)
        return 0;
    g = &F_S.g[s[i] - 32];
    x -= i * 7 + g->x;
    y -= g->y;
    if ((unsigned)x >= g->w || (unsigned)y >= g->h)
        return 0;
    n = (uint32_t)y * g->w + (uint32_t)x;
    n = n & 1u ? F_S.px[g->at + (n >> 1)] & 15u : (uint32_t)F_S.px[g->at + (n >> 1)] >> 4;
    return n;
}
static uint16_t lid_px(int u, int v)     /* the top of the lid, 240 x 240: walnut, a line of brass, the name, a lock */
{
    uint16_t c = ring[(v * 5 + bend[u] + v * lean[u] / 64 + 90) & 255];
    int a = u < 239 - u ? u : 239 - u, b = v < 239 - v ? v : 239 - v, e = a < b ? a : b, x, y;
    uint32_t k;
    if (e < 3)
        c = mix(c, v < 120 || u < 3 ? RGB(206, 156, 104) : RGB(16, 8, 4), 6);
    if (e == 15 || e == 16)
        c = e == 15 ? RGB(236, 196, 116) : RGB(150, 104, 40);
    else if (e == 17)
        c = mix(c, RGB(16, 8, 4), 8);
    x = u - (240 - LOGO_W) / 2;
    y = v - (116 - LOGO_H / 2);
    if ((k = inlay(x - 1, y - 1)) != 0)
        c = mix(c, RGB(16, 8, 4), k * 10u / 15u);
    if ((k = inlay(x, y)) != 0)
        c = mix(c, y * 3 < LOGO_H ? RGB(250, 218, 146) : y * 3 < 2 * LOGO_H ? RGB(226, 178, 90) : RGB(188, 138, 58), k + (k >> 3));
    x = (int)sizeof VERSION - 1;
    y = (int)sizeof BYLINE - 1;
    k = v < 162 ? inlay_text(u - (240 - 7 * x) / 2, v - 144, VERSION, x) : inlay_text(u - (240 - 7 * y) / 2, v - 170, BYLINE, y);
    if (k)
        c = mix(c, RGB(226, 178, 90), k + (k >> 3));
    x = u - 120;
    y = v - 206;
    if (x * x + y * y < 82) {
        c = x * x + y * y > 60 ? RGB(130, 88, 34) : x + y < -4 ? RGB(250, 218, 146) : RGB(212, 162, 78);
        if (x * x + (y + 2) * (y + 2) < 7 || (y > -2 && y < 6 && x > -2 && x < 2))
            c = RGB(16, 8, 4);
    }
    return c;
}
/* Seen from above, hinged along the top of the screen: k, 0 shut .. 1 gone. Every place on the screen is followed back to
 * the place on the lid that covers it, over what has been drawn already */
static void lid_draw(float k)
{
    float a = 1.5f * k * k * (3.0f - 2.0f * k), s = sine(a), c = COSINE(a), D = 520.0f;
    uint32_t dark = (uint32_t)(13.0f * (1.0f - k)), lit = (uint32_t)(5.0f * s);
    int X, Y, out = 0;
    for (Y = 0; Y < 240; Y++) {
        float v = D * (float)Y / (D * c + ((float)Y - 120.0f) * s + 0.01f), z, u, du;
        if (v < 0.0f || v >= 240.0f)
            v = 240.0f;
        z = v >= 240.0f ? 240.0f * s : v * s;
        du = (D - z) / D;
        u = 120.0f - 120.0f * du;
        if (v >= 240.0f)
            out++;
        for (X = 0; X < 240; X++, u += du) {
            uint16_t *p = &mb_fb[Y * 240 + X];
            if (v < 240.0f)
                *p = mix(lid_px((int)u, (int)v), RGB(206, 156, 104), lit);
            else if (out <= (int)(13.0f * s))        /* the lid's front edge, turning into view */
                *p = mix(ring[((int)u * 2 + out * 9) & 255], out == 1 ? RGB(236, 190, 130) : RGB(150, 100, 62), out == 1 ? 10 : 7);
            else                         /* and its shadow, going */
                *p = mix(*p, RGB(8, 4, 2), dark + (out < 46 ? (uint32_t)(46 - out) * (16u - dark) / 64u : 0u));
        }
    }
}

static void page_draw(void);
void mb_ui_draw(void)
{
    page_draw();
    if (lid < 2) {
        uint32_t t;
        if (!lid) {
            lid = 1;
            lid_at = mbp_ms();
        }
        t = mbp_ms() - lid_at;
        if (t >= 3000u)
            lid = 2;
        else {
            if (!ring[0])
                walnut(0, 0);
            lid_draw(t < 1400u ? 0.0f : (float)(t - 1400u) * (1.0f / 1600.0f));
        }
    }
}
static void page_draw(void)
{
    char b[40], t[16];
    static const char *const SC[5] = {"KEEP", "MAJOR", "MINOR", "PENTA", "CHROM"};
    b[0] = 0;
    switch (mb.page) {
    case PG_EDIT:
        draw_edit();
        if (mb.song.turns > 1) {
            cat(b, "turn ");
            cat(b, num(t, mb.cursor / mb.song.len + 1));
            cat(b, " of ");
            cat(b, num(t, mb.song.turns));
            cat(b, ", ");
        } else
            cat(b, "step ");
        cat(b, num(t, mb.cursor % mb.song.len + 1));
        cat(b, "/");
        cat(b, num(t, mb.song.len));
        header(mb.rec ? "Recording" : "Pin", b);
        if (ui.btn >> MBB_SEL & 1u)
            if (mbp_ms() >= ui.msg_until)
                rect(0, 0, 240, 24, DEEP), text_c(120, 5, &F_S, "REC copy PLAY paste OCT- clear", ENAMEL);
        if (ui.btn >> MBB_SEL & 1u)
            knob_n(0, "TURNS", mb.song.turns);
        else
            knob_n(0, "LENGTH", mb.song.len);
        knob_n(1, "PER BEAT", mb.song.spb);
        knob_n(2, "TEMPO", mb.song.bpm);
        knob(3, "SHIFT", "<  >");
        break;
    case PG_COMB:
        draw_comb();
        header("Tune the comb", "");
        knob_n(0, "TOOTH", mb.tooth + 1);
        knob(1, "NOTE", NOTE[mb.song.tune[mb.tooth] % 12]);
        knob_n(2, "OCTAVE", mb.song.tune[mb.tooth] / 12 - 1);
        knob(3, "SCALE", SC[ui.scale]);
        break;
    case PG_SOUND:
        draw_sound();
        header("Texture", "");
        knob_pct(0, "DECAY", mb.par[P_DECAY]);
        knob_pct(1, "BRIGHT", mb.par[P_BRIGHT]);
        knob_pct(2, "AGE", mb.par[P_AGE]);
        knob_whirr();
        break;
    case PG_SYNTH:
        draw_synth(0);
        header(mb.song.name, "");
        knob_pct(0, "ATTACK", mb.par[P_ATTACK]);
        knob_pct(1, "DAMPER", mb.par[P_DAMP]);
        knob_pct(2, "DETUNE", mb.par[P_DETUNE]);
        knob_n(3, "OCTAVE", (int)mb.par[P_OCT] - 2);
        break;
    case PG_ARP:
        draw_synth(1);
        cat(b, num(t, mb.song.bpm));
        cat(b, " bpm");
        header(mb.song.name, b);
        knob(0, "PATTERN", PAT[mb.par[P_PATTERN]]);
        knob_n(1, "OCTAVES", mb.par[P_OCTAVES] + 1);
        knob(2, "RATE", RATES[mb.par[P_RATE]]);
        knob_pct(3, "GATE", mb.par[P_GATE]);
        break;
    case PG_SONGS:
        draw_songs();
        header("Tune sheet", mb.dirty ? "not saved" : "");
        if (ui.btn >> MBB_SEL & 1u && mbp_ms() >= ui.msg_until)
            rect(0, 0, 240, 24, DEEP), text_c(120, 5, &F_S, ui.kill == mb.slot && mbp_ms() < ui.kill_until ?
                "Delete? OCT- again" : "let go: new   OCT-: delete", ENAMEL);
        knob_n(0, "TEMPO", mb.song.bpm);
        knob_n(1, "LENGTH", mb.song.len);
        knob_n(2, "TURNS", mb.song.turns);
        knob(3, "SEL", "new");
        break;
    case PG_LINK:
        draw_link();
        header("Connections", "v" MB_VERSION);
        knob(0, "BT MIDI", mb.par[P_BLE] ? "ON" : "OFF");
        knob(1, "CLOCK", mb.par[P_CLOCK] ? "MIDI" : "OWN");
        knob(2, "MIDI OUT", mb.par[P_MIDIOUT] ? "ON" : "OFF");
        knob(3, "", "");
        break;
    default:
        draw_box();
        cat(b, num(t, mb.song.bpm));
        cat(b, mb.dirty ? " bpm *" : " bpm");
        header(mb.song.name, b);
        if (mbp_ms() < ui.knob_until) {
            knob_n(0, "TEMPO", mb.song.bpm);
            knob_n(1, "LENGTH", mb.song.len);
            knob_pct(2, "ROOM", mb.par[P_SPACE]);
            knob_whirr();
        }
    }
}

/* ------------------------------------------------------------------ the panel --- */
static void go_song(int slot)
{
    uint32_t now = mbp_ms();
    if (slot < 0 || slot >= MB_NSONG || slot == mb.slot)
        return;
    if (mb.dirty && !(ui.guard && now < ui.guard_until)) {   /* changes would go: one turn warns, the next does it */
        ui.guard = 1;
        ui.guard_until = now + 2500u;
        mb_say("Not saved.", "Turn again");
        return;
    }
    ui.guard = 0;
    mb_song_load(slot);
    if (mb.page != PG_SONGS && mb.page != PG_BOX)
        mb_say(mb.song.name, "");
}

static void save(void)
{
    int s = mb.slot;
    char t[16];
    if (s < MB_NPRESET)
        for (s = MB_NPRESET; s < MB_NSONG && mb_song_used(s); s++)
            ;
    if (s >= MB_NSONG)
        mb_say("Full:", "pick a tune of yours");
    else if (mb_song_save(s))
        mb_say("Save", "failed");
    else
        mb_say("Saved as yours", num(t, s - MB_NPRESET + 1));
}

static void delete(void)                 /* asked once, done the second time */
{
    uint32_t now = mbp_ms();
    if (mb.slot < MB_NPRESET)
        mb_say("Built in:", "it stays");
    else if (!mb_song_used(mb.slot))
        mb_say("Nothing here", "");
    else if (ui.kill != mb.slot || now >= ui.kill_until) {
        ui.kill = mb.slot;
        ui.kill_until = now + 4000u;
        mb_say("Delete?", "OCT- again");
        return;
    } else
        mb_say(mb_song_delete(mb.slot) ? "Not deleted" : "Deleted", "");
    ui.kill = 0;
}

static void set_scale(int k)             /* the comb laid out again from its lowest tooth */
{
    static const uint16_t STEPS[5] = {0, 0xAB5, 0x5AD, 0x295, 0xFFF};
    int t, n = mb.song.tune[0], lo;
    if (!k)
        return;
    lo = n;
    for (;;) {                           /* low enough that 27 teeth fit under B6 */
        for (t = 0, n = lo; t < MB_TEETH && n <= MB_NOTE_HI; n++)
            if (STEPS[k] >> ((n - lo) % 12) & 1u)
                t++;
        if (t == MB_TEETH || lo <= MB_NOTE_LO)
            break;
        lo--;
    }
    for (t = 0, n = lo; t < MB_TEETH; n++) {
        if (n > MB_NOTE_HI)
            mb.song.tune[t++] = MB_NOTE_HI;
        else if (STEPS[k] >> ((n - lo) % 12) & 1u)
            mb.song.tune[t++] = (uint8_t)n;
    }
    mb_changed();
}

static void shift(int d)                 /* the whole tune round the cylinder */
{
    int i, n = mb_steps(&mb.song);
    uint32_t f = mbp_lock(), k;
    if (d > 0) {
        k = mb.song.pins[n - 1];
        for (i = n - 1; i > 0; i--)
            mb.song.pins[i] = mb.song.pins[i - 1];
        mb.song.pins[0] = k;
    } else {
        k = mb.song.pins[0];
        for (i = 0; i < n - 1; i++)
            mb.song.pins[i] = mb.song.pins[i + 1];
        mb.song.pins[n - 1] = k;
    }
    mbp_unlock(f);
    mb_changed();
}

static void tempo(int d)
{
    int v = bound(mb.song.bpm + d, 20, 300);
    if (v != mb.song.bpm) {
        mb.song.bpm = (uint16_t)v;
        mb_changed();
    }
}
static void tune_tooth(int d)
{
    int v = bound(mb.song.tune[mb.tooth] + d, MB_NOTE_LO, MB_NOTE_HI);
    if (v != mb.song.tune[mb.tooth]) {
        mb.song.tune[mb.tooth] = (uint8_t)v;
        mb_changed();
        mb_pluck_tooth(mb.tooth, 0.7f);
    }
}
static void cursor(int d, int sel)
{
    int n = mb_steps(&mb.song);
    if (sel) {
        if (mb.sel_a < 0)
            mb.sel_a = mb.sel_b = mb.cursor;
        mb.sel_b = mb.cursor = bound(mb.cursor + d, 0, n - 1);
        ui.sel_used = 1;
    } else {
        mb.cursor = ((mb.cursor + d) % n + n) % n;
    }
}

static void turn(int e, int d)
{
    int sel = ui.btn >> MBB_SEL & 1u, pg = mb.page, i;
    static const uint8_t KP[MB_NPAGE][4] = {
        [PG_BOX] = {255, 255, P_SPACE, P_MECH}, [PG_SOUND] = {P_DECAY, P_BRIGHT, P_AGE, P_MECH},
        [PG_SYNTH] = {P_ATTACK, P_DAMP, P_DETUNE, P_OCT}, [PG_ARP] = {P_PATTERN, P_OCTAVES, P_RATE, P_GATE},
        [PG_LINK] = {P_BLE, P_CLOCK, P_MIDIOUT, 255}, [PG_EDIT] = {255, 255, 255, 255}, [PG_COMB] = {255, 255, 255, 255},
        [PG_SONGS] = {255, 255, 255, 255}};
    if (e >= MBE_K1)
        ui.knob_until = mbp_ms() + 2600u;
    if (e == MBE_PRESET || (e == MBE_SELECT && pg == PG_SONGS)) {
        go_song(mb.slot + (d > 0 ? 1 : -1));
        return;
    }
    if (e == MBE_ALGO) {
        i = (mb.song.tex + (d > 0 ? 1 : MB_NTEX - 1)) % MB_NTEX;
        mb.song.tex = (uint8_t)i;
        mb_changed();
        if (pg != PG_SOUND)
            mb_say(TEX[i], "");
        return;
    }
    if (e == MBE_SELECT) {
        if (pg == PG_EDIT)
            cursor(d, sel);
        else if (pg == PG_COMB)
            mb.tooth = bound(mb.tooth + d, 0, MB_TEETH - 1);
        else if (pg == PG_LINK)
            mbp_speaker(d > 0 ? 1 : -1);
        else if (!mb.playing) {          /* the cylinder turned by hand: it plays what goes by */
            for (i = 0; i < (d < 0 ? -d : d); i++) {
                uint32_t w;
                int t;
                mb.step = (mb.step + (d > 0 ? 1 : mb_steps(&mb.song) - 1)) % mb_steps(&mb.song);
                for (w = mb.song.pins[mb.step], t = 0; w; w >>= 1, t++)
                    if (w & 1u)
                        mb_pluck_tooth(t, 0.7f);
            }
            mb.phase = 0;
        }
        return;
    }
    e -= MBE_K1;
    if (KP[pg][e] != 255) {
        int id = KP[pg][e], fine = id == P_OCT || id == P_PATTERN || id == P_OCTAVES || id == P_RATE || pg == PG_LINK;
        mb_param(id, mb.par[id] + (fine ? (d > 0 ? 1 : -1) : d * 3));
        return;
    }
    if (pg == PG_COMB) {
        if (e == 0)
            mb.tooth = bound(mb.tooth + d, 0, MB_TEETH - 1);
        else if (e == 1)
            tune_tooth(d);
        else if (e == 2)
            tune_tooth(d > 0 ? 12 : -12);
        else {
            ui.scale = bound(ui.scale + (d > 0 ? 1 : -1), 0, 4);
            set_scale(ui.scale);
        }
    } else if (e == 0) {
        if (pg == PG_EDIT && sel) {
            ui.sel_used = 1;
            mb_set_turns(mb.song.turns + (d > 0 ? 1 : -1));
        } else if (pg == PG_EDIT)
            mb_set_len(mb.song.len + d);
        else
            tempo(d);
    } else if (e == 1) {
        if (pg == PG_EDIT) {
            mb.song.spb = (uint8_t)bound(mb.song.spb + d, 1, 12);
            mb_changed();
        } else
            mb_set_len(mb.song.len + d);
    } else if (e == 2 && pg == PG_EDIT)
        tempo(d);
    else if (e == 2 && pg == PG_SONGS)
        mb_set_turns(mb.song.turns + (d > 0 ? 1 : -1));
    else if (e == 3 && pg == PG_EDIT)
        shift(d);
}

static void press(int b)
{
    int sel = ui.btn >> MBB_SEL & 1u;
    static const uint8_t PAGE[MBB_N] = {[MBB_FX] = PG_SOUND + 1, [MBB_ENV] = PG_SYNTH + 1, [MBB_LFO] = PG_LINK + 1,
        [MBB_EDIT] = PG_EDIT + 1, [MBB_GLO] = PG_COMB + 1, [MBB_HOME] = PG_BOX + 1, [MBB_SEQ] = PG_SONGS + 1};
    if (PAGE[b]) {
        mb.page = (uint8_t)(PAGE[b] - 1);
        ui.knob_until = mbp_ms() + 2600u;     /* what the knobs do here, for a moment */
        ui.scale = 0;
        return;
    }
    if (mb.page == PG_EDIT && sel && (b == MBB_REC || b == MBB_PLAY || b == MBB_OCTDN || b == MBB_OCTUP)) {
        ui.sel_used = 1;
        if (b == MBB_REC) {
            mb_copy();
            mb_say("Phrase", "copied");
        } else if (b == MBB_PLAY) {
            mb_paste();
            mb_say("Phrase", "pasted");
        } else if (b == MBB_OCTDN) {
            mb_clear_phrase();
            mb_say("Phrase", "cleared");
        } else {
            mb.sel_a = mb.cursor / mb.song.len * mb.song.len;     /* this turn */
            mb.sel_b = mb.sel_a + mb.song.len - 1;
        }
        return;
    }
    if (mb.page == PG_SONGS && sel && b == MBB_OCTDN) {
        ui.sel_used = 1;
        delete();
        return;
    }
    switch (b) {
    case MBB_ARP:
        if (mb.page == PG_ARP || !mb.par[P_ARP])
            mb_param(P_ARP, !mb.par[P_ARP]);
        mb.page = PG_ARP;
        break;
    case MBB_PLAY:
        mb_play(!mb.playing);
        break;
    case MBB_REC:
        if (mb.page == PG_LINK)
            mbp_speaker(2);
        else {
            mb.rec = !mb.rec;
            mb_say(mb.rec ? "Recording:" : "Recording", mb.rec ? "play along" : "off");
            if (mb.rec && !mb.playing)
                mb_play(1);
        }
        break;
    case MBB_SAVE:
        save();
        break;
    case MBB_OCTDN:
    case MBB_OCTUP:
        {
            char t[24], u[8];
            mb_param(P_OCT, mb.par[P_OCT] + (b == MBB_OCTUP ? 1 : -1));
            t[0] = 0;
            cat(t, note_name(u, key_note(0)));
            cat(t, " to ");
            cat(t, note_name(u, key_note(MB_TEETH - 1)));
            mb_say("Keys:", t);
        }
        break;
    case MBB_SEL:
        ui.sel_used = 0;
        ui.sel_new = mb.page == PG_SONGS;    /* a new tune, when it is let go: held, it deletes */
        if (mb.page == PG_ARP)
            mb_param(P_LATCH, !mb.par[P_LATCH]);
        else if (mb.page == PG_LINK)
            mbp_speaker(0);
        break;
    }
}

static void key(int k, int down)
{
    int n;
    if (!down) {
        if (ui.note[k] >= 0) {
            mb_note_off(ui.note[k]);
            if (mb.par[P_MIDIOUT] && !mb.par[P_ARP])
                mbp_midi(0x80, (uint8_t)ui.note[k], 0);
        }
        ui.note[k] = -1;
        return;
    }
    if (mb.page == PG_SYNTH || mb.page == PG_ARP) {   /* a keyboard in semitones */
        n = bound(key_note(k), 0, 127);
        ui.note[k] = (int8_t)n;
        mb_note_on(n, 0.8f);
        if (mb.par[P_MIDIOUT] && !mb.par[P_ARP])
            mbp_midi(0x90, (uint8_t)n, 100);
        return;
    }
    ui.note[k] = -1;                     /* else it plucks the comb, at the note it is on a piano */
    n = bound(key_note(k), 0, 127);
    if (mb.page == PG_EDIT && !mb.rec) {
        int t, had = 0;
        for (t = 0; t < MB_TEETH; t++)
            if (mb.song.tune[t] == n && mb.song.pins[mb.cursor] >> t & 1u)
                mb_pin(mb.cursor, t, 0), had = 1;
        if (had)
            return;
        t = mb_tooth_for(n, 1);
        if (t >= 0)
            mb_pin(mb.cursor, t, 1);
        else if (n < MB_NOTE_LO || n > MB_NOTE_HI)
            mb_say("Out of range:", "C3 to B6");
        else
            mb_say("Every tooth", "is in use");
    }
    if (mb.page == PG_COMB) {            /* the tooth nearest to it */
        int t, best = 0;
        for (t = 1; t < MB_TEETH; t++) {
            int d = mb.song.tune[t] - n, e = mb.song.tune[best] - n;
            if ((d < 0 ? -d : d) < (e < 0 ? -e : e))
                best = t;
        }
        mb.tooth = best;
        n = mb.song.tune[best];
    }
    mb_key(n, 0.8f);
}

static uint32_t keys_of(uint32_t teeth)  /* the keys of these teeth's notes, where the keyboard is now */
{
    uint32_t m = 0;
    int t;
    for (t = 0; t < MB_TEETH; t++) {
        int k = mb.song.tune[t] - key_note(0);
        if (teeth >> t & 1u && k >= 0 && k < MB_TEETH)
            m |= 1u << k;
    }
    return m;
}

void mb_ui_input(uint32_t buttons, uint32_t keys, const int32_t enc[MBE_N])
{
    uint32_t up = ui.btn & ~buttons, dn = buttons & ~ui.btn, i, kd = keys & ~ui.keys, ku = ui.keys & ~keys, page_btn;
    static const uint8_t LED[MB_NPAGE] = {MBB_HOME, MBB_EDIT, MBB_GLO, MBB_FX, MBB_ENV, MBB_ARP, MBB_SEQ, MBB_LFO};
    static uint32_t lit_until, lit;
    ui.btn = buttons;
    for (i = 0; i < MBE_N; i++)
        dn |= enc[i] ? 1u << 31 : 0u;
    if (dn | kd)
        mb_ui_open();
    for (i = 0; i < MBB_N; i++)
        if (dn >> i & 1u)
            press((int)i);
    if (up >> MBB_SEL & 1u && mb.page == PG_EDIT && !ui.sel_used)
        mb.sel_a = mb.sel_b = -1;        /* SEL tapped: the phrase let go */
    if (up >> MBB_SEL & 1u && mb.page == PG_SONGS && ui.sel_new && !ui.sel_used)
        mb_song_new(), mb.page = PG_EDIT, mb_say("A new tune:", "press keys");
    for (i = 0; i < MBE_N; i++)
        if (enc[i])
            turn((int)i, enc[i]);
    for (i = 0; i < MB_TEETH; i++) {
        if (ku >> i & 1u)
            key((int)i, 0);
        if (kd >> i & 1u)
            key((int)i, 1);
    }
    ui.keys = keys;
    page_btn = 1u << LED[mb.page];
    mb.buttons_lit = page_btn | (mb.playing ? 1u << MBB_PLAY : 0u) | (mb.rec ? 1u << MBB_REC : 0u) | (mb.dirty ? 1u << MBB_SAVE : 0u) |
                     (mb.par[P_ARP] ? 1u << MBB_ARP : 0u) | (buttons & (1u << MBB_SEL));
    if (mb.lit) {
        uint32_t f = mbp_lock();
        lit = mb.lit;
        mb.lit = 0;
        mbp_unlock(f);
        lit_until = mbp_ms() + 90u;
    } else if (mbp_ms() >= lit_until)
        lit = 0;
    mb.keys_lit = keys | (mb.page == PG_EDIT ? keys_of(mb.song.pins[mb.cursor]) : mb.page == PG_SYNTH || mb.page == PG_ARP ? 0u : keys_of(lit));
}
