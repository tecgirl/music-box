#!/usr/bin/env python3
"""Music Box v3.1.1 - preset cylinders.

Each tune is written as voices in a small notation and checked: bars add up, 20..128 steps a turn, 1..7 turns, at most 27 different
pitches, all inside C3..B6. Only public-domain compositions live here (read from public-domain
scores: Mutopia Project (the Canon's by Michael Fischer v. Mollard, CC BY 4.0); Eulenburg for Tchaikovsky; Belaieff for Lyadov; Wikimedia Commons for Leontovych; J. Chambers' transcription for Daisy Bell; the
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
def tune(name, title, by, bpm, spb, bar, voices, tex=0, pickup=0, tr=0, length=None, year="", turns=1):
    pins, end = {}, 0
    for v in voices:
        ev, e = voice(v, bar, pickup, name)
        end = max(end, e)
        for s, m in ev:
            pins.setdefault(s, set()).add(m + tr)
    n = length or end
    if n % turns or not 20 <= n // turns <= 128 or not 1 <= turns <= 7:
        raise SystemExit(f"{name}: {n} steps on {turns} turns")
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
    T.append(dict(name=name, title=title, by=by, year=year, bpm=bpm, spb=spb, tex=tex, len=n // turns, turns=turns, tune=pit, pins=words, used=used))

STD, MANDO, PIANO, HARP, ZITHER = range(5)

# ---------------------------------------------------------------- Beethoven, WoO 59 (1810), up a third: the theme twice, the C major episode, the F major episode, and so round to the theme
tune("Fur Elise", "Für Elise", "Beethoven", 70, 8, 12, ["""
 G5:2 F#5 | G5 F#5 G5 D5 F5 D#5 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 B4 D5 | D#5:6 G4:2 G5 F#5 | G5 F#5 G5 D5 F5 D#5
 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 D#5 D5 | C5:8 G5:2 F#5 | G5 F#5 G5 D5 F5 D#5 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 B4 D5
 | D#5:6 G4:2 G5 F#5 | G5 F#5 G5 D5 F5 D#5 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 D#5 D5 | C5:6 D5:2 D#5 F5 | G5:6 A#4:2 G#5 G5
 | F5:6 G#4:2 G5 F5 | D#5:6 G4:2 F5 D#5 | D5:6 G4:2 G5:4 | .:2 G5 G6:6 F#5:2 | G5:6 F#5:2 G5 F#5 | G5 F#5 G5 D5 F5 D#5
 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 B4 D5 | D#5:6 G4:2 G5 F#5 | G5 F#5 G5 D5 F5 D#5 | C5:6 D#4:2 G4 C5 | D5:6 G4:2 D#5 D5
 | C5:6 G4+D#5:2 G#4+D#5 G4+A#4+D#5 | D#5:8 G#5:3 G5:1 | G5:4 F5 C#6:3 C6:1 | C6:2 A#5 G#5 G5 F5 D#5
 | C#5:4 C5 C5:1 A#4 C5 C#5 | D#5:8 F5:2 F#5 | G5:6 G5:2 G#5 C5 | D#5:8 F5:3 D5:1
 | D#5 A#5 A#4 A#5 C5 A#5 D5 A#5 D#5 A#5 F5 A#5 | G5 A#5 D#6 D6 C6 A#5 G#5 G5 F5 A#5 G#5 F5
 | D#5 A#5 A#4 A#5 C5 A#5 D5 A#5 D#5 A#5 F5 A#5 | G5 A#5 D#6 D6 C6 A#5 G#5 G5 F5 A#5 G#5 F5
 | G5 G#5 G5 F#5 G5 D5 G5 F#5 G5 D5 G5 F#5 | G5:6 D5:2 G5 F#5 | G5:6 D5:2 G5 F#5 | G5 F#5 G5 F#5""", """
 .:4 | .:12 | C3:2 G3 C4:8 | G3:2 G3 B3:8 | C3:2 G3 C4:8 | .:12 | C3:2 G3 C4:8 | G3:2 G3 B3:8 | C3:2 G3 C4:8 | .:12
 | C3:2 G3 C4:8 | G3:2 G3 B3:8 | C3:2 G3 C4:8 | .:12 | C3:2 G3 C4:8 | G3:2 G3 B3:8 | C3:2 G3 C4:8 | D#4:2 A#3 D#4:8
 | A#3:2 A#3 D5:8 | C3:2 G3 C4:8 | G3:2 G3 G4:6 G4:2 | G5:6 F#5:2 G5:4 | .:2 F#5 G5:8 | .:12 | C3:2 G3 C4:8
 | G3:2 G3 B3:8 | C3:2 G3 C4:8 | .:12 | C3:2 G3 C4:8 | G3:2 G3 B3:8 | C3:2 G3 C4 C#4+D#4 C4+D#4 A#3+C#4+D#4
 | G#3 C4 D#4 C4 D#4 C4 | G#3 C#4 F4 C#4 F4 C#4 | G#3 G4 G#3+A#3+C#4 G4 G#3+A#3+C#4 G4 | G#3 C4 D#4 C4 D#4 C4
 | G#3 C4 D#4 C4 D#4 C4 | G3 C4 D#4 C4 F4 G#3 | A#3 G4 A#3 G4 A#3 G#4 | D#4+G4:6 G#4+A#4:2 G4+A#4 F4+G#4+A#4
 | D#4+G4+A#4:4 G#3+C4 A#3+D5 | D#4:6 G#4+A#4:2 G4+A#4 F4+G#4+A#4 | D#4+G4+A#4:4 G#3+C4 A#3+D5 | B3+D5:12 | . | . | .:8"""],
 tex=STD, pickup=4, year="1810", length=540, turns=5)

