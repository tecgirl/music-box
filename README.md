# Music Box v1.9.0 for the M-Vave FM-1

A 27-tooth cylinder music box. The same C code runs in the browser and on the FM-1.

## Status

- **Browser version: working and tested.** Open `web/dist/index.html`, or put that one file on any https site.
- **FM-1 version: source complete, not yet built or run on an FM-1.** It has never been through JieLi's compiler, which was out of reach where this was written. Expect the first build to need small fixes. Nobody should install it before someone has seen that build pass.

## Build the FM-1 package

- **On GitHub:** put everything in this folder at the top of a repository, with nothing around it. Open Actions, then the newest "build" run, and download `music-box`. It holds `musicbox.fwsc`.
  The build is set up in `.github/workflows/build.yml`, and a Mac hides folders that start with a dot. In Finder, press Cmd+Shift+. to see it before you drag the files over. If Actions stays empty, that folder is missing.
- **On your computer:** run `./build.sh` (Linux x86-64, or a Mac with Docker running).

Then open the page in Chrome or Edge and use "Put it on your FM-1".

**Before installing:** the FM-1 has one firmware slot and no automatic way back from an interrupted write. Have M-Vave's own `.fwsc` file ready first, so you can put it back. felucca-bsp's `tools/fm1_rescue` is a recovery tool for an FM-1 that will not start (macOS).

## Controls on the FM-1

ALGORITHM picks the texture and PRESETS picks the tune, on every page. K1 to K4 are KNOB1 to KNOB4.

| Button | Page | SELECT | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- | --- |
| HOME | The cylinder | Turn it by hand | Tempo | Length | Room | Whirr |
| EDIT | Pin the cylinder | Step | Length | Steps a beat | Tempo | Shift the tune |
| GLO | Tune the comb | Tooth | Tooth | Semitone | Octave | Scale |
| FX | Texture | | Decay | Brightness | Age | Whirr |
| ENV | Synth | | Attack | Damper | Detune | Octave |
| ARP | Arpeggiator | | Pattern | Octaves | Rate | Gate |
| SEQ | Tune sheet | Tune | Tempo | Length | | |
| LFO | Connections | Choose a speaker | Bluetooth | Clock | MIDI out | |

- **Age:** the tone of an old box. The glassy strike softens, the octave and the twelfth fill in under each note, and the wood hums along, so it goes from a bell towards a small wooden organ. The teeth drift a little out of tune with each other, and each pin strikes a little late, loud, or soft, the same at every turn. It adds no noise. At 0 everything is new and exact. MIDI export always stays on the grid.
- **Mandolin:** the top line is trilled smoothly, about twelve strokes a second, with a string's warmth and a small body's resonance. Chords and bass are plucked once beneath it.
- **Whirr:** the governor not holding the speed quite steady: a gentle warble in pitch, slow, with a flutter on it. It adds no noise.
- **Switching on:** the lid opens. Any key or knob opens it at once.
- **HOME** shows the whole movement. Its four knob labels come up when you turn a knob or press HOME, and go again after a few seconds.
- **The movement:** drawn after real ones (Reuge's 72-tooth layout, and 18 to 144 note movements). The barrel, the wheel on the cylinder, the worm, and the fan are geared together and turn with the tune.
- **Pin:** in EDIT, each of the 27 keys is a tooth. A key adds or removes its pin at the current step. OCT− and OCT+ move by a beat.
- **Phrases:** in EDIT, hold SEL and turn SELECT to select. With SEL held, REC copies, PLAY pastes, OCT− clears, and OCT+ selects everything.
- **Record:** REC, then play along. In the synth or arpeggiator, a note that no tooth has retunes a tooth the tune is not using.
- **New tune:** SEQ, then SEL. **SAVE** keeps it in one of 24 places. A save silences the sound for a moment.
- **Arpeggiator:** ARP turns it on, and off again from its own page. SEL latches the chord.
- **Bluetooth speaker:** LFO, SEL to look, SELECT to choose, REC to connect. Expect a delay of 150 to 300 ms.

## Tunes

A tune is 20 to 128 steps around the cylinder. A step can hold any number of the 27 teeth, and each tooth can be any semitone from C3 to B6, set separately for every tune.

The sixteen presets are public-domain works, arranged for 27 teeth: Für Elise, Canon in D, Clair de Lune, The Blue Danube, Eine kleine Nachtmusik, Ave Maria, Dance of the Sugar Plum Fairy, Greensleeves, Amazing Grace, Brahms' Lullaby, Ode to Joy, A Musical Snuffbox, In the Hall of the Mountain King, Gymnopédie No. 1, Daisy Bell, and Carol of the Bells. All but two were read from or checked against scores: Mutopia Project; the Belaieff edition for the Snuffbox; Leontovych's own Ukrainian setting for the Carol (not the 1936 English arrangement, which is under copyright); and John Chambers' transcription for Daisy Bell. Sugar Plum Fairy and Ode to Joy were written without a score to check against.

## Layout

| Path | What |
| --- | --- |
| `firmware/core/` | The core: sound, mechanism, arpeggiator, tunes, screen |
| `firmware/app.c`, `app.h`, `fm1.toml` | The FM-1 around it, on fm1-base |
| `web/src/` | The page; `tools/build_web.py` makes `web/dist/index.html` |
| `tools/gen_presets.py` | The sixteen tunes, in a readable notation |
| `tests/` | `test_core.c` (the core), `web_test.js` (the page in Chrome) |

## Licence and credits

MPL-2.0, as is fm1-base (Charles Vestal and contributors) and felucca-bsp (Leo Kuroshita, Hügelton Instruments), which the FM-1 build uses. `web/vendor/` is fm1-base's installer, unchanged. Fonts: DM Mono and Grenze Gotisch (SIL OFL 1.1). Not affiliated with M-Vave.
