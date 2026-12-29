/* Music Box v3.1.1 - tunes: loading, editing, saving, and the SysEx they travel in */
#include "mb.h"
#include "mb_mem.h"

mb_state_t mb MB_POOL;
static uint32_t clip[MB_MAXLEN] MB_POOL;  /* a turn at most */
static int clip_n;
static uint8_t clip_tune[MB_TEETH];      /* the notes it was copied with: teeth can change places */

static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static const uint8_t par_max[MB_NPARAM] = {127, 127, 127, 127, 1, MB_NPAT - 1, 3, MB_NRATE - 1, 1, 127, 127, 4, 1, 1, 1, 127, 127, 127};
static const uint8_t par_def[MB_NPARAM] = {64, 64, 40, 20, 0, ARP_UP, 1, 3, 0, 100, 0, 2, 0, 0, 1, 0, 20, 50};

void mb_param(int id, int v)
{
    if (id < 0 || id >= MB_NPARAM)
        return;
    v = lim(v, 0, par_max[id]);
    if (mb.par[id] == v)
        return;
    mb.par[id] = (uint8_t)v;
    if (id == P_BLE)
        mbp_ble(v);
    if (id == P_ARP || (id == P_LATCH && !v))
        mb_all_off();
    mbp_save_params();
}

uint32_t mb_pin_hand(int step, int tooth)   /* (web/src/app.js draws the pins by the same sum) */
{
    uint32_t x = (uint32_t)(step * MB_TEETH + tooth + 1) * 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    return x & 0x3FFFFFFFu;
}

void mb_changed(void) { mb.dirty = 1; mb.rev++; }

int mb_song_ok(mb_song_t *s)
{
    int i;
    if (s->len < MB_MINLEN || s->len > MB_MAXLEN || s->tex >= MB_NTEX)
        return 0;
    s->turns = (uint8_t)lim(s->turns, 1, MB_TURNS);
    s->spb = (uint8_t)lim(s->spb, 1, 12);
    s->bpm = (uint16_t)lim(s->bpm, 20, 300);
    s->name[MB_NAME - 1] = 0;
    for (i = 0; s->name[i]; i++)
        if (s->name[i] < 32 || s->name[i] > 126)
            s->name[i] = ' ';
    for (i = 0; i < MB_TEETH; i++)
        s->tune[i] = (uint8_t)lim(s->tune[i], MB_NOTE_LO, MB_NOTE_HI);
    for (i = 0; i < MB_STEPS; i++)
        s->pins[i] = i < mb_steps(s) ? s->pins[i] & ((1u << MB_TEETH) - 1u) : 0;
    return 1;
}

#define HEAD ((int)sizeof(mb_song_t) - 4 * MB_STEPS)
uint32_t mb_song_bytes(const mb_song_t *s)   /* one turn: the same 588 bytes as 1.6 to 2.2 */
{
    int n = mb_steps(s);
    return (uint32_t)(HEAD + 4 * (n < MB_MAXLEN ? MB_MAXLEN : n));
}

int mb_song_kept(mb_song_t *s, int n)
{
    char *b = (char *)s;
    int i, one = HEAD + 4 * MB_MAXLEN, thin = MB_NAME - 24;
    if (n == one - thin) {               /* 1.5 or before: a name of 24 bytes */
        for (i = one - 1; i >= MB_NAME; i--)
            b[i] = b[i - thin];
        memset(b + 24, 0, (uint32_t)thin);
        n = one;
    }
    if (n < one || n > (int)sizeof *s)
        return 0;
    memset(b + n, 0, sizeof *s - (uint32_t)n);
    return mb_song_ok(s) && (uint32_t)n == mb_song_bytes(s);
}

static void blank(mb_song_t *s)          /* the white notes, C3 .. A6: 27 of them */
{
    static const uint8_t W[7] = {0, 2, 4, 5, 7, 9, 11};
    int i;
    memset(s, 0, sizeof *s);
    memcpy(s->name, "New Tune", 9);
    s->len = 64;
    s->turns = 1;
    s->spb = 4;
    s->bpm = 90;
    for (i = 0; i < MB_TEETH; i++)
        s->tune[i] = (uint8_t)(MB_NOTE_LO + 12 * (i / 7) + W[i % 7]);
}

static mb_song_t tmp MB_POOL;            /* (main loop only: too big for a small stack) */

static void put_on(int slot, int dirty)  /* tmp on the machine; the cylinder keeps turning */
{
    uint32_t f = mbp_lock();
    mb.song = tmp;
    if (mb.step >= mb_steps(&tmp))
        mb.step = 0;
    mb.slot = slot;
    mb.dirty = (uint8_t)dirty;
    mb.rev++;
    mbp_unlock(f);
    mb.cursor = lim(mb.cursor, 0, mb_steps(&tmp) - 1);
    mb.sel_a = mb.sel_b = -1;
}