# ---------------------------------------------------------------- Pachelbel (c. 1680), up a fourth. Six rounds of the bass: bars 3-8, 11-12 and 19-22 of the first violin, the second two bars behind
tune("Canon in D", "Canon in D", "Pachelbel", 66, 4, 16, ["""
 B5:8 A5 | G5 F#5 | E5 D5 | E5 F#5 | G5 F#5 | E5 D5 | C5 B4 | C5 A4 | G4:4 B4 D5 C5 | B4 G4 B4 A4 | G4 E4 G4 D5
 | C5 E5 D5 C5 | G5:2 F#5 G5 G4 F#4 D5 A4 B4 | G4 G5 F#5 E5 F#5 B5 D6 E6 | C6 B5 A5 C6 B5 A5 G5 F#5
 | E5 D5 C5 B4 A4 C5 B4 A4 | D6 B5:1 C6 D6:2 B5:1 C6 D6 D5 E5 F#5 G5 A5 B5 C6
 | B5:2 G5:1 A5 B5:2 B4:1 C5 D5 E5 D5 C5 D5 B4 C5 D5 | C5:2 E5:1 D5 C5:2 B4:1 A4 B4 A4 G4 A4 B4 C5 D5 E5
 | C5:2 E5:1 D5 E5:2 F#5:1 G5 D5 E5 F#5 G5 A5 B5 C6 D6 | B5:2 G5:1 A5 B5:2 A5:1 G5 A5 F#5 G5 A5 B5 A5 G5 F#5
 | G5:2 E5:1 F#5 G5:2 G4:1 A4 B4 C5 B4 A4 B4 G5 F#5 G5 | E5:2 G5:1 F#5 E5:2 D5:1 C5 D5 C5 B4 C5 D5 E5 F#5 G5
 | E5:2 G5:1 F#5 G5:2 F#5:1 E5 F#5 G5 A5 G5 F#5 G5 E5 F#5""", """
 G3:2 D4 G4 D4 D4 A4 D5 A4 | E4 B4 E5 B4 B3 F#4 B4 F#4 | C4 G4 C5 G4 G3 D4 G4 D4 | C4 G4 C5 G4 D4 A4 D5 A4
 | G3+B5 D4 G4 D4 D4+A5 A4 D5 A4 | E4+G5 B4 E5 B4 B3+F#5 F#4 B4 F#4 | C4+E5 G4 C5 G4 G3+D5 D4 G4 D4
 | C4+E5 G4 C5 G4 D4+F#5 A4 D5 A4 | G3+G5:8 D4+F#5:4 F#4 | E4+E5:8 B3+D5:4 F#4 | C4+C5:8 G3+B4:4 D4 | C4 E4 D4+A4 F#4
 | G3+B4 G4+B4 D4+A4 F#4+F#5 | E4+G5 G4+B5 B3+D6 F#4+D5 | C4+E5 E4+C5 G3+D5 D4+B4 | C4+G4 E4+G5 D4+G5 F#4:2 F#5
 | G3:4 B4 D4 F#4 | E4 G4 B3 F#4 | C4 E4 G3 D4 | C4 E4 D4 F#4 | G3 B4 D4 F#4 | E4 G4 B3+F#5 F#4 | C4 E4 G3 D4
 | C4 E4 D4 F#4"""],
 tex=HARP, pickup=0, year="c. 1680", length=384, turns=3)

