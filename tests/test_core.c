/* Music Box v3.1.1 - the core, tested where it runs fastest: sounds measured, tunes round-tripped, the panel played */
#include "../web/glue.c"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static int fails;
#define OK(c, ...) do { int o_ = (c); if (!o_) fails++; printf("%s ", o_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); puts(""); } while (0)
static float buf[44100 * 40], bufr[44100 * 40];
static void run(int n) { int d = 0; while (d < n) { int m = n - d > 256 ? 256 : n - d; w_render((uint32_t)m); memcpy(buf + d, L, (size_t)m * 4); memcpy(bufr + d, R, (size_t)m * 4); d += m; now += 6; } }
static double goertz(const float *x, int n, double f) { double c = 2 * cos(2 * M_PI * f / 44100), a = 0, b = 0; for (int i = 0; i < n; i++) { double w = 0.5 - 0.5 * cos(2 * M_PI * i / n), y = x[i] * w + c * a - b; b = a; a = y; } return sqrt(a * a + b * b - c * a * b) * 4 / n; }
static double pitch(const float *x, int n, double f) { double best = 0, at = 0; for (double c = -60; c <= 60; c += 1) { double g = goertz(x, n, f * pow(2, c / 1200)); if (g > best) { best = g; at = c; } } return at; }
static double peak(int n) { double p = 0; for (int i = 0; i < n; i++) p = fmax(p, fabs(buf[i])); return p; }
static void quiet(void) { mb_panic(); memset(mb.par, 255, sizeof mb.par); mb.page = PG_BOX; mb.rec = 0; mb_init(); mb_param(P_MECH, 0); mb_param(P_AGE, 0); }
static void tap(int b) { w_btn(1u << b); w_input(now += 20); w_btn(0); w_input(now += 20); }
static void shot(const char *f) { w_draw(); FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 240 255\n"); for (int i = 0; i < 57600; i++) { uint16_t c = mb_fb[i]; uint8_t p[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)((c >> 5 & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, o); } fclose(o); }
int main(void)
{
    char f[64];
    w_init();
    mb_param(P_SPACE, 0); mb_param(P_MECH, 0);
    for (int x = 0; x < MB_NTEX; x++) {          /* every texture in tune across the range, no clicks, no NaN */
        double worst = 0, lo = 9, hi = 0;
        for (int n = MB_NOTE_LO; n <= MB_NOTE_HI; n += 1) {
            quiet(); mb_param(P_SPACE, 0); mb_param(P_MECH, 0); mb.song.tex = (uint8_t)x; mb.song.tune[20] = (uint8_t)n;
            mb_pluck_tooth(20, 0.8f); run(22050);
            double c = pitch(buf + 2205, 16000, 440 * pow(2, (n - 69) / 12.0)), p = peak(22050);
            if (fabs(c) > fabs(worst)) worst = c;
            lo = fmin(lo, p); hi = fmax(hi, p);
        }
        OK(fabs(worst) <= 5, "texture %d: C3..B6 within %.0f cents, peaks %.2f..%.2f", x, worst, lo, hi);
        OK(lo > 0.05 && hi < 0.9, "texture %d levels", x);
    }
    for (int g = 0; g < MB_NPRESET; g++) {       /* the mandolin plucks each pin once: nothing is added */
        quiet(); mb_song_load(g); mb.song.tex = TEX_MANDOLIN; mb_param(P_MECH, 0); mb_param(P_AGE, 0); uint32_t a = 0, b = 0, pins = 0; for (int t = 0; t < 27; t++) a += mb.plucks[t];
        mb_play(1); for (int s = 0; s < 44100 * 20 / 32; s++) { int st = s ? mb.step : -1; w_render(32); if (mb.step != st) pins += (uint32_t)__builtin_popcount(mb.song.pins[mb.step]); }
        for (int t = 0; t < 27; t++) b += mb.plucks[t];
        OK(pins > 20 && b - a == pins, "mandolin, %s: %u pins, %u plucks", mb.song.name, pins, b - a);
    }
    for (int i = 0; i < MB_NPRESET; i++) {       /* every preset plays, stays under full scale, and turns at its tempo */
        quiet(); mb_param(P_SPACE, 40); mb_song_load(i); mb_play(1);
        int n = 44100 * 30; run(n);
        double p = peak(n), e = 0; for (int k = 0; k < n; k++) e += buf[k] * buf[k];
        double want = fmod(30.0 * mb.song.bpm * mb.song.spb / 60, mb.song.len), got = mb.step + mb.phase / 4294967296.0, d = fabs(want - got);
        if (d > mb.song.len / 2.0) d = mb.song.len - d;
        OK(p < 0.95 && p > 0.1, "%s peak %.2f rms %.3f", mb.song.name, p, sqrt(e / n));
        OK(d < 0.1, "  30 s of turning: %.3f steps, expected %.3f", got, want);
        sprintf(f, "/tmp/mb/box%d.ppm", i); shot(f);
    }
    /* age: fixed in the metal (the same at every turn), a turn as long as ever, and nothing at 0 */
    { static int at[3][4000]; int n[3] = {0}, long_[3] = {0};
      for (int a = 0; a < 2; a++) { quiet(); mb_song_load(3); mb.song.tex = TEX_COMB; mb_param(P_AGE, a ? 127 : 0); mb_play(1); uint32_t was[27]; memcpy(was, (void *)mb.plucks, sizeof was); int turn = 0, start = 0, last = 0, s = 0; n[0] = n[1] = n[2] = 0;
        while (turn < 3) { w_render(32); s += 32; if (mb.step < last) { long_[turn] = s - start; start = s; turn++; } last = mb.step; if (turn > 2) break; for (int t = 0; t < 27; t++) if (mb.plucks[t] != was[t]) { was[t] = mb.plucks[t]; if (n[turn] < 4000) at[turn][n[turn]++] = (s - start) * 32 + t; } }
        int worst = 0; for (int i = 0; i < n[1] && i < n[2]; i++) worst = abs(at[1][i] / 32 - at[2][i] / 32) > worst ? abs(at[1][i] / 32 - at[2][i] / 32) : worst;
        double want = mb.song.len * 60.0 * 44100 / (mb.song.bpm * mb.song.spb), step = want / mb.song.len, off = 0; for (int i = 0; i < n[1]; i++) { double x = fmod(at[1][i] / 32, step); off = fmax(off, x > step / 2 ? step - x : x); }
        OK(n[1] == n[2] && worst <= 64, "age %d: turns 2 and 3 the same to %.1f ms (%d pins)", a * 100, worst / 44.1, n[1]); OK(fabs(long_[1] / want - 1) < 0.001, "  a turn lasts %.3f s of %.3f", long_[1] / 44100.0, want / 44100); OK(a ? off > 400 : off < 70, "  furthest from the grid %.1f ms", off / 44.1); } }
    for (int i = 0; i < MB_NPRESET; i++) { quiet(); mb_param(P_AGE, 127); mb_param(P_SPACE, 40); mb_param(P_MIDIOUT, 1); md_n = 0; mb_song_load(i); mb_play(1); int on = 0; double p = 0; for (int k = 0; k < 40; k++) { run(11025); p = fmax(p, peak(11025)); for (uint32_t j = 0; j < md_n; j += 3) on += md[j] == 0x90 ? 1 : -1; md_n = 0; } mb_play(0); for (uint32_t j = 0; j < md_n; j += 3) on += md[j] == 0x90 ? 1 : -1; OK(p < 0.95 && !on, "%s aged: peak %.2f, no note left on", mb.song.name, p); }
    /* length moves the wheel, a shorter tune keeps what fell off until saved */
    quiet(); mb_song_load(1); { uint32_t was = mb.song.pins[100]; mb_set_len(5); OK(mb.song.len == 20, "length stops at 20"); mb_set_len(500); OK(mb.song.len == 128 && mb.song.pins[100] == was, "and at 128, the pins still there"); }
    /* long names, and what 1.5 stored and sent */
    { static mb_song_t a, b; mb_song_load(3); a = mb.song; strcpy(a.name, "An Exceptionally Long Name, 39 In Total"); uint32_t n = mb_song_pack(&a, 0x7F, in); w_sysex(n); OK(strlen(a.name) == 39 && !strcmp(mb.song.name, a.name), "a name of 39 characters arrives whole");
      b = mb.song; memset(b.name, 0, 40); strcpy(b.name, "Old Friend"); a = b; b.turns = 0; memmove((char *)&b + 24, (char *)&b + 40, 588 - 40); memset((char *)&b + 572, 0xA5, sizeof b - 572); OK(mb_song_kept(&b, 572) && !memcmp(&a, &b, sizeof a), "a tune stored by 1.5 opens");
      b = a; b.turns = 0; memset((char *)&b + 588, 0xA5, sizeof b - 588); OK(mb_song_kept(&b, 588) && !memcmp(&a, &b, sizeof a), "a tune stored by 1.6 to 2.2 opens"); OK(mb_song_bytes(&a) == 588, "and is still stored in 588 bytes"); b = a; OK(!mb_song_kept(&b, 600) && !mb_song_kept(&b, -1), "nothing else does");
      n = mb_song_pack(&a, 0x7F, in); memmove(in + 5 + 30, in + 5 + 46, n - 51); n -= 16; in[5] = 1; in[n - 1] = (in[n - 1] + 127) & 127; w_sysex(n); OK(!memcmp(&a, &mb.song, sizeof a), "and one sent by 1.5"); }
    /* SysEx round trip, and damage refused */
    for (int i = 0; i < MB_NPRESET; i++) {
        static mb_song_t a; mb_song_load(i); if (mb.song.turns > 1) continue;    /* long ones go in parts: below */ a = mb.song; uint8_t *p = w_pack(-1); uint32_t n = p[0] | (uint32_t)p[1] << 8; static uint8_t c[700]; memcpy(c, p + 2, n);
        int clean = n <= 640; for (uint32_t k = 0; k < n; k++) clean &= c[k] < 128;
        mb_song_load((i + 1) % MB_NPRESET); sx_n = 0; memcpy(in, c, n); w_sysex(n);
        OK(clean && !memcmp(&a, &mb.song, sizeof a) && sx[6] == 0, "SysEx %s: %u bytes, back the same", a.name, n);
        mb_song_load(3); static mb_song_t b; b = mb.song; in[60] ^= 1; sx_n = 0; w_sysex(n);
        OK(sx[6] == 1 && !memcmp(&b, &mb.song, sizeof b), "  damaged: refused, nothing changed");
        in[60] ^= 1; for (uint32_t k = 5; k < n; k++) { sx_n = 0; w_sysex(k); } OK(!memcmp(&b, &mb.song, sizeof b), "  cut short anywhere: refused");
    }
    srand(1); for (int i = 0; i < 300000; i++) { int n = rand() % 700; in[0] = 0x7D; in[1] = 0x4D; in[2] = 0x42; for (int k = 3; k < n; k++) in[k] = rand() & 127; in[3] = (uint8_t)(rand() % 12); sx_n = 0; w_sysex((uint32_t)n); if (!mb_song_ok(&mb.song)) { OK(0, "fuzz broke the tune"); break; } } OK(1, "300000 random frames");
    /* the panel: a new tune, pinned by keys, copied, pasted, tuned, saved, found again */
    memset(w_user, 0, sizeof w_user);
    quiet(); tap(MBB_SEQ); shot("/tmp/mb/songs.ppm"); tap(MBB_SEL); OK(mb.page == PG_EDIT && mb.slot == MB_NPRESET && !mb.song.pins[0], "SEQ, SEL: a new tune in the first empty place");
    w_keys(1u << 3 | 1u << 7); w_input(now += 20); w_keys(0); w_input(now += 20); { int a = mb_tooth_for(56, 0), b = mb_tooth_for(60, 0); OK(a >= 0 && b >= 0 && mb.song.pins[0] == (1u << a | 1u << b), "keys 4 and 8 pin G#3 and C4"); }
    w_keys(1u << 3); w_input(now += 20); w_keys(0); w_input(now += 20); OK(mb.song.pins[0] == 1u << mb_tooth_for(60, 0), "the key again takes the pin out");
    w_enc(MBE_SELECT, 1); w_input(now += 20); w_keys(1u << 9); w_input(now += 20); w_keys(0); w_input(now += 20); w_enc(MBE_SELECT, -1); w_input(now += 20);
    w_btn(1u << MBB_SEL); w_input(now += 20); w_enc(MBE_SELECT, 1); w_input(now += 20); w_btn(1u << MBB_SEL | 1u << MBB_REC); w_input(now += 20); shot("/tmp/mb/edit_sel.ppm"); w_btn(0); w_input(now += 20);
    w_enc(MBE_SELECT, 3); w_input(now += 20); w_btn(1u << MBB_SEL); w_input(now += 20); w_btn(1u << MBB_SEL | 1u << MBB_PLAY); w_input(now += 20); w_btn(0); w_input(now += 20);
    OK(mb.song.pins[4] == 1u << mb_tooth_for(60, 0) && mb.song.pins[5] == 1u << mb_tooth_for(62, 0) && !mb.playing, "a phrase copied and pasted at step 5");
    tap(MBB_GLO); w_enc(MBE_SELECT, 7); w_input(now += 20); { int n = mb.song.tune[mb.tooth]; w_enc(MBE_K2, 1); w_input(now += 20); OK(mb.song.tune[mb.tooth] == n + 1, "tooth %d up a semitone to %d", mb.tooth + 1, n + 1); } shot("/tmp/mb/comb.ppm");
    tap(MBB_SAVE); OK(!mb.dirty && w_user[0].len == 64, "SAVE keeps it"); mb_song_load(0); mb_song_load(MB_NPRESET); OK(mb.song.pins[4] == 1u << 7, "and it loads");
    w_enc(MBE_PRESET, 1); mb_pin(0, 1, 1); w_input(now += 20); OK(mb.slot == MB_NPRESET, "unsaved: the first turn of PRESET only warns"); w_enc(MBE_PRESET, 1); w_input(now += 20); OK(mb.slot == MB_NPRESET + 1, "the second goes");
    /* the arpeggiator: tempo, range, no hanging notes, MIDI on and off paired */
    quiet(); mb_param(P_MIDIOUT, 1); mb_param(P_MECH, 0); tap(MBB_ARP); OK(mb.par[P_ARP] && mb.page == PG_ARP, "ARP turns it on"); mb.song.bpm = 120; mb_param(P_RATE, 3); md_n = 0; mb_note_on(60, 1); mb_note_on(64, 1); mb_note_on(67, 1);
    w_keys(1u | 1u << 4 | 1u << 7); w_input(now += 20); shot("/tmp/mb/arp.ppm"); md_n = 0; run(44100 * 2); { int on = 0; for (uint32_t i = 0; i < md_n; i += 3) on += md[i] == 0x90; OK(on >= 15 && on <= 17, "sixteenths at 120: %d notes in 2 s", on); }
    w_keys(0); w_input(now += 20); mb_note_off(60); mb_note_off(64); mb_note_off(67); run(44100); { int c[128] = {0}, bad = 0; for (uint32_t i = 0; i < md_n; i += 3) c[md[i + 1]] += md[i] == 0x90 ? 1 : -1; for (int i = 0; i < 128; i++) bad |= c[i]; OK(!bad, "every note on has its off"); } md_n = 0; run(44100); OK(md_n == 0, "silent once the keys are up");
    for (int pat = 0; pat < MB_NPAT; pat++) { quiet(); mb_param(P_ARP, 1); mb_param(P_MIDIOUT, 1); mb_param(P_PATTERN, pat); mb_param(P_OCTAVES, 1); mb_note_on(64, 1); mb_note_on(60, 1); md_n = 0; run(44100 * 2); printf("     pattern %d:", pat); for (uint32_t i = 0, k = 0; i < md_n && k < 10; i += 3) if (md[i] == 0x90) printf(" %d", md[i + 1]), k++; puts(""); }
    /* a tune out over MIDI: paired */
    quiet(); mb_param(P_ARP, 0); mb_param(P_MIDIOUT, 1); md_n = 0; mb_play(1); run(44100 * 5); mb_play(0); { int c = 0, on = 0; for (uint32_t i = 0; i < md_n; i += 3) c += md[i] == 0x90 ? on++, 1 : -1; OK(!c && on > 10, "the cylinder over MIDI: %d notes, all let go", on); }
    /* MIDI clock: 100 bpm sent, the cylinder keeps its place */
    quiet(); mb_param(P_MIDIOUT, 0); mb_param(P_CLOCK, 1); mb_midi_in(0xFA, 0, 0); { int s = 0; double next = 0; int turns = 0, last = 0; for (int b = 0; b < 44100 * 20 / 64; b++) { while (s >= next) { mb_midi_in(0xF8, 0, 0); next += 44100 * 60.0 / 100 / 24; } w_render(64); s += 64; if (mb.step < last) turns++; last = mb.step; } double got = turns * mb.song.len + mb.step + mb.phase / 4294967296.0, want = 20 * 100 / 60.0 * mb.song.spb; OK(fabs(got - want) < 0.75 && abs(mb.song.bpm - 100) <= 1, "MIDI clock at 100: %d bpm, %.2f steps for %.2f", mb.song.bpm, got, want); mb_midi_in(0xFC, 0, 0); OK(!mb.playing, "and Stop stops"); } mb_param(P_CLOCK, 0);
    /* recording: a note no tooth has retunes a spare one */
    quiet(); mb_song_new(); mb_play(1); mb.rec = 1; run(1000); mb_note_on(61, 1); run(1000); { int t; for (t = 0; t < 27 && mb.song.tune[t] != 61; t++); int s = -1; for (int i = 0; i < 64; i++) if (t < 27 && mb.song.pins[i] >> t & 1) s = i; OK(t < 27 && s >= 0, "recorded C#4 on tooth %d at step %d", t + 1, s); } mb.rec = 0;
    /* turns: 7 of 128, played through in order, round again, kept, sent, and edited */
    { quiet(); mb_song_new(); mb_param(P_MECH, 0); mb_param(P_AGE, 0); mb_set_len(128); mb_set_turns(9); OK(mb.song.turns == 7 && mb_steps(&mb.song) == 896, "seven turns, 896 steps"); mb.song.bpm = 300; mb.song.spb = 12;
      for (int i = 0; i < 896; i++) mb_pin(i, i % 27, 1); mb_play(1); int last = -1, bad = 0, seen = 0, round = 0; uint32_t was[27]; memcpy(was, (void *)mb.plucks, sizeof was);
      for (int i = 0; i < 44100 * 32 && round < 2; i++) { w_render(32); if (mb.step != last) { if (last >= 0 && mb.step != (last + 1) % 896) bad++; if (mb.step == 0) round++; last = mb.step; seen++; for (int t = 0; t < 27; t++) { if ((mb.plucks[t] != was[t]) != (t == last % 27)) bad++; was[t] = mb.plucks[t]; } } }
      OK(round == 2 && seen == 897 && !bad, "every step of every turn once, in order, then round again: %d steps, %d wrong", seen, bad); mb_play(0);
      strcpy(mb.song.name, "Seven Turns"); static mb_song_t a, b; a = mb.song; OK(sizeof a <= 3840 && mb_song_bytes(&a) == sizeof a, "%u bytes: it fits an FM-1's place", (unsigned)sizeof a); OK(!mb_song_save(MB_NPRESET + 5), "saved"); mb_song_load(0); OK(mb.song.turns == 5 && mb_steps(&mb.song) == 540 && mb.song.pins[539 - 1], "a preset can have several turns"); mb_song_load(MB_NPRESET + 5); OK(!memcmp(&a, &mb.song, sizeof a), "and it comes back whole");
      b = a; b.turns = 3; mb_song_ok(&b); { static mb_song_t c; c = b; memset((char *)&c + mb_song_bytes(&b), 0x5A, sizeof c - mb_song_bytes(&b)); OK(mb_song_kept(&c, (int)mb_song_bytes(&b)) && !memcmp(&b, &c, sizeof b), "three turns from a store: %u bytes", mb_song_bytes(&b)); }
      /* over a cable: fetched in parts, sent back in parts */
      static uint8_t msg[MB_WIRE]; uint32_t mn = 0; int parts = 1, k; for (k = 0; k < parts; k++) { const uint8_t ask[] = {0x7D, 0x4D, 0x42, 13, 0x7F, (uint8_t)k}; memcpy(in, ask, 6); w_sx_n(); w_sysex(6); uint32_t g = w_sx_n(); OK(g <= 642 && sx[4] == 11 && sx[5] == k, "part %d: %u bytes", k, g); parts = sx[6]; memcpy(msg + mn, sx + 7, g - 8); mn += g - 8; }
      OK(parts == 8 && mn == MB_WIRE, "%d parts, %u bytes", parts, mn); mb_song_load(3);
      for (int round2 = 0; round2 < 3; round2++) { mb_song_load(3); int code = -1; for (k = 0; k < parts; k++) { if (round2 == 1 && k == 4) continue; uint32_t from = (uint32_t)k * 480, m = mn - from > 480 ? 480 : mn - from; in[0] = 0x7D; in[1] = 0x4D; in[2] = 0x42; in[3] = 11; in[4] = (uint8_t)k; in[5] = (uint8_t)parts; memcpy(in + 6, msg + from, m); w_sx_n(); w_sysex(6 + m); w_sx_n(); if (sx[4] == 12 && sx[6]) code = 100 + k; if (sx[4] == 3) code = sx[6]; }
        if (round2 == 1) OK(code >= 100 && mb.song.turns == 1, "a part lost: refused, the tune on the machine untouched"); else OK(code == 0 && !memcmp(&a, &mb.song, sizeof a), "sent in parts: the same tune"); }
      memcpy(in, (uint8_t[]){0x7D, 0x4D, 0x42, 14, 0x04, 0x06, 26, 1}, 8); w_sysex(8); OK(mb.song.pins[6 * 128 + 4] >> 26 & 1u, "one pin far along, by MIDI");
      /* fewer turns and back; the steps run on */
      a = mb.song; mb.cursor = 890; mb_set_turns(2); OK(mb.cursor == 255 && mb_steps(&mb.song) == 256, "two turns"); mb_set_turns(7); OK(!memcmp(a.pins, mb.song.pins, sizeof a.pins), "and seven again: nothing lost"); mb_set_len(127); mb_set_len(128); OK(!memcmp(a.pins, mb.song.pins, sizeof a.pins), "the same with the length");
      mb.page = PG_EDIT; mb.cursor = 300; w_btn(1u << MBB_SEL); w_input(now += 20); w_btn(1u << MBB_SEL | 1u << MBB_OCTUP); w_input(now += 20); w_btn(1u << MBB_SEL | 1u << MBB_REC); w_input(now += 20); w_btn(1u << MBB_SEL); w_input(now += 20); w_enc(MBE_K1, -1); w_input(now += 20); OK(mb.song.turns == 6, "SEL and KNOB1: the turns"); OK(mb.sel_a == 256 && mb.sel_b == 383, "SEL and OCT+: this turn"); w_btn(0); w_input(now += 20);
      mb.cursor = 0; mb.sel_a = mb.sel_b = -1; mb_clear_phrase(); mb_paste(); OK(!memcmp(mb.song.pins, a.pins + 256, 512), "a turn copied over another"); mb.cursor = 127; w_enc(MBE_SELECT, 1); w_input(now += 20); OK(mb.cursor == 128, "SELECT goes on into the next turn");
      tap(MBB_SEQ); w_enc(MBE_K3, -1); w_input(now += 20); OK(mb.song.turns == 5, "tune sheet, KNOB3: the turns"); }
    /* deleting: SEL held on the tune sheet, OCT- twice */
    { quiet(); char nm[MB_NAME]; mb_song_load(2); strcpy(mb.song.name, "Doomed"); OK(!mb_song_save(MB_NPRESET + 9), "saved"); mb_song_load(3); strcpy(mb.song.name, "Neighbour"); mb_song_save(MB_NPRESET + 10); mb_song_load(MB_NPRESET + 9); mb_play(1); mb.page = PG_SONGS; now += 9000; w_input(now);
#define HOLD(b) (w_btn(1u << MBB_SEL | 1u << (b)), w_input(now += 20), w_btn(1u << MBB_SEL), w_input(now += 20))
      w_btn(1u << MBB_SEL); w_input(now += 20); shot("/tmp/mb/del0.ppm"); HOLD(MBB_OCTDN); shot("/tmp/mb/del1.ppm"); OK(mb_song_used(MB_NPRESET + 9), "the first press only asks"); { static uint16_t hint[240 * 24]; now += 6000; w_input(now); w_draw(); memcpy(hint, mb_fb, sizeof hint); HOLD(MBB_OCTDN); now += 2500; w_input(now); w_draw(); OK(memcmp(hint, mb_fb, sizeof hint), "the question stays up as long as it counts"); shot("/tmp/mb/del3.ppm"); now += 2000; w_input(now); w_draw(); OK(!memcmp(hint, mb_fb, sizeof hint), "and goes when it does not"); } now += 5000; w_input(now); HOLD(MBB_OCTDN); OK(mb_song_used(MB_NPRESET + 9), "too late: it asks again"); HOLD(MBB_OCTDN); OK(!mb_song_used(MB_NPRESET + 9) && !w_user[9].len, "the second deletes"); shot("/tmp/mb/del2.ppm");
      OK(!mb.playing && !mb.dirty && mb.slot == MB_NPRESET + 9 && !mb.song.pins[0], "the cylinder is blank, and still"); mb_song_name(MB_NPRESET + 9, nm); OK(!strcmp(nm, "- empty -"), "its line says %s", nm); w_btn(0); w_input(now += 20); OK(mb.page == PG_SONGS && !mb.dirty, "letting go of SEL then starts nothing"); OK(mb_song_used(MB_NPRESET + 10) && !strcmp(w_user[10].name, "Neighbour"), "the next tune is untouched");
      w_btn(1u << MBB_SEL); w_input(now += 20); HOLD(MBB_OCTDN); HOLD(MBB_OCTDN); OK(mb.page == PG_SONGS, "nothing there: nothing done"); w_btn(0); w_input(now += 20); mb_song_load(4); w_btn(1u << MBB_SEL); w_input(now += 20); HOLD(MBB_OCTDN); HOLD(MBB_OCTDN); w_btn(0); w_input(now += 20); OK(mb.slot == 4 && !strcmp(mb.song.name, mb_preset[4].name), "a built-in tune stays");
      /* the question is about one tune: another chosen meanwhile is asked about anew */
      mb_song_load(5); mb_song_save(MB_NPRESET + 9); mb_song_load(MB_NPRESET + 9); mb.page = PG_SONGS; w_btn(1u << MBB_SEL); w_input(now += 20); HOLD(MBB_OCTDN); w_enc(MBE_SELECT, 1); w_input(now += 20); OK(mb.slot == MB_NPRESET + 10, "the next"); HOLD(MBB_OCTDN); OK(mb_song_used(MB_NPRESET + 10), "is not deleted by the first one's answer"); w_btn(0); w_input(now += 20);
      mb_song_load(1); memcpy(in, (uint8_t[]){0x7D, 0x4D, 0x42, 15, 9}, 5); w_sysex(5); OK(!mb_song_used(MB_NPRESET + 9) && mb.slot == 1 && mb.song.pins[0], "by MIDI: gone, and the tune on the machine left alone"); }
    { quiet(); mb_song_load(1); mb_set_turns(3); for (int i = 128; i < mb_steps(&mb.song); i++) mb.song.pins[i] = mb.song.pins[i % 64]; tap(MBB_EDIT); mb.cursor = mb.song.len + 2; now += 4000; w_input(now); shot("/tmp/mb/turn_edit.ppm"); w_btn(1u << MBB_SEL); w_input(now += 20); shot("/tmp/mb/turn_sel.ppm"); w_btn(0); w_input(now += 20); tap(MBB_SEQ); now += 4000; w_input(now); shot("/tmp/mb/turn_songs.ppm"); tap(MBB_HOME); now += 4000; w_input(now); mb.playing = 1; for (int i = 0; i < 4; i++) { mb.step = i < 3 ? mb.song.len - 1 : mb.song.len; mb.phase = i < 3 ? (uint32_t)i << 30 : 0; for (int j = 0; j < 8; j++) w_draw(); sprintf(f, "/tmp/mb/turn%d.ppm", i); shot(f); } mb.playing = 0; }
    /* the keys are a piano's: every page, every octave, and the comb stays in order as teeth are tuned to them */
    { static const int PG[] = {PG_BOX, PG_SOUND, PG_SONGS, PG_LINK}; for (int p = 0; p < 4; p++) for (int o = 0; o < 3; o++) for (int k = 0; k < 27; k += 5) { quiet(); mb_song_load(0); mb_param(P_SPACE, 0); mb.page = PG[p]; mb_param(P_OCT, 2); for (int i = 0; i < 1; i++) tap(o == 0 ? MBB_OCTDN : MBB_OCTUP); if (o == 1) tap(MBB_OCTDN); double f = 440 * pow(2, (53 + k + 12 * (o == 0 ? -1 : o == 1 ? 0 : 1) - 69) / 12.0); w_keys(1u << k); w_input(now += 20); w_keys(0); w_input(now += 20); run(2048); run(16384); double at = goertz(buf, 16384, f), up = goertz(buf, 16384, f * pow(2, 1 / 12.0)), dn = goertz(buf, 16384, f / pow(2, 1 / 12.0)), lo = goertz(buf, 16384, f / 2); OK(at > 4 * up && at > 4 * dn && at > 4 * lo, "page %d octave %d key %d: %.1f Hz", PG[p], o, k, f); } }
    { quiet(); mb_song_new(); mb.page = PG_EDIT; mb_param(P_OCT, 2); for (int k = 0; k < 26; k++) { mb.cursor = k; w_keys(1u << k); w_input(now += 20); w_keys(0); w_input(now += 20); }
      int bad = 0; for (int k = 0; k < 26; k++) { int n = 0, t; for (t = 0; t < 27; t++) if (mb.song.pins[k] >> t & 1u) n++, bad += mb.song.tune[t] != 53 + k; bad += n != 1; } for (int t = 1; t < 27; t++) bad += mb.song.tune[t] < mb.song.tune[t - 1]; OK(!bad, "26 semitones pinned one after another: %d wrong", bad);
      mb.cursor = 1; mb.sel_a = 0; mb.sel_b = 3; mb_copy(); mb_clear_phrase(); mb.cursor = 0; mb_param(P_OCT, 4); w_keys(1u << 3); w_input(now += 20); w_keys(0); w_input(now += 20); mb.cursor = 40; mb_paste(); for (int k = 0; k < 4; k++) { int t = mb_tooth_for(53 + k, 0); bad += t < 0 || mb.song.pins[40 + k] != 1u << t; } OK(!bad, "a phrase pasted after teeth moved keeps its notes");
      mb.cursor = 5; mb_param(P_OCT, 2); w_input(now += 20); OK(mb.keys_lit == 1u << 5, "the light is on the key that was pressed"); mb_param(P_OCT, 3); w_input(now += 20); OK(!mb.keys_lit, "and not on another when the keys have moved"); }
    /* scales keep 27 teeth in range */
    for (int lo = 48; lo <= 95; lo++) { mb.page = PG_COMB; mb.song.tune[0] = (uint8_t)lo; for (int k = 0; k < 5; k++) { w_enc(MBE_K4, 1); w_input(now += 20); } for (int t = 0; t < 27; t++) if (mb.song.tune[t] < 48 || mb.song.tune[t] > 95 || (t && mb.song.tune[t] < mb.song.tune[t - 1])) { OK(0, "scale from %d tooth %d", lo, t); break; } tap(MBB_GLO); }
    /* the pages */
    quiet(); mb_song_load(3); tap(MBB_FX); shot("/tmp/mb/sound.ppm"); tap(MBB_ENV); shot("/tmp/mb/synth.ppm"); tap(MBB_LFO); shot("/tmp/mb/link.ppm"); tap(MBB_EDIT); shot("/tmp/mb/edit.ppm");
    tap(MBB_HOME); mb_song_load(5); mb_play(1); run(9000); for (int x = 0; x < 5; x++) for (int k = 0; k < 2; k++) { mb.song.tex = (uint8_t)x; mb_set_len(k ? 128 : 20); run(3000); sprintf(f, "/tmp/mb/tex%d_%d.ppm", x, k);  shot(f); }
    /* HOME: the box has the screen to itself; a knob brings its strip up, and it goes again by itself */
    { quiet(); now += 9000; w_input(now); for (int i = 0; i < 12; i++) w_draw(); uint16_t whole = mb_fb[215 * 240 + 120]; shot("/tmp/mb/home.ppm"); w_enc(MBE_K1, 1); { int sp = mb.par[P_SPACE], ag = mb.par[P_AGE]; w_enc(MBE_K3, 4); w_input(now += 20); OK(mb.par[P_SPACE] > sp && mb.par[P_AGE] == ag, "HOME, K3: the room"); } for (int i = 0; i < 12; i++) w_draw(); shot("/tmp/mb/home_k.ppm"); uint16_t strip = mb_fb[238 * 240 + 3]; now += 3000; for (int i = 0; i < 12; i++) w_draw(); OK(mb_fb[215 * 240 + 120] == whole && mb_fb[238 * 240 + 3] != strip, "the knobs' strip comes and goes"); }
    { static mb_song_t a; quiet(); mb_song_load(6); w_input(now += 5000); for (int i = 0; i < 12; i++) w_draw(); shot("/tmp/mb/long1.ppm"); a = mb.song; strcpy(a.name, "An Exceptionally Long Name, 39 In Total"); uint32_t n = mb_song_pack(&a, 0x7F, in); w_sysex(n); mb.song.bpm = 288; mb.dirty = 1; w_draw(); shot("/tmp/mb/long2.ppm"); mb.page = PG_SONGS; w_draw(); shot("/tmp/mb/long3.ppm"); }
    /* switching on: shut, opening, open; a key opens it at once */
    { extern uint8_t lid_state(int); quiet(); mb_song_load(0); static const int T[5] = {0, 1950, 2250, 2550, 3100}; lid_state(0); int open = 1; for (int i = 0; i < 5; i++) { w_input(now + (i ? T[i] - T[i - 1] : 0)); w_draw(); char f[40]; sprintf(f, "/tmp/mb/lid%d.ppm", i); shot(f); open = lid_state(-1); if (i < 4) OK(open == 1, "lid at %d ms: opening", T[i]); } OK(open == 2, "and open"); lid_state(0); w_draw(); w_enc(MBE_K2, 0); w_btn(1u << MBB_OCTUP); w_input(now += 20); w_btn(0); w_input(now += 20); OK(lid_state(-1) == 2, "any key opens it"); }
    /* neither Whirr nor Age makes a sound of its own; Age changes the tone: less of the strike, more of the octave */
    { mb_panic(); mb_dsp_init(); for (int i = 0; i < 300; i++) mb_render(L, R, 1024); mb_song_load(0); memset(mb.song.pins, 0, sizeof mb.song.pins); mb.par[P_AGE] = 127; mb.par[P_MECH] = 127; mb_play(1); float q = 0; for (int i = 0; i < 200; i++) { mb_render(L, R, 1024); for (int k = 0; k < 1024; k++) q = fmaxf(q, fabsf(L[k])); } OK(q < 1e-6f, "Whirr and Age at full on an empty cylinder: silence (%g)", q); quiet(); }
    /* Whirr swings the tempo 15 to either side of the set one, which stays the middle; not under a MIDI clock */
    for (int c = 0; c < 4; c++) { quiet(); mb_song_load(0); mb.song.bpm = 120; mb.song.spb = 4; mb_param(P_MECH, c == 0 ? 0 : c == 1 ? 127 : 64); if (c == 3) mb.song.bpm = 20, mb_param(P_MECH, 127); mb_play(1); double lo = 999, hi = 0, last = 0; int st = mb.step, n = 0, N = 44100 * 40 / 32; double steps = 0;
      double sm = 0; int win = 44100 / 32 / 2; static double cum[70000]; for (int i = 0; i < N; i++) { mb_render(L, R, 32); if (mb.step != st) { st = mb.step; n++; } cum[i] = n + mb.phase / 4294967296.0; if (i >= win) { sm = (cum[i] - cum[i - win]) / mb.song.spb * 60 / (win * 32 / 44100.0); if (i > win + 50) { lo = fmin(lo, sm); hi = fmax(hi, sm); } } } steps = cum[N - 1] - cum[0]; last = steps / mb.song.spb * 60 / 40;
      double w = c == 0 ? 0 : c == 1 ? 15 : c == 2 ? 7.56 : 10, b = c == 3 ? 20 : 120; OK(fabs(lo - (b - w)) < 0.6 && fabs(hi - (b + w)) < 0.6 && fabs(last - b) < 0.5, "Whirr, set to %.0f: %.1f to %.1f bpm, %.1f on average", b, lo, hi, last); }
    /* a monkey at the panel, with the addresses watched */
    for (int i = 0; i < 200000; i++) { w_btn((uint32_t)rand() & (uint32_t)rand() & 0x3FFF); w_keys((uint32_t)rand() & (uint32_t)rand() & (uint32_t)rand() & 0x7FFFFFF); w_enc(rand() % 7, rand() % 9 - 4); w_input(now += 17); if (i % 50 == 0) { w_draw(); w_render(256); for (int k = 0; k < 256; k++) if (!(fabsf(L[k]) < 1.0f)) { OK(0, "sound out of range %f", (double)L[k]); return 1; } } sx_n = md_n = 0; }
    OK(mb_song_ok(&mb.song), "200000 random gestures");
    printf("\n%s: %d failed\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