static void name_put(char d[MB_NAME], const char *s)
{
    int i;
    memset(d, 0, MB_NAME);
    for (i = 0; i < MB_NAME - 1 && s[i]; i++)
        d[i] = s[i];
}

static int fetch(int slot, mb_song_t *s)
{
    if (slot < MB_NPRESET) {
        const mb_preset_t *p = &mb_preset[slot];
        memset(s, 0, sizeof *s);
        name_put(s->name, p->name);
        s->len = p->len;
        s->turns = p->turns;
        s->spb = p->spb;
        s->tex = p->tex;
        s->bpm = p->bpm;
        memcpy(s->tune, p->tune, MB_TEETH);
        memcpy(s->pins, p->pins, (uint32_t)mb_steps(s) * 4u);
        return 1;
    }
    return mbp_load(slot - MB_NPRESET, s) == 0 && mb_song_ok(s);
}

void mb_song_load(int slot)
{
    slot = lim(slot, 0, MB_NSONG - 1);
    if (!fetch(slot, &tmp))
        blank(&tmp);
    put_on(slot, 0);
    mb.step = 0;
    mb.phase = 0;
    mb.cursor = 0;
}

/* the names of the user tunes, read from the store once: 0 not looked at, 1 empty, 2 a tune */
static struct { uint8_t known; char name[MB_NAME]; } dir[MB_NUSER] MB_POOL;

static void look(int u)
{
    if (dir[u].known)
        return;
    dir[u].known = 1;
    if (fetch(MB_NPRESET + u, &tmp)) {
        dir[u].known = 2;
        memcpy(dir[u].name, tmp.name, MB_NAME);
    }
}

int mb_song_used(int slot)
{
    if (slot < MB_NPRESET)
        return 1;
    if (slot >= MB_NSONG)
        return 0;
    look(slot - MB_NPRESET);
    return dir[slot - MB_NPRESET].known == 2;
}

void mb_song_name(int slot, char out[MB_NAME])
{
    if (slot == mb.slot && (mb.dirty || mb_song_used(slot)))
        memcpy(out, mb.song.name, MB_NAME);
    else if (slot < MB_NPRESET) {
        name_put(out, mb_preset[slot].name);
    } else if (mb_song_used(slot))
        memcpy(out, dir[slot - MB_NPRESET].name, MB_NAME);
    else
        memcpy(out, "- empty -", 10);
}

static int keep(int u, const mb_song_t *s)
{
    int r = mbp_save(u, s);
    dir[u].known = 0;
    return r;
}

int mb_song_save(int slot)
{
    int r;
    if (slot < MB_NPRESET || slot >= MB_NSONG)
        return -1;
    r = keep(slot - MB_NPRESET, &mb.song);
    if (r == 0) {
        mb.slot = slot;
        mb.dirty = 0;
        mb.rev++;
    }
    return r;
}

int mb_song_delete(int slot)
{
    if (slot < MB_NPRESET || slot >= MB_NSONG || !mb_song_used(slot))
        return -1;
    if (mbp_erase(slot - MB_NPRESET))
        return -2;
    dir[slot - MB_NPRESET].known = 0;
    if (slot == mb.slot) {
        mb_play(0);
        mb_song_load(slot);
    }
    return 0;
}

void mb_songs_look(void)
{
    int i;
    for (i = 0; i < MB_NUSER; i++)
        dir[i].known = 0;
}

void mb_song_new(void)
{
    int s = MB_NPRESET;
    while (s < MB_NSONG && mb_song_used(s))
        s++;
    if (s == MB_NSONG)
        s = 0;                           /* no room: the tune can be made, but SAVE will ask for a place */
    blank(&tmp);
    put_on(s, 1);
    mb.step = mb.cursor = 0;
}