# ---------------------------------------------------------------- Debussy, Suite bergamasque (1905), an octave up: bars 1-8, then 27-34 (Un poco mosso)
tune("Clair de Lune", "Clair de Lune", "Debussy", 48, 6, 18, ["""
 .:2 G#5 G#6:4 F6:8 D#6:2 | F6 D#6:14 C#6:2 | D#6 C#6:3 F6:6 C#6:5 C6:2 | C#6 C6:14 A#5:2
 | C6 A#5 D#6 A#5 G#5 A#5 G#5:4 F#5:2 | G#5 F#5:6 F5:8 F5:2 | F#5 F5 A#5 F5 D#5 F5 D#5:4 C#5:2 | D#5 C#5:6 C5:10
 | G#5:12 B5:4 C#6:2 | G#5:12 B5:4 G#5:2 | C#6:4 D#6:2 F6:6 C#6:4 F6:2 | G6 F6 C#6 G5+C#6 F5 C#5 C#5:3 A#4
 | A#5:12 C6:4 F6:2 | A#5:12 C6:4 F6:2 | F#6:9 F6:3 D6 D#6 | A#6:12 G#6:6""", """
 .:2 F5 F6:4 C#6:8 C6:2 | A4+F#5+C#6 C6:14 A#5:2 | F5+G#5+C6:6 A#5:10 G#5:2 | D#5+F#5+A#5 G#5:16
 | C#5+D#5+F#5:12 C5+D#5+F#5:6 | A#4+C#5+D#5:12 A4+C5+D#5:6 | G#4+A#4+C#5:12 F#4:6 | F4+G#4+A#4:12 D#4+F#4+G#4:3 G#3
 | C#4+F5:1 G#3 C#4 F4 G#4 C#5 F4 C5 F4 G#4 C5 F5 G#3+G#5 E5 G#4 B5 E5 G#5
 | C#4+F5 G#3 C#4 F4 G#4 C#5 F4 C5 F4 G#4 C5 F5 G#3+G#5 E5 G#4 B5:2 E5:1
 | C#4+F5 G#3 C#4 F4 G#4+G#5 C#5 F5+C#6 G#5 F5 C#5 G#4 F4 G#4+F5 F4 C#4 G#3 C#4+C#6 G#3
 | D#4+D#6 A#4 D#4+C#6 G5 A#4+A#5 D#5 A#5 D#5 A#4 G5 D#4 A#4 D#4 A#4 D#4:2 D#4:1 A#4
 | G#3 D#4 F#4 A#4 C5 F#5 F#4 C#4 F#4 A#4 C#5 F#5 F4 C5 F4 G#4 C5+G#5 F5
 | G#3 D#4 F#4 A#4 C5 F#5 F#4 C#4 F#4 A#4 C#5 F#5 F4 C5 F4 G#4 C5+G#5 F5
 | D#4 A#4 D#4 F#4 A#4 D#5 F#5+F#6 F#5 A#5 F5 F#5 A#5:2 F#5:1 A#5 D#5 F#5 A#5
 | D6 F#5 A#5 A#5 F#6 A#6 D#5 F#5 A#5 A#5 F#6 A#6 G#4+C5 E5 G#5 C6 E5 G#6"""],
 tex=PIANO, pickup=0, year="1905", length=288, turns=4)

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

