#!/usr/bin/env python3
"""Music Box v2.1.0 - preset cylinders.

Each tune is written as voices in a small notation and checked: bars add up, 20..128 steps, at most 27 different
pitches, all inside C3..B6. Only public-domain compositions live here (read from public-domain
scores: Mutopia Project; Belaieff for Lyadov; Wikimedia Commons for Leontovych; J. Chambers' transcription for Daisy Bell; the
arrangements for 27 teeth are this project's own).

Notation: NOTE:steps, chords with +, "." is a rest, "|" checks a bar line. A length stays until the next one.
"""
import json, re, sys
from pathlib import Path

PC = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
LO, HI, TEETH = 48, 95, 27                     # C3..B6

def midi(n):
    m = re.fullmatch(r"([A-G])([#b]?)(\d)", n)
    if not m:
        raise SystemExit(f"bad note {n!r}")
    return PC[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]] + 12 * (int(m[3]) + 1)

def voice(text, bar, pickup, name, start=0):
    """-> [(step, midi)], end step"""
    at, dur, out = start, 1, []
    for tok in text.split():
        if tok == "|":
            if bar and (at - pickup) % bar:
                raise SystemExit(f"{name}: bar line at step {at}, {(at - pickup) % bar} steps into a bar")
            continue
        n, _, d = tok.partition(":")
        if d:
            dur = int(d)
        if n != ".":
            out += [(at, midi(x)) for x in n.split("+")]
        at += dur
    return out, at

def arp(chords, pattern):
    """'G3,B3,D4 ...' one chord a slot; pattern: indexes into it, '.' a rest"""
    out = []
    for c in chords.split():
        t = c.split(",")
        out += [t[int(p) % len(t)] + ":1" if p != "." else ".:1" for p in pattern]
    return " ".join(out)