int mb_tooth_for(int note, int make)
{
    uint32_t used = 0, f;
    int i, t, best = -1, from, to;
    for (t = 0; t < MB_TEETH; t++)
        if (mb.song.tune[t] == note)
            return t;
    if (!make || note < MB_NOTE_LO || note > MB_NOTE_HI)
        return -1;
    for (i = 0; i < mb_steps(&mb.song); i++)
        used |= mb.song.pins[i];
    for (t = 0; t < MB_TEETH; t++)       /* the free tooth nearest in pitch */
        if (!(used >> t & 1u)) {
            int d = mb.song.tune[t] - note, e = best < 0 ? 999 : mb.song.tune[best] - note;
            if ((d < 0 ? -d : d) < (e < 0 ? -e : e))
                best = t;
        }
    if (best < 0)
        return -1;
    /* it goes where its new note belongs, low to high, and the teeth between move over by one, their pins with them */
    from = to = best;
    while (to < MB_TEETH - 1 && mb.song.tune[to + 1] < note)
        to++;
    while (to > 0 && to <= from && mb.song.tune[to - 1] > note)
        to--;
    f = mbp_lock();
    for (t = from; t != to; t += to > from ? 1 : -1) {
        int n = to > from ? t + 1 : t - 1, lo = n < t ? n : t;
        mb.song.tune[t] = mb.song.tune[n];
        for (i = 0; i < MB_STEPS; i++) {
            uint32_t w = mb.song.pins[i], two = (w >> lo ^ w >> (lo + 1)) & 1u;
            mb.song.pins[i] = w ^ (two << lo | two << (lo + 1));
        }
    }
    mb.song.tune[to] = (uint8_t)note;
    mb_changed();
    mbp_unlock(f);
    return to;
}

void mb_pin(int step, int tooth, int on)
{
    uint32_t f, b;
    if (step < 0 || step >= mb_steps(&mb.song) || tooth < 0 || tooth >= MB_TEETH)
        return;
    b = 1u << tooth;
    f = mbp_lock();
    mb.song.pins[step] = on ? mb.song.pins[step] | b : mb.song.pins[step] & ~b;
    mbp_unlock(f);
    mb_changed();
}

/* shorter: what falls off the end is kept underneath, so growing back brings it back until the tune is saved. The tune runs
 * on from one turn into the next, whatever the steps of a turn are */
static void resize(int len, int turns)
{
    uint32_t f;
    int n = len * turns;
    if (len == mb.song.len && turns == mb.song.turns)
        return;
    f = mbp_lock();
    mb.song.len = (uint8_t)len;
    mb.song.turns = (uint8_t)turns;
    if (mb.step >= n)
        mb.step = 0;
    mbp_unlock(f);
    mb.cursor = lim(mb.cursor, 0, n - 1);
    if (mb.sel_a >= n || mb.sel_b >= n)
        mb.sel_a = mb.sel_b = -1;
    mb_changed();
}
void mb_set_len(int n) { resize(lim(n, MB_MINLEN, MB_MAXLEN), mb.song.turns); }
void mb_set_turns(int n) { resize(mb.song.len, lim(n, 1, MB_TURNS)); }

static void phrase(int *a, int *b)       /* the selection, else the step under the cursor */
{
    *a = mb.sel_a < 0 ? mb.cursor : mb.sel_a < mb.sel_b ? mb.sel_a : mb.sel_b;
    *b = mb.sel_a < 0 ? mb.cursor : mb.sel_a < mb.sel_b ? mb.sel_b : mb.sel_a;
}

void mb_copy(void)
{
    int a, b;
    phrase(&a, &b);
    clip_n = lim(b - a + 1, 1, MB_MAXLEN);
    memcpy(clip, mb.song.pins + a, (uint32_t)clip_n * 4u);
    memcpy(clip_tune, mb.song.tune, MB_TEETH);
}

void mb_paste(void)                      /* over what is there, from the cursor; then the cursor after it */
{
    int i, t, u;
    uint32_t f = mbp_lock();
    if (!clip_n) {
        mbp_unlock(f);
        return;
    }
    for (i = 0; i < clip_n && mb.cursor + i < mb_steps(&mb.song); i++)
        mb.song.pins[mb.cursor + i] = 0;
    for (i = 0; i < clip_n && mb.cursor + i < mb_steps(&mb.song); i++)
        for (t = 0; t < MB_TEETH; t++)   /* by note, not by tooth */
            if (clip[i] >> t & 1u && (u = mb_tooth_for(clip_tune[t], 1)) >= 0)
                mb.song.pins[mb.cursor + i] |= 1u << u;
    mbp_unlock(f);
    mb.cursor = (mb.cursor + i) % mb_steps(&mb.song);
    mb.sel_a = mb.sel_b = -1;
    mb_changed();
}

void mb_clear_phrase(void)
{
    int a, b;
    phrase(&a, &b);
    for (; a <= b; a++)
        mb.song.pins[a] = 0;
    mb_changed();
}

void mb_init(void)
{
    int i;
    for (i = 0; i < MB_NPARAM; i++)
        mb.par[i] = mb.par[i] <= par_max[i] ? mb.par[i] : par_def[i];
    mb.sel_a = mb.sel_b = -1;
    mb_dsp_init();
    mb_song_load(0);
}