# ---------------------------------------------------------------- Mozart, K. 525 (1787), first movement: the recapitulation and coda, all in G, without the written repeats
tune("Eine kleine Nachtmusik", "Eine kleine Nachtmusik", "Mozart", 132, 4, 16, ["""
 G5:6 D5:2 G5:6 D5:2 | G5 D5 G5 B5 D6:8 | C6:6 A5:2 C6:6 A5:2 | C6 A5 F#5 A5 D5:8 | G5:4 G5:6 B5:2 A5 G5
 | G5 F#5 F#5:6 A5:2 C6 F#5 | A5 G5 G5:6 B5:2 A5 G5 | G5 F#5 F#5:6 A5:2 C6 F#5 | G5 G5 F#5 E5:1 F#5 G5:2 G5 A5 G5:1 A5
 | B5:2 B5 C6 B5:1 C6 D6:8 | D5 E5 | C5:4 C5 B4 B4 | A4 A4 G4:2 F#4 E4 F#4 | G4:4 A4 B4:8 | D5 E5
 | D5:2 C5 C5 C5 C5 B4 B4 B4 | B4 A4 A4 A4 G4 F#4 E4 F#4 | G4:10 G4:1 F#4 A4:2 F#4 | B4:10 B4:1 A4 C5:2 A4
 | D5 D5 D5 D5 E5 E5 F#5 F#5 | G5 G5 A5 A5 B5 B5 C#6 C#6 | D6:6 A5:2 C#6:3 A5:1 C#6:3 A5:1 | D6:2 A5 C#6 A5 D6 A5 C#6 A5
 | D6 D4 D4 D4 D4:8 | D5:5 C5:1 B4 A4 G4:4 E5 | C5 A4 D5:8 | B5:5 A5:1 G5 F#5 E5:4 C6 | B5:8 A5
 | .:2 D6 D6 D6 D6 D6 D6 D6 | D6 D6 D6 D6 D6 C6 A5 F#5 | F#5 G5:4 E5:2 E5 D5:4 F#4:2 | G4:6 D5:2 G5 F#5 E5 D5
 | E5 D5:4 D5:2 D5 D5 D5 D5 | E5 D5:6 E6:5 D6:1 C6 B5 | C6:8 D6:5 C6:1 B5 A5 | B5:8 E5:2 F#5:1 G5 F#5:2 E5
 | D5 G5 B5 D6 D6 C6 B5 A5 | G5 D4 E4 F#4 G4 G4 A4 G4:1 A4 | B4:2 F#4 G4 A4 B4 B4 C5 B4:1 C5
 | D5:2 D5 D#5 C#5:1 D#5 E5:8 | E4:6 A4:2 G4 F#4 E4 D4 | D5 C#5 C5 B4 D5 C#5 C5 B4 | E4:6 A4:2 G4 F#4 E4 D4
 | D5 E5 F#5 G5 D5 E5 F#5 G5 | A5:8 D6 | G5:6 D5:2 B4 G4 B4 D5 | G5 D5 G5 B5 D6:4 F#5 | G5:8 G5 | G5:4 G4:3 G4:9""", """
 G3+B3+G4:6 D3+D4:2 G3+G4:6 D3+D4:2 | G3+G4 D3+D4 G3+G4 B3+B4 D4+D5:8 | C4+C5:6 A3+A4:2 C4+C5:6 A3+A4:2
 | C4+C5 A3+A4 F#3+F#4 A3+A4 D3+D4:8 | G3+D4+B4:2 B3+D4+G4 G3 B3+D4+G4 G3 B3+D4+G4 G3 B3+D4+G4
 | G3+C4+A4 C4+D4+A4 G3 C4+D4+A4 G3 C4+D4+C5 G3+F#4 C4+D4+A4 | G3+B3+G4 B3+D4+G4 G3 B3+D4+G4 G3 B3+D4+G4 G3 B3+D4+G4
 | G3+C4+A4 C4+D4+A4 G3 C4+D4+A4 G3 C4+D4+C5 G3+F#4 C4+D4+A4 | G3+B3+D4:4 A3+C5:2 C5 B3+D5 D5 F#3+C5 B4:1 A4
 | G3+G4:2 G4 A3+F#4 F#4 B3+G4:8 | B4 C5 | D3+F#3+A4:4 A4 G3+E4+G4 G4 | C3+C4+E4 C3+C4+E4 D3+A3+C4 D3+A3
 | D3+B3+D4 D3+D4+F#4 G3+D4+G4:8 | B4 C5 | D3+F#4+B4:2 A4:4 A4:2 E4+G4 G4:4 G4:2
 | C3+C4+E4:4 C3+C4+E4:2 C4+E4 D3+A3+C4:4 D3+A3+C4:2 A3+C4 | G3+B3 G3 G3 G3 G3 G3+B3:1 A3 G3+C4:2 G3+A3
 | G3+G4 G3 G3 G3 G3 G3+G4:1 F#4 G3+A4:2 G3+F#4 | G3+B4 B4 G3 B4 G3+C5 C5 G3 C5 | G3+B4 B4 F#3+D5 D5 G3 D5 E4+G5 G5
 | D3+A4+F#5 D4+A4+F#5:4 D4+A4+F#5:2 E4+A4+G5 E4+A4+G5:4 E4+A4+G5:2
 | D3+A4+F#5 D4+A4+F#5 D3+E4+G5 E4+A4+G5 D3+A4+F#5 D4+A4+F#5 D3+E4+G5 E4+A4+G5 | D3+A4+F#5 D3 D3 D3 D3:8
 | D4:5 C4:1 B3 A3 G3:4 G#3+B3+E4 | A3+C4+E4 G3+A3+C4 F#3+A3+D4 D3+F#3 | B4 A4:1 A4 G4 F#4 E4+G4:4 C3+A4+C5
 | D3+G4+B4 D4 F#4+A4:2 C#5 C4 A3 | G3+D5:4 A3+F#4:1 C5 B4 A4 B3+G4:4 G#3+B4+E5 | A3+E4+C5 G3+C4+A4 F#3+A3+D5 D3+A4+C5
 | E4+A4+C5:2 G4+B4 C3 C5 D3 B4 D3 C4 | G3+B3 G3+B3 A3+C4 A3+C4 B3+D4 B3+D4 G3+B3 G3+B3
 | D3+F#3+A3 F#3+A3 G3+B3 G3+B3 A3+C4 A3+C4 F#3+A3 F#3+A3 | G4+B4 G3+G4 B3+B4 A3+A4 G#3+B5 E4 F#3+F#4 G#3
 | A3+A4+A5 C4+C5 A3+A4 G3+G4 F#3+F#4+A5 D3+D4 E4 F#3+F#4 | G3+G4+G5 G4+B4 A3+C5 B3+G4+D5 C4+C5 G4+D5:1 E5 C4+D5:2 G4+C5
 | D4+B4 B4+D5 D4+D5+G5 D5+B5 D3 D5+A5 D3+G5 C5+F#5 | G3+G4+B4 D3:4 F#3:2 G3 G3 A3 G3+A3:1 A3
 | B3:2 F#3 G3 A3 B3 B3 C4 B3+C4:1 C4 | D4:2 D4:6 E4:8 | C3+A3+C4 D3:4 G3:2 F#3 | G3+B3:16 | C3+A3+C4:8 D3:4 G3:2 F#3
 | G3+B3:8 G4+B4 | C3+E4+E5 D3+A4+F#5 | G3+D4+B4:2 G3+B3+D4 G3 G3+B3+D4 G3 G3+B3+D4 G3 G3+B3+D4
 | G3 G3+B3+D4 G3 G3+B3+D4 G3 G3+B3+D4 G3+C4+A4 A3+C4+D4 | G3+D4+B4 B3 D3+D4 G3+G4 B3+D4+B4 G3+G4 D4+D5 B3+B4
 | G3+D4+B4:4 G3:3 G3:9"""],
 tex=PIANO, pickup=0, year="1787", length=784, turns=7)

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

