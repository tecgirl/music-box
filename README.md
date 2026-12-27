# Music Box v1.9.3 for the M-Vave FM-1

**[Open the Music Box](https://tecgirl.github.io/music-box/)**: play it in the browser, and install it on an FM-1 from Chrome or Edge.

A 27-tooth cylinder music box. The same C code runs in the browser and on the FM-1.

## Status

- **Browser version: working and tested.** [Open it here](https://tecgirl.github.io/music-box/). It is one file, `web/dist/index.html`, which also works opened from your computer.
- **FM-1 version: source complete, not yet built or run on an FM-1.** It has never been through JieLi's compiler, which was out of reach where this was written. Expect the first build to need small fixes. Nobody should install it before someone has seen that build pass.

## Build the firmware on GitHub

GitHub does the building on its own computers, so there is nothing to install. You need a free GitHub account and a computer, not a phone.

### 1. Put the files in a repository

1. Unzip the project. Open the `musicbox` folder, so you can see `README.md`, `build.sh`, `firmware`, and `web`.
2. **On a Mac, press Cmd+Shift+. (period)** in Finder. A folder called `.github` appears. It is hidden by default, and without it GitHub does not know how to build anything.
3. On github.com, make a new repository. Leave it empty.
4. On the new repository's page, choose "uploading an existing file".
5. Select everything *inside* the `musicbox` folder, `.github` included, and drag it into the browser. Do not drag the `musicbox` folder itself.
6. Wait for the list of files to finish, then press **Commit changes**.

Check: the repository's front page should list `.github`, `firmware`, `tests`, `tools`, `web`, and `build.sh`. If they are all inside one `musicbox` folder, the build will not start.

**If `.github` is missing,** add it by hand: choose **Add file**, then **Create new file**. Type `.github/workflows/build.yml` as the name; each `/` makes a folder. Paste in the contents of that file from the project, and commit.

### 2. Switch on the web page (once)

This puts the page at https://tecgirl.github.io/music-box/, where anyone with the link can open it.

1. In the repository, open **Settings**, then **Pages** on the left.
2. Under **Build and deployment**, set **Source** to **GitHub Actions**. There is nothing to save.

From then on, every build updates the page. Until this is done, the links to it show "404".

### 3. Let it build

The build starts by itself each time you commit.

1. Open the **Actions** tab. If GitHub asks whether to enable workflows, say yes.
2. Click the newest run in the list.
3. A yellow dot means it is working, a green tick means it passed, and a red cross means it failed. It stops itself after 40 minutes at most.

To run it again without changing anything: **Actions**, then **build** on the left, then **Run workflow**.

### 4. Install it on the FM-1

When the build is green, the firmware is already inside the page. There is nothing to download.

**Read this first.** The FM-1 has one firmware slot and no automatic way back from an interrupted write. Have M-Vave's own `.fwsc` file ready, so you can put it back. felucca-bsp's `tools/fm1_rescue` is a recovery tool for an FM-1 that will not start (macOS).

1. Open [the page](https://tecgirl.github.io/music-box/) in Chrome or Edge, on a computer.
2. Plug in the FM-1 by USB.
3. Go to "Put it on your FM-1", tick the box, and press **Install Music Box**. There is no file to choose.
4. Leave it plugged in, and the page open, until it says Done.

**To keep a copy:** on the finished run's page, scroll down to **Artifacts** and click **music-box**. The zip has the page, with the firmware in it, at `web/dist/index.html`, and the firmware on its own at `firmware/build/musicbox.fwsc`. GitHub deletes these after a while.

### If the build fails

Expect the first build to fail: the code has not been through the FM-1's own compiler yet. The page still goes online, and says that it has no firmware in it.

1. Open the failed run and click the **build** job.
2. The step with the red cross opens by itself. Which step it is says a lot:

| Step | What went wrong |
|---|---|
| The core's tests | The music box code itself |
| `python3 tools/build_web.py` | The browser page |
| `sh build.sh` | The FM-1 firmware, or fetching its compiler |
| The **page** job | Pages is not set to GitHub Actions (step 2) |

3. Look for the first line that says `error`. Copy from a few lines above it to the end, and send that to whoever is fixing it.

If the failure is a download that timed out, press **Re-run jobs** before changing anything.

### Updating to a newer version

In the repository, choose **Add file**, then **Upload files**, and drag in the new version's contents the same way. Files with the same name are replaced, and a new build starts.

## Build it on your own computer instead

Run `./build.sh` on Linux (x86-64), or on a Mac with Docker running. It needs Python 3 with Pillow. The firmware comes out at `firmware/build/musicbox.fwsc`. To put it in the page: `python3 tools/build_web.py --firmware firmware/build/musicbox.fwsc` (needs `pip install ziglang==0.17.0`).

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