/* ------------------------------------------------------------------ SysEx ---
 * 7D 4D 42 cmd ...   (7D: the non-commercial ID; "MB")
 *   01 slot                  send me a tune          -> 02
 *   02 slot  tune  sum       a tune: slot 7F is the machine, 0.. a user slot (saved at once)   -> 03
 *   03 slot code             done (0) or why not (1 not a tune, 2 not saved)
 *   04                       how are you?            -> 05
 *   05 slot dirty playing version(3 ASCII) nparam params ...
 *   06 id value              a setting               07 play 0/1       08 slot   load a tune (any slot)
 *   09 step tooth on         one pin                 0A tooth velocity   pluck
 *   0F slot                  delete a user slot      -> 03 (0 gone, 2 not)
 *   0E lo hi tooth on        one pin, at step lo + 128 hi
 * a tune of more than one turn is longer than an FM-1 takes at once, so a cable carries its message in parts (0B and 0D):
 *   0B k n  bytes            part k of n of a message from its 7D on   -> 0C k (0 go on, 1 start again); after the last, what it says
 *   0D slot k                send me part k of a tune  -> 0B            (01 for a long tune: the same as 0D slot 0)
 * tune: format 2, len, steps a beat, texture, tempo (lo, hi), 40 of name (format 1, still read: 24), 27 notes, then 4 x 7 bits a step;
 *       format 3, when it has more than one turn: the same with the turns after the notes, and all their steps */
uint32_t mb_song_pack(const mb_song_t *s, int slot, uint8_t *o)
{
    uint32_t i, k, n = 0, steps = (uint32_t)mb_steps(s);
    uint8_t sum = 0;
    o[n++] = 0x7D; o[n++] = 0x4D; o[n++] = 0x42; o[n++] = 2; o[n++] = (uint8_t)(slot & 0x7F);
    o[n++] = s->turns > 1 ? 3 : 2; o[n++] = (uint8_t)(s->len - 1); o[n++] = s->spb; o[n++] = s->tex;
    o[n++] = s->bpm & 0x7F; o[n++] = (uint8_t)(s->bpm >> 7);
    for (i = 0; i < MB_NAME; i++)
        o[n++] = s->name[i] & 0x7F;
    for (i = 0; i < MB_TEETH; i++)
        o[n++] = s->tune[i] & 0x7F;
    if (s->turns > 1)
        o[n++] = s->turns;
    for (i = 0; i < steps; i++)
        for (k = 0; k < 4u; k++)
            o[n++] = (s->pins[i] >> (7u * k)) & 0x7F;
    for (i = 5; i < n; i++)
        sum = (uint8_t)(sum + o[i]);
    o[n++] = sum & 0x7F;
    return n;
}

static int unpack(const uint8_t *p, uint32_t n, mb_song_t *s)   /* p: from the format byte */
{
    uint32_t i, k, len, nm, hdr, turns = 1;
    uint8_t sum = 0;
    if (n < 6u || p[0] < 1 || p[0] > 3)
        return 0;
    nm = p[0] == 1 ? 24u : MB_NAME;
    hdr = 6u + nm + MB_TEETH;
    if (p[0] == 3) {
        if (n <= hdr || p[hdr] < 1 || p[hdr] > MB_TURNS)
            return 0;
        turns = p[hdr++];
    }
    len = p[1] + 1u;
    if (n != hdr + 4u * len * turns + 1u)
        return 0;
    for (i = 0; i < n - 1u; i++)
        sum = (uint8_t)(sum + p[i]);
    if ((sum & 0x7F) != p[n - 1u])
        return 0;
    memset(s, 0, sizeof *s);
    s->len = (uint8_t)len;
    s->turns = (uint8_t)turns;
    s->spb = p[2];
    s->tex = p[3];
    s->bpm = (uint16_t)(p[4] | p[5] << 7);
    memcpy(s->name, p + 6, nm);
    memcpy(s->tune, p + 6 + nm, MB_TEETH);
    for (i = 0; i < len * turns; i++)
        for (k = 0; k < 4u; k++)
            s->pins[i] |= (uint32_t)p[hdr + 4u * i + k] << (7u * k);
    return mb_song_ok(s);
}

/* a whole message, on its way out or coming in: one or the other */
#define PART 480u
static uint8_t wire[MB_WIRE] MB_POOL;
static uint32_t wire_n, got;             /* its bytes; the parts that have come in */