# ---------------------------------------------------------------- Tchaikovsky, op. 71a (1892): all of it, less one repeat (bars 25-28). The celesta's runs go in octaves, two notes to a step
tune("Dance of the Sugar Plum Fairy", "Dance of the Sugar Plum Fairy", "Tchaikovsky", 88, 8, 16, ["""
 .:16 | . | . | . | .:4 G6:2 E6 G6:4 F#6 | D#6 E6 D6:2 D6 D6:4 | C#6:2 C#6 C#6:4 C6:2 C6 C6:4 | B5:2 E6 C6 E6 B5:8
 | .:4 G5:2 E5 G5:4 F#5 | C6 B5 G6:2 G6 G6:4 | F#6:2 F#6 F#6:4 E6:2 E6 E6:4 | D#6:2 F#6 E6 F#6 D#6:8
 | .:4 G6:2 E6 G6:4 F#6 | D#6 E6 D6:2 D6 D6:4 | C#6:2 C#6 C#6:4 C6:2 C6 C6:4 | B5:2 E6 C6 E6 B5:8
 | .:4 E6:2 C#6 E6:4 D#6 | . D6:2 B5 D6:4 C#6 | . C6:2 A5 C6:4 B5 | . B5:1 D#6 F#6 B6 E6:8 | .:2 C#6:4 D#6 E6 F#6:2
 | . G6:4 E6 D#6:6 | .:16 | . | .:2 C#6:4 D#6 E6:6 | .:2 D#6:4 E6 F#6:6 | .:2 E6:4 F#6 G6 G6:2
 | A6 A6:4 A6:2 B6:4 D5:1 F#5 A5 C6 | D#5 F#5 A5 B5 D5 F#5 A5 C6 D#5 F#5 A5 B5 F5 A5 C6 E6
 | F#5 A5 B5 D#6 F5 A5 C6 E6 F#5 A5 B5 D#6 A5 C6 D#6 G6 | B5 D#6 F#6:2 A5:1 C6 D#6 G6 B5 D#6 F#6:2 D6:1 F#6 A6 C6
 | D#6 F#6 A6 B6 D6 F#6 A6 C6 D#6 F#6 A6 B6:5 | .:4 G6:2 E6 G6:4 F#6 | D#6 E6 D6:2 D6 D6:4
 | C#6:2 C#6 C#6:4 C6:2 C6 C6:4 | B5:2 E6 C6 E6 B5:8 | .:4 G5:2 E5 G5:4 F#5 | C6 B5 G6:2 G6 G6:4
 | F#6:2 F#6 F#6:4 E6:2 E6 E6:4 | D#6:2 F#6 E6 F#6 D#6:8 | .:4 G6:2 E6 G6:4 F#6 | D#6 E6 D6:2 D6 D6:4
 | C#6:2 C#6 C#6:4 C6:2 C6 C6:4 | B5:2 E6 C6 E6 B5:8 | .:4 E6:2 C#6 E6:4 D#6 | . D6:2 B5 D6:4 C#6 | . C6:2 A5 C6:4 B5
 | . B5:1 D#6 F#6 B6 E6:8""", """
 E3:4 E3+B3+G4 E3 F#4+A4+C5 | E3 C#4+G4+A#4 E3 A4+C5+D#5 | E3 E3+B3+G4 E3 F#4+A4+C5 | E3 C#4+G4+A#4 E3 A4+C5+D#5
 | E3 E3+B3+B5:2 B4+G5 E3+E5+B5:4 F#4+C5+A5 | E3+A4+F#5 C#4+A#4+G5 E3+B4+G#5:2 B4+F5+G#5 B3+F5+G#5:4
 | E3+A#4+G5:2 A#4+E5+G5 E3+A#4+G5:4 E3+A4+F#5:2 A4+D#5+F#5 F#4+A4+F#5:4
 | E3+G4+E5:2 B4+G5 E3+F#4+E5 C5+F#5 E3+G4+E5:4 E3:3 B3:1 | .:4 E3+G4+C5:2 G4 E3+C5:4 F#4+C5+D#5
 | A4+D#5+F#5 E3+B3+G5 A#4+E5+C#6:2 A#4+E5+C#6 E3+F#4+C#6:4
 | F#4+G#5+D6:2 D5+G#5+D6 B3+G#5+D6:4 C#4+A#4+F#5:2 C#4+A#4+F#5 E3+C#4+F#5:4
 | B3+F#4+B5:2 D#5 E3+A#4+F#5 F#4 B3+F#4+B5:4 B3 | E3 E3+B3+B5:2 B4+G5 E3+E5+B5:4 F#4+C5+A5
 | E3+A4+F#5 C#4+A#4+G5 E3+B4+G#5:2 B4+F5+G#5 B3+F5+G#5:4
 | E3+A#4+G5:2 A#4+E5+G5 E3+A#4+G5:4 E3+A4+F#5:2 A4+D#5+F#5 F#4+A4+F#5:4
 | E3+G4+E5:2 B4+G5 E3+F#4+E5 C5+F#5 E3+G4+E5:4 E3:3 B3:1
 | E3+C#4+F#4:4 C#4+F#4+A#4:2 A#4+E5+F#5 C#4+F#4+A#4:4 B3+F#5+B5 | E3+B3+D5 E3+B4+G#5:2 D5+E5+G#5 E3+B4+G#5:4 C#4+E5+A5
 | A4+C5 A4+D5+F#5:2 F#4+C5+D5 A4+D5+F#5:4 B3+D5+G5 | B3+G4 B3+F#4+A5:1 F#5 D#5 B4 E3+G5+B5:4 B3+B4
 | E3+B3+G4:2 E5+G5 F#4+A4+D#5 F#5+A5 C#4+G4+E5 G5+C#6 A4+D#5+F#5 A5+D#6
 | E3+B3+G5 B5+E6 C#4+G4+E5 G5+C#6 F#4+B4+D#5 F#5+B5 F#4:4 | E3+B3+A4:2 G4 G4+D#5:4 E3+G4 B3+G4
 | G4+A4:2 F#4 C#4+F#4:4 F#4+D5 B3+B4+B5 | E3+B3+G4:2 E5+G5 F#4+A4+D#5 F#5+A5 C#4+G4+E5 G5+C#6 B3+B4+B5:4
 | B3+F#4+D#5:2 F#5+A5 C#4+G4+E5 G5+C#6 A4+D#5+F#5 A5+D#6 B3+B4+B5:4
 | E3+B3+E5:2 G5+C#6 A4+D#5+F#5 A5+D#6 B4+E5+G5 B5+E6 B3+B4+B5 B4+E5+E6
 | B3+C5+E6 C5+E5+E6 B3+B4 C5+E5+E6 B3+D#6+F#6:5 F#4:1 A4 C5 | . F#4 A4 B4:2 F#4:1 A4 C5:2 F#4:1 A4 B4:2 A4:1 C5 E5
 | F#4 A4 B4 D#5:2 A4:1 C5 E5 F#4 A4 B4 D#5 A4 C5 D#5 G5 | B4 D#5 F#5:2 A4:1 C5 D#5 G5 B4 D#5 F#5:2 D5:1 F#5 A5 C5
 | D#5 F#5 A5 B5 D5 F#5 A5 C5 D#5 F#5 A5 B5 B3+B4 A4 G4 F#4 | E3:2 E3 E3+B3+B5 E3+B3+G5 E3+E5+B5 E3 F#4+C5+A5 F#4+A4+C5
 | E3+A4+F#5 E3 C#4+A#4+G5 C#4+G4+A#4 E3+B4+G#5 E3+B4+G#5 B3+F5+G#5 B3+D5+G#5
 | E3+A#4+G5 E3+A#4+G5 E3+A#4+G5 E3+C#4+A#4 E3+A4+F#5 E3+A4+F#5 F#4+A4+F#5 F#4+C5+D#5
 | E3+G4+E5 B4+G5 E3+F#4+E5 C5+F#5 E3+G4+E5:4 E3:3 B3:1 | .:4 E3+G4+C5:2 E3+G4+C5 E3+C5:4 F#4+C5+D#5:2 F#4+C5+D#5
 | A4+D#5+F#5:4 E3+B3+G5:2 E3+B3+G4 A#4+E5+C#6 A#4+E5+C#6 E3+F#4+C#6 E3+C#4+A#4
 | F#4+G#5+D6 F#4+G#5+D6 B3+G#5+D6 B3+F#4+D5 C#4+A#4+F#5 C#4+A#4+F#5 E3+C#4+F#5 E3+C#4+A#4
 | B3+F#4+B5 D#5 E3+A#4+F#5 F#4 B3+F#4+B5:4 B3 | E3:2 E3 E3+B3+B5 E3+B3+G5 E3+E5+B5 E3 F#4+C5+A5 F#4+A4+C5
 | E3+A4+F#5 E3 C#4+A#4+G5 C#4+G4+A#4 E3+B4+G#5 E3+B4+G#5 B3+F5+G#5 B3+D5+G#5
 | E3+A#4+G5 E3+A#4+G5 E3+A#4+G5 E3+C#4+A#4 E3+A4+F#5 E3+A4+F#5 F#4+A4+F#5 F#4+C5+D#5
 | E3+G4+E5 B4+G5 E3+F#4+E5 C5+F#5 E3+G4+E5:4 E3:3 B3:1 | E3+C#4+F#4:4 C#4+F#4+A#4:2 A#4+E5+F#5 C#4+F#4+A#4:4 B3+F#5+B5
 | E3+B3+D5 E3+B4+G#5:2 D5+E5+G#5 E3+B4+G#5:4 C#4+E5+A5 | A4+C5 A4+D5+F#5:2 F#4+C5+D5 A4+D5+F#5:4 B3+D5+G5
 | B3+G4 B3+F#4+A5:1 F#5 D#5 B4 E3+G5+B5:4 E3+G4+E5"""],
 tex=STD, pickup=0, year="1892", length=768, turns=6)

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

