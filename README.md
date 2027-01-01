# Music Box v3.1.1 for the M-Vave FM-1

A cylinder music box that plays in your browser and on the FM-1 synthesizer.

![Music Box in the browser](docs/screenshots/music-box-fm1.png)

### [Open the Music Box](https://tecgirl.github.io/music-box/)

- **Sixteen tunes** already on the cylinder, from 18 seconds of Greensleeves to a minute and a half of Mozart
- **Five combs:** Single comb, Mandolin, Pianoforte, Harp-Aeolian, and Zither
- **Pin your own:** 27 teeth, each tuned to any note you like, on a cylinder of 20 to 128 steps
- **MIDI files** in and out, and your tune as a WAV
- **On the FM-1:** a synth and an arpeggiator, sound and MIDI over USB, Bluetooth MIDI, and Bluetooth speakers

## Play it in the browser

[Open the page](https://tecgirl.github.io/music-box/) and press Play. Click the cylinder, or the grid below it, to add and remove pins. Save keeps a tune in your browser. There is nothing to install.

## Put it on your FM-1

**This firmware is new, so expect a rough edge or two.** It replaces the firmware that is on yours. If the write is interrupted, the FM-1 may not start, and getting it back can take a recovery tool (`fm1_rescue` in [felucca-bsp](https://github.com/hugelton/felucca-bsp), for macOS). Have M-Vave's own `.fwsc` file ready first, so that you can go back.

1. Open [the page](https://tecgirl.github.io/music-box/) in Chrome or Edge, on a computer.
2. Plug in the FM-1 by USB.
3. Go to "Put it on your FM-1", tick the box, and press **Install Music Box**.
4. Leave it plugged in, and the page open, until it says Done.

To go back to M-Vave's firmware, open "Go back to M-Vave's firmware" in the same place, and choose their file.

## Controls on the FM-1

ALGORITHM picks the texture and PRESETS picks the tune, on every page. K1 to K4 are KNOB1 to KNOB4.

| Button | Page | SELECT | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- | --- |
| HOME | The cylinder | Turn it by hand | Tempo | Length | Room | Whirr |
| EDIT | Pin the cylinder | Step | Length (with SEL held: turns) | Steps a beat | Tempo | Shift the tune |
| GLO | Tune the comb | Tooth | Tooth | Semitone | Octave | Scale |
| FX | Texture | | Decay | Brightness | Age | Whirr |
| ENV | Synth | | Attack | Damper | Detune | Octave |
| ARP | Arpeggiator | | Pattern | Octaves | Rate | Gate |
| SEQ | Tune sheet | Tune | Tempo | Length | Turns | |
| LFO | Connections | Choose a speaker | Bluetooth | Clock | MIDI out | |

### Playing and making tunes

- **Pin:** in EDIT, a key adds its note at the current step, or takes it away. The keys play the notes they would on a piano, sharps included. A note the comb doesn't have tunes a tooth the tune isn't using. SELECT moves through the steps.
- **Octave:** OCT− and OCT+ move the keys down or up an octave, on every page. The comb's range is C3 to B6.
- **Phrases:** in EDIT, hold SEL and turn SELECT to select. With SEL held, REC copies, PLAY pastes, OCT− clears, and OCT+ selects the whole turn. A phrase can be up to one turn long.
- **Longer tunes:** SEQ, then KNOB3 sets the turns. In EDIT, SELECT goes on from one turn into the next. To repeat a turn, copy it and paste it into another.
- **MIDI files:** open the page on a computer, press **Import a MIDI file**, then **Send to FM-1**. A long file fills as many turns as it needs. Press SAVE on the FM-1 to keep it.
- **Record:** REC, then play along. A note that no tooth has tunes one the tune isn't using.
- **New tune:** SEQ, then SEL. **SAVE** keeps it in one of 24 places. A save silences the sound for a moment.
- **Delete a tune:** SEQ, choose it, then hold SEL and press OCT− twice. The built-in tunes stay. On the page, press **Delete** beside a tune under "Yours". Undo brings it back.
- **Arpeggiator:** ARP turns it on, and off again from its own page. SEL latches the chord.
- **Version:** on the lid as it opens, and at the top of the LFO page. The web page shows its own beside the title.
- **Bluetooth speaker:** LFO, SEL to look, SELECT to choose, REC to connect. Expect a delay of 150 to 300 ms.

### The sound

- **Room:** how much of a room the box is heard in.
- **Whirr:** the tempo swings, faster and slower, around the one you set: up to 15 bpm either way, and back again every 8 seconds. It does nothing while the FM-1 follows a MIDI clock.
- **Age:** the tone of an old box. The glassy strike softens, the octave and the twelfth fill in under each note, and the wood hums along, so it goes from a bell towards a small wooden organ. The teeth drift a little out of tune with each other, and each pin strikes a little late, loud, or soft, the same at every turn. It adds no noise. At 0 everything is new and exact. MIDI export always stays on the grid.
- **Mandolin:** a few teeth of the same pitch ring together on each note. The sound is soft and pure, swells slightly after the pluck, and shimmers as it fades. Each pin plucks once.

## Tunes

A tune is 20 to 128 steps around the cylinder, and up to 7 turns: 896 steps, or nearly 2 minutes at 120 bpm with 4 steps a beat. As a turn ends the cylinder moves along a little, as on the long-playing boxes of the 1800s, and the next turn's pins come under the teeth. All the turns share the 27 teeth. A step can hold any number of the 27 teeth, and each tooth can be any semitone from C3 to B6, set separately for every tune.

The sixteen presets are public-domain works, arranged for 27 teeth: Für Elise, Canon in D, Clair de Lune, The Blue Danube, Eine kleine Nachtmusik, Ave Maria, Dance of the Sugar Plum Fairy, Greensleeves, Amazing Grace, Brahms' Lullaby, Ode to Joy, A Musical Snuffbox, In the Hall of the Mountain King, Gymnopédie No. 1, Daisy Bell, and Carol of the Bells. Six of them take several turns: Für Elise, the Canon, Clair de Lune, Eine kleine Nachtmusik, Sugar Plum Fairy, and the Carol. All but one were read from or checked against scores: Mutopia Project (its edition of the Canon is by Michael Fischer v. Mollard, CC BY 4.0); the Eulenburg orchestral score for Sugar Plum Fairy; the Belaieff edition for the Snuffbox; Leontovych's own Ukrainian setting for the Carol (not the 1936 English arrangement, which is under copyright); and John Chambers' transcription for Daisy Bell. Ode to Joy was written without a score to check against.

## Source

`firmware/core/` is the music box itself, in C. The same code runs in the browser and on the FM-1. `firmware/` puts it on the FM-1 with [fm1-base](https://github.com/charlesvestal/fm1-base), and `web/src/` is the page. The presets are written out in `tools/gen_presets.py`. `build.sh` builds the firmware, and `tools/build_web.py` builds the page.

## Licence and credits

MPL-2.0, as is fm1-base (Charles Vestal and contributors) and felucca-bsp (Leo Kuroshita, Hügelton Instruments), which the FM-1 build uses. `web/vendor/` is fm1-base's installer, unchanged. Fonts: DM Mono and Grenze Gotisch (SIL OFL 1.1). Not affiliated with M-Vave.