T = []
def tune(name, title, by, bpm, spb, bar, voices, tex=0, pickup=0, tr=0, length=None, year=""):
    pins, end = {}, 0
    for v in voices:
        ev, e = voice(v, bar, pickup, name)
        end = max(end, e)
        for s, m in ev:
            pins.setdefault(s, set()).add(m + tr)
    n = length or end
    if not 20 <= n <= 128:
        raise SystemExit(f"{name}: {n} steps")
    if max(pins) >= n:
        raise SystemExit(f"{name}: a note at {max(pins)} past the end {n}")
    pit = sorted({m for s in pins.values() for m in s})
    if pit[0] < LO or pit[-1] > HI:
        raise SystemExit(f"{name}: {pit[0]}..{pit[-1]} out of C3..B6")
    if len(pit) > TEETH:
        raise SystemExit(f"{name}: {len(pit)} pitches")
    used = len(pit)
    # teeth the tune leaves free: naturals nearby, so there is something to compose with
    for m in sorted(range(LO, HI + 1), key=lambda m: (m % 12 not in {p % 12 for p in pit}, abs(m - (pit[0] + pit[-1]) // 2))):
        if len(pit) == TEETH:
            break
        if m not in pit:
            pit.append(m)
    pit.sort()
    words = [sum(1 << pit.index(m) for m in pins.get(s, ())) for s in range(n)]
    T.append(dict(name=name, title=title, by=by, year=year, bpm=bpm, spb=spb, tex=tex, len=n, tune=pit, pins=words, used=used))

STD, MANDO, PIANO, HARP, ZITHER = range(5)

# ---------------------------------------------------------------- Beethoven, WoO 59 (1810). A minor, up a third
tune("Fur Elise", "Für Elise", "Beethoven", 70, 4, 6, ["""
 E5:1 D#5 | E5 D#5 E5 B4 D5 C5 | A4:3 C4:1 E4 A4 | B4:3 E4:1 G#4 B4 | C5:3 E4:1 E5 D#5
 | E5 D#5 E5 B4 D5 C5 | A4:3 C4:1 E4 A4 | B4:3 E4:1 C5 B4 | A4:3 B4:1 C5 D5
 | E5:3 G4:1 F5 E5 | D5:3 F4:1 E5 D5 | C5:3 E4:1 D5 C5 | B4:3 E4:1 E5:2 | .:1 E5 E6:3 D#5:1 | E5:3 D#5:1 E5 D#5
 | E5 D#5 E5 B4 D5 C5 | A4:3 C4:1 E4 A4 | B4:3 E4:1 C5 B4 | A4:4 ""","""
 .:2 | .:6 | A3:1 E4 A4 .:3 | E3:1 . G#3 .:3 | A3:1 E4 A4 .:3 | .:6 | A3:1 E4 A4 .:3 | E3:1 . G#3 .:3 | A3:1 E4 A4 .:3
 | C3+C4:1 G3 C4 .:3 | G3:1 . B3 .:3 | A3:1 E3 A3 .:3 | E3:1 . E4 .:3 | .:6 | .:6
 | .:6 | A3:1 E4 A4 .:3 | E3:1 . G#3 .:3 | A3:1 E3 A3 . """], tex=STD, pickup=2, tr=3, year="1810")

# ---------------------------------------------------------------- Pachelbel (c. 1680). Two turns of the ground
G1 = ["D3,A3,D4,F#4", "A3,E4,A4,C#4", "B3,F#4,B4,D4", "F#3,C#4,F#4,A3", "G3,D4,G4,B3", "D3,A3,D4,F#4", "G3,D4,G4,B3", "A3,E4,A4,C#4"]
tune("Canon in D", "Canon in D", "Pachelbel", 62, 4, 16, ["""
 F#5:8 E5 | D5 C#5 | B4 A4 | B4 C#5 |
 A5:2 F#5:1 G5 A5:2 F#5:1 G5 A5 A4 B4 C#5 D5 E5 F#5 G5 | F#5:2 D5:1 E5 F#5:2 F#4:1 G4 A4 B4 A4 G4 A4 F#4 G4 A4
 | G4:2 B4:1 A4 G4:2 F#4:1 E4 F#4 E4 D4 E4 F#4 G4 A4 B4 | G4:2 B4:1 A4 B4:2 C#5:1 D5 A4 B4 C#5 D5 E5 F#5 G5 A5""",
 "D5:8 C#5 | B4 A4 | G4 F#4 | G4 E4",
 arp(" ".join(G1), "0.1.2.1."),
 ".:64 | D3:8 A3 | B3 F#3 | G3 D3 | G3 A3", ".:64 | .:4 F#4:4 .:4 C#4 | .:4 D4 .:4 C#4 | .:4 B3 .:4 A3 | .:4 B3 .:4 C#4"],
 tex=HARP, tr=5, year="c. 1680")

# ---------------------------------------------------------------- Debussy, Suite bergamasque (1905), bars 1-8, an octave up
tune("Clair de Lune", "Clair de Lune", "Debussy", 44, 3, 9, ["""
 .:1 F4+Ab4 F5+Ab5:4 Db5+F5:3 | .:1 C5+Eb5 Db5+F5 C5+Eb5:6 | .:1 Bb4+Db5 C5+Eb5 Db5:2 F5:3 Db5:1 | .:1 Ab4+C5 Bb4+Db5 Ab4+C5:6
 | .:1 Bb4 C5 Bb4 Eb5 Bb4 Ab4 Bb4 Ab4 | .:1 Gb4 Ab4 Gb4:3 F4:3 | .:1 F4 Gb4 F4 Bb4 F4 Eb4 F4 Eb4 | .:1 Db4 Eb4 Db4:3 C4""","""
 .:9 | Gb4+A4:9 | F4+Ab4:3 Bb4:6 | Eb4+Gb4:9 | Eb4+Gb4:6 Eb4+Gb4:3 | Db4+Eb4:6 C4+Eb4:3 | Bb3+Db4:9 | Ab3+Bb3:6 Gb3+Ab3:3""","""
 .:36 | Db4:6 C4:3 | Bb3:6 A3:3 | Ab3:6 Gb3:3 | F3:6 Eb3:2 Ab3:1"""], tex=PIANO, tr=12, year="1905")

# ---------------------------------------------------------------- J. Strauss II, op. 314 (1867). One step a beat
tune("The Blue Danube", "The Blue Danube", "Johann Strauss II", 156, 1, 3, ["""
 C4:1 | C4 E4 G4 | G4:2 E5+G5:1 | E5+G5:2 C5+E5:1 | C5+E5:2 C4:1 | C4 E4 G4 | G4:2 F5+G5:1 | F5+G5:2 B4+F5:1 | B4+F5:2 B3:1
 | B3 D4 A4 | A4:2 F5+A5:1 | F5+A5:2 B4+F5:1 | B4+F5:2 B3:1 | B3 D4 A4 | A4:2 E5+A5:1 | E5+A5:2 C5+E5:1 | C5+E5:2 C4:1
 | C4 E4 G4 | C5:2 G5+C6:1 | G5+C6:2 E5+G5:1 | E5+G5:2 C4:1 | C4 E4 G4 | C5:2 A5+C6:1 | A5+C6:2 F5+A5:1 | F5+A5:2 D4:1
 | D4 F4 A4 | A4:3 | .:1 F#4 G4 | E5:3 | .:1 C5 E4 | E4:2 D4:1 | A4:2 G4:1 | C4 . C5 | C5 .""",
 ".:4 | " + " | ".join(["C3:1 E3+G3 E3+G3"] * 3 + ["D3:1 F3+G3 F3+G3"] * 8 + ["C3:1 E3+G3 E3+G3"] * 4 + ["E3:1 G3+C4 G3+C4"] * 4 +
   ["F3:1 A3+D4 A3+D4"] * 2 + ["F3+A3+D4:3", "A3:1 F3 D3", "D3 F3+G3 F3+G3", "D3 F3+G3 F3+G3", "C3 E3+G3 E3+G3", "E3 G3+C4 G3+C4",
    "F3+A3+C4:3", "D3+G3+B3:3", "C3+E3+G3:2 C3+E3+G3:1", "C3+E3+G3:1 ."])],
 tex=MANDO, pickup=1, year="1867")

# ---------------------------------------------------------------- Mozart, K. 525 (1787), bars 1-8
D8 = "G3:2 G3 G3 G3 G3 G3 G3 G3"
tune("Eine kleine Nachtmusik", "Eine kleine Nachtmusik", "Mozart", 126, 4, 16, ["""
 D4+B4+G5:6 D5:2 G5:6 D5:2 | G5 D5 G5 B5 D6:8 | C6:6 A5:2 C6:6 A5:2 | C6 A5 F#5 A5 D5:8
 | D4+B4+G5:4 G5:6 B5:2 A5 G5 | G5 F#5 F#5:6 A5:2 C6 F#5 | A5 G5 G5:6 B5:2 A5 G5 | G5 F#5 F#5:6 A5:2 C6 F#5""",
 "G3:6 D3:2 G3:6 D3:2 | G3 D3 G3 B3 D4:8 | C4:6 A3:2 C4:6 A3:2 | C4 A3 F#3 A3 D3:8 | " + " | ".join([D8] * 4),
 ".:64 | " + " | ".join([".:2 B3+D4 . B3+D4 . B3+D4 . B3+D4", ".:2 C4+D4 . C4+D4 . C4+D4 . C4+D4"] * 2)],
 tex=PIANO, year="1787")

# ---------------------------------------------------------------- Schubert, D. 839 (1825). Six steps a beat, up a fourth
A6 = "012321"
AVE = ["Bb3,D3,F3,Bb3", "Bb3,E3,G3,C4", "F3,D3,F3,Bb3", "F3,Eb3,A3,C4",
       "G3,D3,G3,Bb3", "G3,D3,G3,Bb3", "C3,Eb3,G3,C4", "F3,Eb3,A3,C4",
       "Bb3,D3,F3,Bb3", "Bb3,D3,F3,Bb3", "D3,F#3,Bb3,D4", "G3,D3,G3,Bb3",
       "E3,G3,Bb3,D4", "A3,E3,G3,C#4", "F3,Eb3,A3,C4", "F3,Eb3,A3,C4",
       "Bb3,D3,F3,Bb3", "F3,Eb3,A3,C4", "Bb3,D3,F3,Bb3", "Bb3,D3,F3,Bb3"]
tune("Ave Maria", "Ave Maria", "Schubert", 34, 6, 24, ["""
 Bb4:9 A4:2 Bb4:1 D5:11 C5:1 | Bb4:12 C5:6 Bb4:2 A4:1 G4:2 A4:1 | Bb4:9 D5:3 D5:4 C5:1 Bb4 A4:2 G4:1 D5:2 E5:1
 | D5:6 C#5:5 A4:1 C5:5 Bb4:1 A4 C5 D5 Eb5 C5 A4 | Bb4:24""", arp(" ".join(AVE), A6)],
 tex=HARP, tr=5, year="1825")

# ---------------------------------------------------------------- Tchaikovsky, op. 71a (1892)
def sp(m):    # the pizzicato: a low note and the off-beat above it, an eighth each
    return " ".join(f"{a}:2 {b}:2" for a, b in m)
tune("Dance of the Sugar Plum Fairy", "Dance of the Sugar Plum Fairy", "Tchaikovsky", 88, 4, 8, ["""
 .:16 | .:2 G5:1 E5 G5:2 F#5 | D#5 E5 D5:1 D5 D5:2 | C#5:1 C#5 C#5:2 C5:1 C5 C5:2 | B4:1 E5 C5 E5 B4:4
 | .:2 G4:1 E4 G4:2 F#4 | C5 B4 G5:1 G5 G5:2 | F#5:1 F#5 F#5:2 E5:1 E5 E5:2 | D#5:1 F#5 E5 F#5 D#5:4""",
 """.:16 | .:8 | .:4 G#4+B4:1 G#4+B4 G#4+B4:2 | G4+A#4:1 G4+A#4 G4+A#4:2 F#4+A4:1 F#4+A4 F#4+A4:2 | .:8
 | .:8 | .:4 B4+E5:1 B4+E5 B4+E5:2 | A4+D#5:1 A4+D#5 A4+D#5:2 G4+C5:1 G4+C5 G4+C5:2 | .:8 """,
 sp([("E3", "G3")] * 10
    + [("E3", "B3"), ("E3", "G3")] + [("E3", "F#3"), ("E3", "G3")]
    + [("E3", "G3")] * 2 + [("B3", "E3")] * 2 + [("B3", "F#3")] * 2)],
 tex=STD, tr=12, year="1892", length=80)

# ---------------------------------------------------------------- English, 16th century
GS = ["E3,B3,E4", "G3,D4,G4", "D3,A3,D4", "D3,A3,F#4", "E3,B3,E4", "C3,G3,E4", "B3,F#3,D#4", "B3,F#3,D#4",
      "E3,B3,E4", "G3,D4,G4", "D3,A3,D4", "D3,A3,F#4", "E3,B3,E4", "B3,F#3,D#4", "E3,B3,G3"]
tune("Greensleeves", "Greensleeves", "Traditional", 80, 4, 12, ["""
 E5:2 | G5:4 A5:2 B5:3 C6:1 B5:2 | A5:4 F#5:2 D5:3 E5:1 F#5:2 | G5:4 E5:2 E5:3 D#5:1 E5:2 | F#5:6 B4:4 E5:2
 | G5:4 A5:2 B5:3 C6:1 B5:2 | A5:4 F#5:2 D5:3 E5:1 F#5:2 | G5:3 F#5:1 E5:2 D#5:3 C#5:1 D#5:2 | E5:6 E5:4""",
 ".:2 | " + arp(" ".join(GS), "0.1.2.") + " E4:4"], tex=ZITHER, pickup=2, year="16th century")

# ---------------------------------------------------------------- New Britain (1829)
AG = ["G3,D4,G4,B4", "G3,D4,G4,B4", "C3,G3,E4,C4", "G3,D4,G4,B3", "G3,D4,G4,B4", "G3,D4,G4,B4", "D3,A3,F#4,D4", "D3,A3,F#4,D4",
      "G3,D4,G4,B4", "G3,D4,G4,B4", "C3,G3,E4,C4", "G3,D4,G4,B3", "E3,B3,G4,E4", "D3,A3,F#4,D4", "G3,D4,G4,B4"]
tune("Amazing Grace", "Amazing Grace", "Traditional", 74, 2, 6, ["""
 D5:2 | G5:4 B5:1 G5 | B5:4 A5:2 | G5:4 E5:2 | D5:4 D5:2 | G5:4 B5:1 G5 | B5:4 A5:1 B5 | D6:6 | .:4 B5:1 D6
 | D6:4 B5:1 G5 | B5:4 A5:2 | G5:4 E5:2 | D5:4 D5:2 | G5:4 B5:1 G5 | B5:4 A5:2 | G5:6 | .:4""",
 ".:2 | " + arp(" ".join(AG), "012321") + " | G3:1 D4 G4 ."], tex=PIANO, pickup=2, year="1829")

# ---------------------------------------------------------------- Brahms, op. 49 no. 4 (1868)
BL = ["G3,D4,B3", "G3,D4,B3", "G3,D4,B3", "D3,C4,A3", "D3,C4,A3", "D3,C4,A3", "D3,C4,A3", "G3,D4,B3",
      "C3,G3,E4", "G3,D4,B3", "D3,C4,A3", "G3,D4,B3", "C3,G3,E4", "G3,D4,B3", "D3,C4,A3"]
tune("Brahms' Lullaby", "Brahms’ Lullaby", "Brahms", 72, 2, 6, ["""
 B4:1 B4 | D5:3 B4:1 B4:2 | D5:4 B4:1 D5 | G5:2 F#5:3 E5:1 | E5:2 D5 A4:1 B4 | C5:2 A4 A4:1 B4 | C5:4 A4:1 C5 | F#5 E5 D5:2 F#5
 | G5:4 G4:1 G4 | G5:4 E5:1 C5 | D5:4 B4:1 G4 | C5:2 D5 E5 | D5:4 G4:1 G4 | G5:4 E5:1 C5 | D5:4 B4:1 G4 | C5:2 B4 A4 | G4:4""",
 ".:2 | " + arp(" ".join(BL), "0.1.2.") + " | G3+B3:4"], tex=STD, pickup=2, tr=5, year="1868")

# ---------------------------------------------------------------- Beethoven, op. 125 (1824): the hymn, sixteen bars
OA = "F#5:2 F#5 G5 A5 | A5 G5 F#5 E5 | D5 D5 E5 F#5 | "
OD = {"D": "D3:2 A3 D4 A3", "A": "A3:2 E4 G4 E4", "DA": "D3:2 A3 A3 E4", "AD": "A3:2 E4 D3 A3", "BA": "B3:2 F#4 A3 E4"}
tune("Ode to Joy", "Ode to Joy", "Beethoven", 120, 2, 8, [
 OA + "F#5:3 E5:1 E5:4 | " + OA + "E5:3 D5:1 D5:4 | "
 "E5:2 E5 F#5 D5 | E5:2 F#5:1 G5 F#5:2 D5 | E5:2 F#5:1 G5 F#5:2 E5 | D5 E5 A4 F#5 | .:2 F#5 G5 A5 | A5 G5 F#5 E5 | D5 D5 E5 F#5 | E5:3 D5:1 D5:4",
 " | ".join(OD[k] for k in "D A D DA D A D AD AD AD AD BA D A D AD".split()),
 ".:96 | .:2 D5 E5 F#5 | F#5 E5 D5 C#5 | B4 B4 C#5 D5 | C#5:3 F#4:1 F#4:4"], tex=PIANO, year="1824")

# ---------------------------------------------------------------- Lyadov, op. 32 (1893): the introduction and the first two strains
SA = ["D6+F#5 E5 C#6+F#5 | E5 B5+F#5 E5", "C#6+F#5 E5 E6+F#5 | E5 A5+F#5 E5", "B5+F#5 E5 D6+F#5 | E5 G#5+F#5 E5"]
SL = ["G#4 D5 G#4 | E4 . .", "A4 C#5 A4 | E4 . ."]
SB = "A6+F#6 . G#6+E6 | F#6+D6 G#6+E6 B6+G#6 | F#6+C#6 . E6 | A6+F#6 G#6+E6 C#6+A5"
SBL = "B4+D5+A5 . . | E5+G#5 . . | A4 E5 A5 | C#6 . ."
tune("A Musical Snuffbox", "A Musical Snuffbox", "Lyadov", 80, 3, 3, [
 ". E5:1 F#5 | E5 F#5 E5 | F#5 E5 F#5 | E5 F#5 E5 | " + " | ".join(SA + ["A5+F#5 E5 B5+F#5 | E5 C#6+F#5 E5"] + SA) + " | A5+F#5 E5 E6+C#6 | A6+A5 . . | "
 + SB + " | F#6+D6 . B5+G#5 | . C#6+A5 D6+B5 | E6+C#6 . A6+F#6 | G#6+E6 A6+F#6 C#7+A6 | " + SB
 + " | E6+C#6 . G#5+E5 | . A#5+G#5 C6+F#5 | C#6+E5 C#6 C6 | C#6 C6 C#6",
 ". . D5 | C#5 A#4 G4 | G#4 B4 D5 | . . . | " + " | ".join([SL[0], SL[1]] * 3 + [SL[0]]) + " | A4+C#5 . . | . . . | "
 + SBL + " | B4 E5 . | E4 E5 . | A4 E5 . | C#5 A5 E5 | " + SBL + " | G#4 C#5 . | G#4 E5 D#5 | C#5 . . | . D#5 E5"],
 tex=STD, tr=-2, year="1893")

# ---------------------------------------------------------------- Grieg, op. 46 no. 4 (1875): the theme on B and on F sharp, low, then an octave up
def king(o):     # o: the octave it starts in
    b, c = o, o + 1
    return (f"B{b}:1 C#{c} D{c} E{c} F#{c} D{c} F#{c}:2 | F{c}:1 C#{c} F{c}:2 E{c}:1 C{c} E{c}:2 | B{b}:1 C#{c} D{c} E{c} F#{c} D{c} F#{c} B{c} | A{c} F#{c} D{c} F#{c} A{c}:4 | "
            + " | ".join([f"F#{c}:1 G#{c} A#{c} B{c} C#{c+1} A#{c} C#{c+1}:2 | D{c+1}:1 A#{c} D{c+1}:2 C#{c+1}:"] * 2).replace("C#%d: |" % (c + 1), "C#%d:1 A#%d C#%d:2 |" % (c + 1, c, c + 1)) + "4")
def hall(lo, chords):
    return " | ".join(" ".join(f"{b}:2 {x}" for b, x in zip(bar.split(), ch.split())) for bar, ch in zip(lo, chords))
KB = ["B2 B2", "B2 B2", "B2 B2", "D3 D3", "F#3 F#3", "D3 F#3", "F#3 F#3", "D3 F#3"]
tune("In the Hall of the Mountain King", "In the Hall of the Mountain King", "Grieg", 138, 2, 8, [
 king(3) + " | " + king(4),
 hall(KB, ["F#3 F#3", "F#3 F#3", "F#3 F#3", "A3 A3", "C#4 C#4", "A#4 C#4", "C#4 C#4", "A#4 C#4"]) + " | "
 + hall(KB, ["D4+F#4 D4+F#4", "C#4+F#4 C4+F#4", "D4+F#4 D4+F#4", "F#4+A4 F#4+A4", "C#4+A#4 C#4+A#4", "D4+A#4 C#4+A#4", "C#4+A#4 C#4+A#4", "D4+A#4 C#4+A#4"])],
 tex=ZITHER, tr=1, year="1875")

# ---------------------------------------------------------------- Satie (1888): the whole first strain, a step a beat
GC = {"B": "B3+D4+F#4", "A": "A3+C#4+F#4"}
GM = [GC[k] for k in "BABABABABABABABAAB"] + ["G3+B3", "B3+D4+G4", "F3+A3+D4", "A3+C4+E4", "G3+B3+E4", "D3+G3+B3+E4", "C3+E3+A3+D4", "C3+F#3+A3+D4",
      "A3+C4+F4", "A3+C4+E4", "D3+G3+B3+E4", "C3+E3+A3+D4", "C3+F#3+A3+D4", "B3+E4+G4", "A3+C#4+F#4", "B3+D4+F#4", "C#4+E4+A4", "A3+C#4+F#4+A4"]
GB = "G3 D3 " * 8 + "F#3 B2 E3 E3 D3 A2 " + "D3 " * 9 + "E3 F#3 B2 E3 E3"
tune("Gymnopedie No. 1", "Gymnopédie No. 1", "Satie", 66, 1, 3, ["""
 .:12 | .:1 F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4:3 | F#4:3 | .:9 | .:1 F#5 A5 | G5 F#5 C#5 | B4 C#5 D5 | A4:3 | C#5 | F#5 | E4 | .:6
 | A4:1 B4 C5 | E5 D5 B4 | D5 C5 B4 | D5:3 | .:2 D5:1 | E5 F5 G5 | A5 C5 D5 | E5 D5 B4 | D5:3 | .:2 D5:1
 | G5:3 | F#5 | B4:1 A4 B4 | C#5 D5 E5 | C#5 D5 E5 | F#4:3 | C4+E4+A4+C5 | D4+F#4+A4+D5""",
 " | ".join(f"{b}:1 {c}:2" for b, c in zip(GB.split(), GM)) + " | E3:1 A3+D4 B3+D4+G4 | A2+G3:3 | D3+A3"], tex=HARP, tr=3, year="1888")

# ---------------------------------------------------------------- Harry Dacre (1892): the chorus, a step a beat
DC = {"G": "G3:1 B3+D4 B3+D4", "C": "C3:1 G3+E4 G3+E4", "D": "D3:1 A3+C4 A3+C4", "A": "A3:1 C#4+G4 C#4+G4", "M": "D3:1 A3+F#4 A3+F#4", "E": "E3:1 G3+B3 G3+B3"}
tune("Daisy Bell", "Daisy Bell", "Harry Dacre", 168, 1, 3, ["""
 D6:3 | B5 | G5 | D5 | E5:1 F#5 G5 | E5:2 G5:1 | D5:3 | .:3 | A5 | D6 | B5 | G5 | E5:1 F#5 G5 | A5:2 B5:1 | A5:3 | .:2 B5:1
 | C6 B5 A5 | D6:2 B5:1 | A5 G5:2 | .:2 A5:1 | B5:2 G5:1 | E5:2 G5:1 | E5 D5:2 | .:2 D5:1
 | G5:2 B5:1 | A5:2 D5:1 | G5:2 B5:1 | A5 B5 C6 | D6 B5 G5 | A5:2 D5:1 | G5:3 | .:3""",
 " | ".join(DC[k] for k in "GGGGCCGGDDGGAAMMDDGGECGGGDGDGDG") + " | G3:1 . ."], tex=MANDO, year="1892")

# ---------------------------------------------------------------- Leontovych, Shchedryk (1916), his own setting: bars 1, 9-28
MO = "Bb{0}:2 A{0}:1 Bb{0} G{0}:2"
M4, M3 = MO.format(4), MO.format(3)
def beat(*c):    # chords in the words' rhythm
    return " | ".join(f"{x}:2 {x}:1 {x} {x}:2" for x in c)
RUN = "D4:1 E4 F#4 G4 A4 Bb4 | C5 D5 C5:2 Bb4"
tune("Carol of the Bells", "Carol of the Bells", "Leontovych", 160, 2, 6, [
 " | ".join([M4] * 9 + ["D5:2 C5:1 D5 Bb4:2"] * 4) + " | G5:2 G5:1 G5 F5 Eb5 | D5:2 D5:1 D5 C5 Bb4 | C5:2 C5:1 C5 D5 C5 | G4:2 G4:1 G4 G4:2 | " + RUN + " | " + RUN,
 ".:6 | G4:6 | F4 | Eb4 | D4 | " + beat("G4", "G4", "G4", "G4") + " | " + " | ".join([M4] * 4) + " | " + beat("G4", "G4", "G4", "G4") + " | .:6 | E4:2 F#4 G4 | .:6 | E4:2 F#4 G4",
 ".:6 | Eb4:6 | D4 | C4 | G3 | " + beat("C4+Eb3", "D4+G3", "Eb4+C4", "D4+G3") + " | D4:6 | E4 | F4:2 Eb4 D4 | G4:1 F4 Eb4:2 D4 | D4:2 Eb4:1 Eb4 D4 C4 | " + beat("D4") + " | Eb4:2 Eb4:1 Eb4 F4 Eb4 | " + beat("D4") + " | " + " | ".join([M3] * 4),
 ".:54 | " + beat("G3", "G3", "G3", "G3") + " | " + " | ".join([M3] * 4) + " | D3:6 | D3 | D3 | D3:4 Eb3:2"], tex=STD, tr=7, year="1916")

def main():
    root = Path(__file__).resolve().parent.parent
    c = ["/* Music Box v2.1.0 - made by tools/gen_presets.py; do not edit */", '#include "mb.h"']
    for i, t in enumerate(T):
        c.append(f"static const uint32_t p{i}[{t['len']}] = {{" + ",".join(f"0x{w:X}" for w in t["pins"]) + "};")
    c.append(f"const mb_preset_t mb_preset[MB_NPRESET] = {{")
    for i, t in enumerate(T):
        c.append(f'    {{"{t["name"]}", "{t["by"]}", {t["bpm"]}, {t["len"]}, {t["spb"]}, {t["tex"]}, {{{",".join(map(str, t["tune"]))}}}, p{i}}},')
    c.append("};")
    c.append(f"typedef char mb_preset_count_check[MB_NPRESET == {len(T)} ? 1 : -1];")
    (root / "firmware/core/mb_presets.c").write_text("\n".join(c) + "\n")
    (root / "web/presets.json").write_text(json.dumps([{k: t[k] for k in ("name", "title", "by", "year", "len")} for t in T], ensure_ascii=False))
    for t in T:
        print(f'{t["title"]:32} {t["len"]:4} steps  {t["used"]:2} teeth used  {sum(bin(w).count("1") for w in t["pins"]):4} pins')

if __name__ == "__main__":
    main()