# ---------------------------------------------------------------- Leontovych, Shchedryk (1916), his own setting: all of it, with its repeat
tune("Carol of the Bells", "Carol of the Bells", "Leontovych", 160, 2, 6, ["""
 F5:2 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | A5 G5:1 A5 F5:2 | A5 G5:1 A5 F5:2
 | A5 G5:1 A5 F5:2 | A5 G5:1 A5 F5:2 | D6 D6:1 D6 C6 A#5 | A5:2 A5:1 A5 G5 F5 | G5:2 G5:1 G5 A5 G5 | D5:2 D5:1 D5 D5:2
 | A4:1 B4 C#5 D5 E5 F5 | G5 A5 G5:2 F5 | A4:1 B4 C#5 D5 E5 F5 | G5 A5 G5:2 F5 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2
 | A5 G5:1 A5 F5:2 | A5 G5:1 A5 F5:2 | A5 G5:1 A5 F5:2 | A5 G5:1 A5 F5:2 | D6 D6:1 D6 C6 A#5 | A5:2 A5:1 A5 G5 F5
 | G5:2 G5:1 G5 A5 G5 | D5:2 D5:1 D5 D5:2 | A4:1 B4 C#5 D5 E5 F5 | G5 A5 G5:2 F5 | A4:1 B4 C#5 D5 E5 F5 | G5 A5 G5:2 F5
 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | F5 E5:1 F5 D5:2 | .:6 | . | . | A5:2 G5:1 A5 D5:2""", """
 .:6 | . | . | . | D5 | C5 | A#4 | A4 | A#4+D5 | A4+C5 | G4+A#4 | D4+A4 | A#3+G4+D5:2 A#3+G4+D5:1 A#3+G4+D5 A#3+G4:2
 | D4+A4+D5 D4+A4+D5:1 D4+A4+D5 D4+A4:2 | G4+A#4+D5 G4+A#4+D5:1 G4+A#4+D5 G4+A#4:2
 | D4+A4+D5 D4+A4+D5:1 D4+A4+D5 D4+A4:2 | D4+A4+F5 D4+E5:1 D4+F5 D4+D5:2 | D4+B4+F5 D4+E5:1 D4+F5 D4+D5:2
 | D4+C5+F5 D4+A#4+E5:1 D4+F5 D4+A4+D5:2 | D4+D5+F5:1 C5 D4+A#4+E5 D4+F5 D4+A4+D5:2
 | F4+A4+D5 E4+A#4+D5:1 F4+A#4+D5 D4+A4+D5 G4 | F4+A4+D5:2 E4+A4+D5:1 F4+A4+D5 D4+A4+D5:2
 | F4+A#4+D5 E4+A#4+D5:1 F4+A#4+D5 D4+C5+D5 A#4 | F4+A4:2 E4+A4:1 F4+A4 D4+A4:2 | A3+F4 E4:1 F4 D4:2
 | A3+F4+B4 E4+C#5:1 F4 D4+D5:2 | A3+F4 E4:1 F4 D4:2 | A3+F4+B4 E4+C#5:1 F4 A#3+D4+D5:2 | C4+D4+A4:6 | A#3+D4+G4
 | A3+D4+C5 | G3+D4+A#4 | D3+D4+A4 | . | . | . | D5 | C5 | A#4 | A4 | A#4+D5 | A4+C5 | G4+A#4 | D4+A4
 | A#3+G4+D5:2 A#3+G4+D5:1 A#3+G4+D5 A#3+G4:2 | D4+A4+D5 D4+A4+D5:1 D4+A4+D5 D4+A4:2
 | G4+A#4+D5 G4+A#4+D5:1 G4+A#4+D5 G4+A#4:2 | D4+A4+D5 D4+A4+D5:1 D4+A4+D5 D4+A4:2 | D4+A4+F5 D4+E5:1 D4+F5 D4+D5:2
 | D4+B4+F5 D4+E5:1 D4+F5 D4+D5:2 | D4+C5+F5 D4+A#4+E5:1 D4+F5 D4+A4+D5:2 | D4+D5+F5:1 C5 D4+A#4+E5 D4+F5 D4+A4+D5:2
 | F4+A4+D5 E4+A#4+D5:1 F4+A#4+D5 D4+A4+D5 G4 | F4+A4+D5:2 E4+A4+D5:1 F4+A4+D5 D4+A4+D5:2
 | F4+A#4+D5 E4+A#4+D5:1 F4+A#4+D5 D4+C5+D5 A#4 | F4+A4:2 E4+A4:1 F4+A4 D4+A4:2 | A3+F4 E4:1 F4 D4:2
 | A3+F4+B4 E4+C#5:1 F4 D4+D5:2 | A3+F4 E4:1 F4 D4:2 | A3+F4+B4 E4+C#5:1 F4 A#3+D4+D5:2 | C4+D4+A4:6 | A#3+D4+G4
 | A3+D4+C5 | G3+D4+A#4 | D3+F4+A4+D5:2 E4:1 F4 D4:2 | F4 E4:1 F4 D4:2 | F4 E4:1 F4 D4:2 | F5 E5:1 F5:3"""],
 tex=STD, pickup=0, year="1916", length=408, turns=4)