static void send_part(uint32_t k)
{
    static uint8_t o[6 + PART] = {0x7D, 0x4D, 0x42, 11};
    uint32_t n = wire_n > k * PART ? wire_n - k * PART : 0;
    if (!n)
        return;
    n = n > PART ? PART : n;
    o[4] = (uint8_t)k;
    o[5] = (uint8_t)((wire_n + PART - 1u) / PART);
    memcpy(o + 6, wire + k * PART, n);
    mbp_sysex(o, 6u + n);
}

static void send_song(int slot, uint32_t part, int parts)    /* parts: in parts however short it is */
{
    if (!part || !parts) {
        const mb_song_t *s = slot == 0x7F ? &mb.song : &tmp;
        got = 0;
        if (slot != 0x7F && (slot >= MB_NUSER || !fetch(MB_NPRESET + slot, &tmp))) {
            const uint8_t r[6] = {0x7D, 0x4D, 0x42, 3, (uint8_t)slot, 1};
            wire_n = 0;
            mbp_sysex(r, 6);
            return;
        }
        wire_n = mb_song_pack(s, slot, wire);
        if (!parts && s->turns == 1) {
            mbp_sysex(wire, wire_n);
            return;
        }
    }
    send_part(part);
}

int mb_sysex(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    if (n < 4u || p[0] != 0x7D || p[1] != 0x4D || p[2] != 0x42)
        return 0;
    for (i = 3; i < n; i++)
        if (p[i] & 0x80)
            return 1;
    switch (p[3]) {
    case 1:
        if (n >= 5u)
            send_song(p[4], 0, 0);
        break;
    case 2: {
        uint8_t r[6] = {0x7D, 0x4D, 0x42, 3, 0, 0};
        if (n < 6u)
            break;
        r[4] = p[4];
        if (!unpack(p + 5, n - 5u, &tmp) || (p[4] >= MB_NUSER && p[4] != 0x7F))
            r[5] = 1;
        else if (p[4] == 0x7F)
            put_on(mb.slot, 1);
        else if (keep(p[4], &tmp))
            r[5] = 2;
        else
            put_on(MB_NPRESET + p[4], 0);
        mbp_sysex(r, 6);
        break;
    }
    case 4: {
        uint8_t r[11 + MB_NPARAM] = {0x7D, 0x4D, 0x42, 5};
        r[4] = (uint8_t)mb.slot;
        r[5] = mb.dirty;
        r[6] = mb.playing;
        r[7] = (uint8_t)MB_VERSION[0];
        r[8] = (uint8_t)MB_VERSION[2];
        r[9] = (uint8_t)MB_VERSION[4];
        r[10] = MB_NPARAM;
        memcpy(r + 11, mb.par, MB_NPARAM);
        mbp_sysex(r, sizeof r);
        break;
    }
    case 6:
        if (n >= 6u)
            mb_param(p[4], p[5]);
        break;
    case 7:
        if (n >= 5u)
            mb_play(p[4]);
        break;
    case 8:
        if (n >= 5u)
            mb_song_load(p[4]);
        break;
    case 9:
        if (n >= 7u)
            mb_pin(p[4], p[5], p[6]);
        break;
    case 11: {
        uint8_t r[6] = {0x7D, 0x4D, 0x42, 12, 0, 0};
        uint32_t k;
        if (n < 7u)
            break;
        k = r[4] = p[4];
        if (!k)
            got = wire_n = 0;
        if (k != got || p[5] <= k || wire_n + n - 6u > sizeof wire || p == wire) {
            got = 0xFF;                  /* (until a first part comes) */
            r[5] = 1;
            mbp_sysex(r, 6);
            break;
        }
        memcpy(wire + wire_n, p + 6, n - 6u);
        wire_n += n - 6u;
        got++;
        if (got < p[5])
            mbp_sysex(r, 6);
        else {
            got = 0xFF;
            if (wire_n > 4u && wire[3] != 11)
                mb_sysex(wire, wire_n);
        }
        break;
    }
    case 13:
        if (n >= 6u)
            send_song(p[4], p[5], 1);
        break;
    case 15: {
        uint8_t r[6] = {0x7D, 0x4D, 0x42, 3, 0, 0};
        if (n < 5u)
            break;
        r[4] = p[4];
        r[5] = p[4] >= MB_NUSER || mb_song_delete(MB_NPRESET + p[4]) ? 2 : 0;
        mbp_sysex(r, 6);
        break;
    }
    case 14:
        if (n >= 8u)
            mb_pin(p[4] | p[5] << 7, p[6], p[7]);
        break;
    case 10:
        if (n >= 6u && p[4] < MB_TEETH)
            mb_pluck_tooth(p[4], (float)p[5] / 127.0f);
        break;
    }
    return 1;
}