def main():
    root = Path(__file__).resolve().parent.parent
    c = ["/* Music Box v3.1.1 - made by tools/gen_presets.py; do not edit */", '#include "mb.h"']
    for i, t in enumerate(T):
        c.append(f"static const uint32_t p{i}[{len(t['pins'])}] = {{" + ",".join(f"0x{w:X}" for w in t["pins"]) + "};")
    c.append(f"const mb_preset_t mb_preset[MB_NPRESET] = {{")
    for i, t in enumerate(T):
        c.append(f'    {{"{t["name"]}", "{t["by"]}", {t["bpm"]}, {t["len"]}, {t["spb"]}, {t["tex"]}, {t["turns"]}, {{{",".join(map(str, t["tune"]))}}}, p{i}}},')
    c.append("};")
    c.append(f"typedef char mb_preset_count_check[MB_NPRESET == {len(T)} ? 1 : -1];")
    (root / "firmware/core/mb_presets.c").write_text("\n".join(c) + "\n")
    (root / "web/presets.json").write_text(json.dumps([{k: t[k] for k in ("name", "title", "by", "year", "len")} for t in T], ensure_ascii=False))
    for t in T:
        print(f'{t["title"]:32} {t["len"]:4} steps x {t["turns"]}  {len(t["pins"]) * 60 / t["bpm"] / t["spb"]:5.1f} s  {t["used"]:2} teeth used  {sum(bin(w).count("1") for w in t["pins"]):4} pins')

if __name__ == "__main__":
    main()
