# Drumboy Pro firmware backlog

Open work for the application firmware (`02 Software/Drumboy-Pro-App-H723`), as of **V1.09**. Each item says what is wrong or missing, what the code does today, and where to start. Function names are used instead of line numbers, which move.

Before you start, read the README's **Firmware** section: `make WERROR=1`, `make -C "02 Software/tests"`, `make PROFILE=1` for DSP load, and the release steps. The hardware-free parts of the firmware (`Fill.h`, `Routing.h`) have host tests; put new logic there when you can, so it can be tested on a PC.

This work lives in the fork **MiguelMoraleja/Drumboy-Pro**. Upstream (**Randomwaves/Drumboy-Pro**) has none of it yet.

| # | Item | Type | Size |
|---|---|---|---|
| 1 | [LFO-modulated values don't move on the display](#1-lfo-modulated-values-dont-move-on-the-display) | UX bug | S |
| 2 | [Instrument pitch should step in semitones and octaves](#2-instrument-pitch-should-step-in-semitones-and-octaves) | Feature | M |
| 3 | [LFOs can't modulate filters or effects](#3-lfos-cant-modulate-filters-or-effects) | Feature | L |
| 4 | [Routing: multiple destinations per source](#4-routing-multiple-destinations-per-source) | Feature | M |
| 5 | [Routing: send levels](#5-routing-send-levels) | Feature | M |
| 6 | [Routing: extra effect slots](#6-routing-extra-effect-slots) | Feature | L |
| 7 | [Routing: open design questions](#7-routing-open-design-questions) | Design | — |
| 8 | [LIMITER setting does nothing](#8-limiter-setting-does-nothing) | Bug | S |
| 9 | [Song/kit file format version](#9-songkit-file-format-version) | Groundwork | M |
| 10 | [Housekeeping](#10-housekeeping) | Chores | S |
| 11 | [Euclidean rhythm page (EUCLID)](#11-euclidean-rhythm-page-euclid) | Feature | M |
| 12 | [Free beat placement on Layer Song](#12-free-beat-placement-on-layer-song) | Feature | M |
| 13 | [Sample preview while browsing](#13-sample-preview-while-browsing) | Feature | L |
| 14 | [EUCLID: velocity and variance](#14-euclid-velocity-and-variance) | Feature | S–M |
| 15 | [Song mode: chain the banks](#15-song-mode-chain-the-banks) | Feature | M–L |
| 16 | [Kids firmware](#16-kids-firmware) | Feature, on hold | L |
| 17 | [Sample rate conversion (48 kHz and others)](#17-sample-rate-conversion-48-khz-and-others) | Bug | M |
| 18 | [Swing / shuffle (LXR)](#18-swing--shuffle-lxr) | Feature | S–M |
| 19 | [Choke groups (LXR)](#19-choke-groups-lxr) | Feature | S |
| 20 | [Parameter locks per beat (LXR)](#20-parameter-locks-per-beat-lxr) | Feature | L |
| 21 | [Probability per beat (LXR)](#21-probability-per-beat-lxr) | Feature | M |
| 22 | [Live roll (LXR)](#22-live-roll-lxr) | Feature | S–M |
| 23 | [Per-layer length (polymeter) (LXR)](#23-per-layer-length--polymeter-lxr) | Feature | L |
| 24 | [Velocity modulates a parameter (LXR)](#24-velocity-modulates-a-parameter-lxr) | Feature | M |
| 25 | [LFO retrigger and free-running (LXR)](#25-lfo-retrigger-and-free-running-lxr) | Feature | S |
| 26 | [Random step in the song chain (LXR)](#26-random-step-in-the-song-chain-lxr) | Feature | S |
| 27 | [Erase while recording (LXR)](#27-erase-while-recording-lxr) | Feature | S |
| 28 | [Undo for bank edits (LXR)](#28-undo-for-bank-edits-lxr) | Feature | S–M |
| 29 | [New effects: ring modulator, tilt EQ, master saturation (LXR)](#29-new-effects-ring-modulator-tilt-eq-master-saturation-lxr) | Feature | M each |
| 30 | [MIDI in/out: velocity, running status, note queue, CC](#30-midi-inout-velocity-running-status-note-queue-cc) | Bug + feature | S (CC: M) |
| 31 | [Kit morph (LXR)](#31-kit-morph-lxr) | Feature | M |
| 32 | [Autosave](#32-autosave) | Feature | A: M, B: M–L |
| 33 | [Per-note editing: velocity, probability and more](#33-per-note-editing-velocity-probability-and-more) | Feature | M–L |
| 34 | [MIDI clock slave: drift and 200 BPM runaway](#34-midi-clock-slave-drift-and-200-bpm-runaway) | Bug | M |
| 35 | [LFO destinations for the per-note settings](#35-lfo-destinations-for-the-per-note-settings) | Feature | M |
| 36 | [Per-layer panning](#36-per-layer-panning) | Feature | A: S–M, B: L |
| 37 | [Measure first: drawing speed, loop time, audio load](#37-measure-first-drawing-speed-loop-time-audio-load) | Groundwork | S |
| 38 | [Per-note settings and layer state visible in the lanes](#38-per-note-settings-and-layer-state-visible-in-the-lanes) | UX | S–M |
| 39 | [Graphic overviews: NOTE, EUCLID, SONG, ROUTING](#39-graphic-overviews-note-euclid-song-routing) | UX | M |
| 40 | [Curves and cursors on the sound pages](#40-curves-and-cursors-on-the-sound-pages) | UX | M |
| 41 | [Live feedback: layer meters and status indicators](#41-live-feedback-layer-meters-and-status-indicators) | UX | M |
| 42 | [Key hints, status line, page dots, value popup](#42-key-hints-status-line-page-dots-value-popup) | UX | M |
| 43 | [Fonts with lowercase and symbols; colour roles](#43-fonts-with-lowercase-and-symbols-colour-roles) | UX | M |
| 44 | [Notes triggered outside the main loop; draw budget](#44-notes-triggered-outside-the-main-loop-draw-budget) | Groundwork | M |
| 45 | [Full-area views: MIX, note editor, sample editor, patchbay, performance](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance) | UX | L each |
| 46 | [Sends: a level per layer into the shared effects (SENDS mode)](#46-sends-a-level-per-layer-into-the-shared-effects-sends-mode) | Feature | M |
| 47 | [Channel filter and drive per layer](#47-channel-filter-and-drive-per-layer) | Feature | M |
| 48 | [Master EQ stage, stereo returns, a third send effect](#48-master-eq-stage-stereo-returns-a-third-send-effect) | Feature | M–L |

Sizes are rough: S = a day, M = a few days, L = a week or more, including hardware testing.

## Plan

**Current plan (2026-12-06): the manufacturer's V1.10 brought into our firmware, in seven sprints, item [78](#78-the-manufacturers-v110-brought-into-our-firmware-plan-of-2026-12-06), then stems as sprint 8.** Sprint 1 (V1.23) fixes sound faults we share with it: the filters' zipper, the master soft clip, the line-in's 35 Hz high-pass, the reverb's LOW CUT. Sprint 2 (V1.24, test build 2026-12-07): the channel strip's filters without clicks, 51 KB of flash back, pitched samples read band-limited. Queued 2026-12-08: stems, each layer recorded on its own during a live take ([79](#79-stems-each-layer-recorded-on-its-own-during-a-live-take-owners-idea-2026-12-08)): the SD card speed test is in the V1.24 test build (added 2026-12-08 at the owner's request, "mete estos tests en esta versión"), the stems are sprint 8 (V1.30). The tests waiting on the unit are listed under item 78's sprints. Queued 2026-12-09 after those open topics (the owner: "vamos a encolarlo después de los otros temas abiertos que tenemos"): a convolution reverb that plays impulse response files ([80](#80-convolution-reverb-impulse-response-files-owners-idea-2026-12-09)), sprint 9 (V1.31), its first step a measurement. Asked 2026-12-14 and built the same day: the DELAY and REVERB views of sprint 6 with live level meters, in a V1.25 test build (under 78, sprint 6); sprint 3 "Groove" follows with the same version number, built 2026-12-15 into the same V1.25 test build (the owner: "move on with next sprint"; under 78, sprint 3). The stems were brought forward on 2026-12-16 and built as the V1.26 test build the same day (status under 79); sprints 4 to 7 follow.

**Sprint 1, V1.10 "Sequencer"** (done, tested on hardware):
1. ✅ Beat-list editing in a hardware-free header with host tests (`BeatList.h`, `test_beatlist`): rebuild, move, rotate, insert. Items 11 and 12 both use it.
2. ✅ [12](#12-free-beat-placement-on-layer-song) Free beat placement.
3. ✅ [11](#11-euclidean-rhythm-page-euclid) EUCLID page.
4. ✅ [1](#1-lfo-modulated-values-dont-move-on-the-display) LFO values on the display.
5. ✅ [8](#8-limiter-setting-does-nothing) LIMITER.
6. ✅ Reproducible release builds (from [10](#10-housekeeping)), before tagging V1.10.

**Sprint 2, V1.11 "Formats and sound"** (done, tested on hardware): ✅ [14](#14-euclid-velocity-and-variance) part A ACCENTS, ✅ [9](#9-songkit-file-format-version) file format version, ✅ [2](#2-instrument-pitch-should-step-in-semitones-and-octaves) pitch in semitones, ✅ [13](#13-sample-preview-while-browsing) sample preview.

**Sprint 3, "Routing phase 3":** decide [7](#7-routing-open-design-questions), then [4](#4-routing-multiple-destinations-per-source) and [5](#5-routing-send-levels).

**V1.12 "Song mode"** (done, tested on hardware, released as v1.12): ✅ [15](#15-song-mode-chain-the-banks) song mode.

**Owner's priorities (2026-11-07), planned in sprint 4 below:** [34](#34-midi-clock-slave-drift-and-200-bpm-runaway) MIDI clock slave drift (with 30, same setup), [32](#32-autosave) autosave (work gets lost today) and [33](#33-per-note-editing-velocity-probability-and-more) per-note velocity and probability (it absorbs 14 part B and 21, and gives 30's incoming velocity somewhere to go).

**Sprint 4, "MIDI, autosave and notes" (proposed 2026-11-07).** Two releases, so the MIDI fix and the safety net reach the device first.

*V1.13 "MIDI and autosave"* (done, tested on hardware, released as v1.13)
1. ✅ MIDI IN that loses nothing: USART1 RX FIFO or a circular DMA ring, an overrun counter shown on the test page, and a hardware-free parser (`MidiParser.h`) with running status, Note On velocity 0 = Note Off, and a 16-event queue. From [30](#30-midi-inout-velocity-running-status-note-queue-cc); CC input stays for later. (S–M)
2. ✅ Incoming notes play at their velocity; MIDI out sends the velocity that played. From [30](#30-midi-inout-velocity-running-status-note-queue-cc). (S)
3. ✅ Clock slave locked to the incoming ticks (`MidiClock.h`): the playhead never runs ahead of the clock, microsecond tempo measurement, fractional tempo inside; no independent clock out while slaved (forward the incoming ticks or none), doubled ticks rejected. [34](#34-midi-clock-slave-drift-and-200-bpm-runaway). (M)
4. ✅ Autosave, part A: checksum-based change detection, AUTOSAVE OFF/2/5/10/20 min, two alternating reserved files written via rename, `RESTORE AUTOSAVE?` at power-on, autosave before LOAD over unsaved work. [32](#32-autosave). (M)
5. ✅ Hardware test with Loopy Pro → Scarlett: 30 minutes at a fractional tempo in time, no runaway with a MIDI loop set up on purpose, overrun counter at 0 with clock and dense notes, power pulled mid-session restores the autosave. Then package, app (MIDI and autosave explained in their tabs), release.

*V1.14 "Notes"* (done, tested on hardware, released as v1.14). Also in V1.14, asked by the owner: undo/redo ([28](#28-undo-for-bank-edits-lxr)), SONG + pads never turn the chain off, and the left S key (STYLE) became SOLO, with STYLE moved to a field on instrument page 3. After a freeze on the owner's device (cause not found yet): the clock lock no longer speeds up the sequencer timer while stopped, autosave shows SAVE / SDERR and its duration, and a crash now restarts the firmware and leaves a record (`CrashRecord.h`, `System/Crash.log`). The watchdog for stalls that are not faults is built too (6 s, `CRASH 7`, see the status of the crash record). First UX items, also in V1.14: per-note marks and dimmed lanes on the main screen ([38](#38-per-note-settings-and-layer-state-visible-in-the-lanes)) and the Euclid rings view over the lane area ([45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance)). The Song timeline and Routing views followed, and the CPU and MEM monitor. The Filter and EQ curves followed too, and the filters got a 24 dB slope and a real 6 dB one ([50](#50-filter-slopes-24-db-and-a-real-6-db)). Next view: the sample view or the dub mixer.
6. ✅ Per-beat data block after EOF (`BTX`, 4 bytes per beat with room for PITCH), carried through move, rebuild, copy/paste, the bank clipboard, Euclid and record; old songs load at FLAT/100%. [33](#33-per-note-editing-velocity-probability-and-more). (M)
7. ✅ NOTE page with VEL and PROB (plus undo/redo of beat and bank edits, [28](#28-undo-for-bank-edits-lxr)); MIDI recording stores the incoming velocity; ADD + turn changes the whole bank. (S–M)
8. ✅ COND (`A:B`, `!A:B`, `1ST`, `PRE`, `FILL` and negations) with the FILL performance key. (M)
9. ✅ NUDGE. (S)
10. Hardware test, package, app (a Notes tab to try VEL/PROB/COND on a pattern), release.

Every step keeps the rules: hardware-free logic in `Core/Library/Global/*.h` with host tests, `make WERROR=1` clean, and songs from V1.12 load unchanged. Left for after sprint 4: phase B of 33 (PITCH, DECAY per beat), 14 part B (EUCLID VELOCITY, now just a way to fill VEL), CC input from 30, autosave history (32 B).

**After sprint 4 (ideas from the LXR firmware):** [18](#18-swing--shuffle-lxr) swing, [19](#19-choke-groups-lxr) choke groups, [22](#22-live-roll-lxr) live roll, [25](#25-lfo-retrigger-and-free-running-lxr) LFO retrigger, [27](#27-erase-while-recording-lxr) erase while recording. Later, together with [14](#14-euclid-velocity-and-variance) part B (they share one per-beat data extension and one file format bump): [20](#20-parameter-locks-per-beat-lxr), [21](#21-probability-per-beat-lxr), [24](#24-velocity-modulates-a-parameter-lxr).

**UX and signal path (analysis of 2026-11-13, [`docs/ux-and-signal-path-analysis.md`](docs/ux-and-signal-path-analysis.md); mockups in the app's Screen ideas tab).** Suggested order:
1. [37](#37-measure-first-drawing-speed-loop-time-audio-load) measurements, then [38](#38-per-note-settings-and-layer-state-visible-in-the-lanes) and [39](#39-graphic-overviews-note-euclid-song-routing): what V1.10–V1.14 added becomes visible.
2. [42](#42-key-hints-status-line-page-dots-value-popup) and [43](#43-fonts-with-lowercase-and-symbols-colour-roles): the device explains itself.
3. [40](#40-curves-and-cursors-on-the-sound-pages) and [41](#41-live-feedback-layer-meters-and-status-indicators): sound pages and live feedback.
4. Full-area views from [45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance) that need no new engine work (Euclid rings, Song timeline, Routing, Filter curve): the owner wants the big main area used for dedicated views. Then [44](#44-notes-triggered-outside-the-main-loop-draw-budget), [46](#46-sends-a-level-per-layer-into-the-shared-effects-sends-mode) sends with the MIX page, [47](#47-channel-filter-and-drive-per-layer) channel filter, [36](#36-per-layer-panning) A pan, and the MIX view from [45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance).
5. [48](#48-master-eq-stage-stereo-returns-a-third-send-effect) only after the measurements.

The sends, the channel filter and the MIX view are now designed as one dub mixer page ([49](#49-dub-mixer-page-dub-mode)), in phases D1–D5; its own open decisions are listed there. Open decisions for the owner: sends as a per-song mode next to today's chain (recommended) or a replacement; whether the channel filter replaces Filter 1/2; whether a third send effect is worth giving up undo history or a sample slot.

**On hold:** [16](#16-kids-firmware) kids firmware (shape decided, waiting for the owner's go).

**Later:** [3](#3-lfos-cant-modulate-filters-or-effects) (needs 9), together with [24](#24-velocity-modulates-a-parameter-lxr), [35](#35-lfo-destinations-for-the-per-note-settings) and [36](#36-per-layer-panning) part A (one format extension for the new per-layer bytes), [6](#6-routing-extra-effect-slots) (needs CPU measurement), the rest of [10](#10-housekeeping) alongside other work.

---

## LFO and instrument

### 1. LFO-modulated values don't move on the display

**Status: done in V1.10.** While playing, a field with an active LFO (and the layer's STYLE on) shows what the last hit used, in yellow; when stopped it shows the set value again. `layer_playBeat()` stores the values in `LayerPlayData::shownValue`, and `lcd_drawLayerInstLfoValues()` redraws at most 20 times a second. The LFO page playhead is not done.

**What happens.** With an LFO assigned to a layer parameter (level, pitch, start, …), the sound changes, but the field on the instrument page keeps showing the base value.

**Why.** LFO modulation is sample-and-hold at note trigger. `Controller::layer_playBeat()` reads each assigned LFO and computes `nLevel`, `nPitch`, `nStart`, `nEnd`, `nTiming`, `nProbability`, `nResolution`, `nDirection` as **local variables**, applies them to the note (`BeatPlayData`), and keeps nothing. The `lcd_drawLayerInst_*Data()` functions draw `layer.level`, `layer.pitch`, … only.

**Proposal.**
- Store the last applied values per layer, for example in `LayerPlayData` (`lastLevel`, `lastPitch`, …), written in `layer_playBeat()`. That's a few bytes per hit and nothing per sample.
- While a layer has an LFO on a parameter and the sequencer runs, show the last applied value. Either replace the value in a second colour, or show it in the sign box next to the LFO label. Refresh from the main loop at most ~20 Hz, not from the audio interrupt.
- Optional: a moving playhead on the LFO page graph (`lcd_drawLfo_GraphData()`) from `lfo.sampleCounter`.

**Done when.** Level with a sine LFO, playing: the LEVEL field visibly follows each hit. When stopped, it shows the base value again. No flicker, and no change in DSP load (check with `make PROFILE=1`).

### 2. Instrument pitch should step in semitones and octaves

**Status: done in V1.11** (`Pitch.h`, `test_pitch`). −24 to +24 semitones; a fast turn steps to the next octave line; SHIFT still picks the pitch LFO; LFO depth ±12 semitones. Layers from older files keep their exact old pitch (shown as before, e.g. `1.37`) until PITCH is turned, then snap to the nearest semitone. Not done: anti-aliasing above 2× (linear interpolation only, so pitching up more than an octave can sound harsh on bright samples).

**What happens.** PITCH on instrument page 0 is a playback-speed factor from 0.50 to 2.00 in steps of 0.01 (`kLayerPitchDataLibrary`, 151 entries, index 50 = 1.00). So it covers only one octave down and one up, and most values are not musical intervals. Patterning-style use (dial a pitch in semitones, jump by octaves) is not possible.

**Proposal.**
- Musical scale: index = semitones from −24 to +24 (or ±12), factor = 2^(n/12). Shown as `-12`, `+7`, `+12` and so on.
- Encoder steps one semitone; with SHIFT it steps one octave (12). SHIFT on this encoder currently picks the LFO for pitch (`encoder_incValue`, `ENC_INST_0_PITCH`), so a different modifier or a setting is needed; decide on the device.
- LFO on pitch: today it adds up to ±100 table steps. With the new scale, define depth in semitones.
- Check the sample player at factors above 2.0 (the `increment` in `BeatPlayData`, end-of-sample handling, aliasing) before allowing +24.

**Compatibility.** Kits and songs store the pitch index (layer record byte 1). Old files must keep their pitch. Either convert the old linear index to the nearest semitone on load (changes some pitches slightly) or keep both scales with a per-layer flag. Needs item 9 (format version).

**Done when.** Pitch steps in semitones and octaves on the device, old kits sound the same (or as documented), and the table and conversion have host tests.

### 3. LFOs can't modulate filters or effects

**Status: first destinations released in V1.21 (2026-11-24): FREQ and RESONANCE of both filters** (details below the proposal). Effects, the reverb and the EQ are still open.

**What happens.** Confirmed in code: LFOs have exactly eight destinations, all per layer: level, pitch, direction, resolution, start, end, timing, probability (`Layer::lfoLevel … lfoProbability`, applied in `layer_playBeat()`). Nothing connects an LFO to EQ, the filters, the effects or the reverb. This is a missing feature, not a bug.

**Proposal.**
- Module destinations, e.g. filter frequency/resonance, effect parameters A–D and wet, reverb wet. Unlike layer targets these are continuous, so update them per audio block, not per hit.
- Smooth the value per block to avoid zipper noise. For filters, recomputing biquad coefficients per block is the main cost: measure with `make PROFILE=1` (V1.04 worst case: 34% of the block, so there is headroom).
- UI: the module menus have no free encoder slots. Reuse the layer pattern (SHIFT + encoder picks the LFO for that parameter, as instrument page 0 does).
- Files: one byte per assignable parameter; find spare bytes in the kit section or use item 9.

**Done when.** An LFO on filter 1 frequency sweeps audibly with no clicks, UDR/OVR stay 0 in the profile build, and assignments save and load.

---

## Routing, phase 3

Phases 0–2 of the routing design are done (V1.05–V1.09): routing engine, layer OUT, ROUTING page (MIXER twice) with overview, click-free changes, saved routing. The engine and files were built with these next steps in mind.

### 4. Routing: multiple destinations per source

E.g. a layer to MASTER and REVERB at once (dry plus reverb send).

- **Engine:** done. Destinations are bitmasks; `routeBlock()` and the crossfades handle several bits, and `test_routing` covers it.
- **UI:** OUT fields choose one destination. Needs a way to toggle several (e.g. press the encoder to add or remove the shown destination), and the overview shows the first only (`routeFirstNode`).
- **Files:** layer masks are already written (layer record byte 23) but the four old settings (bytes 16–19) are authoritative on load. With the marker present, load byte 23 instead, and keep writing the nearest single entry point to 16–19 for older firmware.

### 5. Routing: send levels

A level per route, so a layer can go to MASTER at full level and to REVERB at 30%.

- Needs a gain per (source, destination) in the scatter step. `routeScatter()` already takes an optional per-sample gain for the crossfades.
- UI: the three empty slots on instrument page 2 (tabs 5–7) were kept free for this.
- Files: bytes 175–179 and 499 of the kit section are reserved.

### 6. Routing: extra effect slots

- **Memory:** SDRAM 0xC0EA6000–0xC0FB9640 (1,128,000 bytes, between the chorus buffers and the images) is not referenced anywhere in the code (static check). Two more effect slots need 960 KB (delay + chorus buffers). Confirm at runtime that nothing writes there.
- **CPU:** measure the worst case with `make PROFILE=1` before and after. Gate: < 80% of the block, UDR/OVR = 0.
- **Routing:** the node count goes from 7 to 9, so masks need more than the 7 bits of a `uint8_t` (use `uint16_t`). Update the file layout and `kRouteDestDataLibrary`.
- **UI:** new effect menus and keys. The keypad has no free menu keys; consider a second page on EFFECT 1/2.

### 7. Routing: open design questions

Carried over from the design document; decide before building:
- User-set module order (e.g. FX 1 before Filter 1): cheap in the engine (an order array), harder to read in the UI.
- Routing presets that can be recalled across songs, or routing per song only (today: per kit/song file).
- Per-layer pan before the master: one multiply per sample per layer in the scatter step.

---

## Bugs and groundwork

### 8. LIMITER setting does nothing

**Status: done in V1.10.** LIMITER is now the output ceiling: the soft-knee clip in `processAudioSend()` is scaled to it. At +0 dB (the default) the output is unchanged.

The mixer's LIMITER (0–10) is saved in the system preset (byte 6), shown and editable, but no audio code reads `mixer.limiter`. The output only has the fixed soft-knee clip (`softKneeClip`, threshold 0.667) in `processAudioSend()`. Either make LIMITER set the clip threshold or a real limiter, or remove the field.

### 9. Song/kit file format version

**Status: done in V1.11** (`FileFormat.h`). Kit section byte 496 = version, 497 = check byte; covers kit and song files. Old files are version 0; a newer file is refused before anything changes. Version 1 = semitone pitch in layer record byte 24.

Kit and song files have a signature but no format version. Several items above change what is stored (pitch scale, multi-destination routing, LFO module targets, fill types). Add a version byte in a spare kit-section byte (and the song section) so new firmware can convert old files and fail cleanly on newer ones. The routing marker (`0xA5` at kit byte 498) is the pattern to follow.

### 10. Housekeeping

- **Fill types:** 15 of 16 possible. The type is stored in 4 bits; a 17th type needs item 9.
- **`ENC_ROUTE_LINEIN_OUT`:** still has encoder handlers but is no longer on the ROUTING page (line-in is set with the mixer's MIXER IN). Remove it or put it back on the page.
- **Releases:** the Release workflow only runs for tags starting with lowercase `v` (`v1.10`). The `V1.04` release has no build attached for that reason.
- ~~**Reproducible release builds**~~ (done in V1.10): the v1.09 release file differed from the local build by 4 bytes of `.data`. Same toolchain packages; the cause was link order, because the Makefile listed sources with `find`, whose order depends on the file system. The lists are now sorted. Rebuilding the v1.09 commit locally gives exactly the file tested on hardware.
- **Vendor warnings:** two GCC warnings remain in FatFs (`ff.c`), both known false positives. Our code is held at zero (`make WERROR=1` in CI).
- **Bootloader:** it ignores update files with a long name (FatFs `_MAX_LFN` 32 says 32+, but a 31-character name was ignored on the owner's device on 2026-11-14), so `package_firmware.py` now enforces ≤ 28. It also takes only the first file it finds: copy one package at a time. (The "cache runs fine" report of that day may have been the old firmware: the 31-character `_dcache` file was ignored, so the cache build is tested again as `_dc`.)
- **Upstream:** offer the fixes and the routing work to Randomwaves/Drumboy-Pro as a pull request from the fork.

---

## Sequencer and samples

### 11. Euclidean rhythm page (EUCLID)

**Status: done in V1.10** (`Euclid.h`, `test_euclid`, `euclid_*` in `Controller.cpp`). On the song page, tap S (right side, L I S row) on its own, or hold S and press the same layer pad again. Fields STEPS, HITS, ROTATE, GRID, MODE; CLEAR restores the layer.

**Today.** The only beat generator is a long ADD press on the Layer Song page, and only when the layer's bank is empty (`layerBeatKeyFlag` is set only when `lastActiveBeatNum == -1`). Each step of the hold runs a fixed preset from `layerSong_generateBeat()`: one beat per bar, two off-beat layouts, then BASIC_4 and BASIC_8 fills on every beat. Nothing is adjustable, and an existing pattern can't be extended. (The EUCLID *fill type* in `Fill.h` is different: it places hits inside one beat, not beats across the bar.)

**Proposal.** A EUCLID page for the selected layer and bank, opened the same way as ROUTING (press the Layer Song key again):
- **STEPS** 1–32, **HITS** 0–STEPS, **ROTATE** 0–STEPS−1, **GRID** (a quantize value from `kQuantizeInterval`, e.g. 1/16 = 200 ticks, since `kMeasureInterval` = 800 per quarter note). The pattern repeats to the end of the song (`songInterval`).
- Changes apply live while the sequencer plays: rebuild the bank's beats and call `layerSong_calculatePlayBeatNum()`, as `layerSong_generateBeat()` does now.
- **MERGE** adds the Euclidean hits to the beats already there. A hit that lands on an existing beat keeps that beat and its fill.
- **CLEAR** restores the bank as it was when the page was opened. Keep a snapshot in a `LayerSongCopy`-style buffer; don't use the copy/paste clipboard.
- Put the distribution (Bjorklund / Bresenham) in a hardware-free header (e.g. `Euclid.h`) with host tests in `02 Software/tests`: hit counts, rotation, known patterns such as E(3,8) = `x..x..x.` and E(5,8).

**Limits to respect.** A bank holds 64 beats (`kBeatLibrarySize`) and 32 fills (`kBeatFillLibrarySize`). 32 steps over several bars can exceed 64, so stop at the limit and show it. Every rebuild must keep beats sorted with correct end intervals (`layerSong_arrangeActiveBeats()`).

**Done when.** E(3,8) and E(5,16) sound right on the device while playing; MERGE keeps the beats and fills already there; CLEAR restores exactly what was there; songs save and load unchanged (the result is ordinary beats, so no file format change).

### 12. Free beat placement on Layer Song

**Status: done in V1.10** (`BeatList.h`, `test_beatlist`). MOVE on tab 6 (or ADD + LEFT/RIGHT), SHIFT ALL on tab 7, short ADD press inserts. Also fixed: recording into a full bank wrote past the beat list, and the old sort skipped the last beat.

**Today.** SHIFT + LEFT/RIGHT (`layerSong_shiftSelectedBeat()`) moves the selected beat one quantize step, but it stops at the neighbouring beat and resets the fill of the moved beat and of the one before it (`setBeatFill(…, 0, 0, 0, 0)`). There is no way to shift a whole layer, and the only way to add a single beat is live recording (`record()`).

**Proposal.**
- **MOVE:** the selected beat steps one quantize step and can pass its neighbours. Take it out, insert it at the new position, re-sort and fix the end intervals (`layerSong_arrangeActiveBeats()`), and keep the selection on the moved beat. Its fill is kept; recompute it for the new length with `layerSong_calculateBeatFill()` rather than clearing it. Show the exact position as bar.beat.16th (e.g. `2.3.4`) while moving.
- **SHIFT ALL:** rotate every beat of the layer's bank by one quantize step, wrapping at `songInterval`. Reversible: rotating back returns the identical pattern, fills included.
- **Insert:** a short ADD press adds one beat in the middle of the gap after the selected beat, snapped to the quantize grid (`layerSong_setBeat()`). A long ADD press keeps its current meaning.
- Put the move, rotate and insert arithmetic on the beat list in a hardware-free header with host tests (wrap-around, passing neighbours, full bank, rotation followed by its inverse).

**Done when.** A beat can move anywhere in the bar while keeping its fill; SHIFT ALL left then right gives back the identical bank; inserting into a full bank (64 beats) is refused with a message; all of it works while playing without glitches.

### 13. Sample preview while browsing

**Status: done in V1.11** (`Preview.h`, `test_preview`). PREVIEW and PREV LEVEL on the Metronome page (tabs 4–5); 256 KB ring in the SDRAM gap at 0xC0EA6000; FatFs `_FS_LOCK` raised to 3. The SDRAM gap was only checked statically (nothing in the code references it); watch for any glitch in the preview that could mean something else writes there.

**Today.** On the instrument page, turning SAMPLE only selects a file (`layerInst_setSampleSelected()` reads its WAV header). To hear it, you have to load it with ADD (`layerInst_setSampleLoaded()`), which replaces the layer's sample, copies the whole file from SD to SDRAM and calls `keyboard_disable()` until it's done. The sample is cut at 5.44 s (`kSampleSize` = 240,000 samples).

**Proposal.**
- When the SAMPLE encoder stops (e.g. 250 ms after the last step), play the selected sample on a separate preview voice. The layer key replays it. The layer's loaded sample doesn't change until ADD.
- Stream the preview from the SD card through a small ring buffer in SDRAM, filled from the main loop in chunks, so even long files start at once and nothing locks the keyboard. Stop the preview when another sample is selected, the menu is left or ADD loads it.
- The audio interrupt only reads the ring buffer. FatFs is not reentrant, so every SD read stays in the main loop. When the buffer runs dry, fade out instead of clicking.
- **PREVIEW** on/off and **PREVIEW LEVEL** in the Metronome menu (which already has its own voice and level). The system preset has no free bytes (all 21 are used), so it needs to grow, and older system files (21 bytes) must still load.
- Measure with `make PROFILE=1`: one more voice plus SD reads while the sequencer plays. UDR/OVR must stay 0.

**Done when.** Turning through samples plays each one after a short pause, including files longer than 5 s; the keyboard never locks while browsing; the loaded sample is untouched until ADD; the preview setting survives a restart; no I2S errors in the profile build.

### 14. EUCLID: velocity and variance

**Today.** Every hit the EUCLID page makes is a plain beat at full velocity (BASIC / FLAT), so the pattern sounds mechanical. Plain beats have only three velocities: FLAT (100), GHOST (50) and MUTED (0), set by the beat's fill PATTERN; the VELOCITY field (FLAT, STEP, DESCEND, ASCEND, RANDOM) only shapes the micro-hits of a complex fill, not single beats. Variance is possible today only indirectly: an LFO on the layer's LEVEL (RANDOM type for humanising) with STYLE on changes each hit, and since V1.10 the instrument page shows the value used.

**Status: part A done in V1.11** (ACCENTS on EUCLID tab 7, `euclidAccents()` in `Euclid.h`). Part B open; the per-beat velocity exists since V1.14 ([33](#33-per-note-editing-velocity-probability-and-more)), so part B is now only a way to fill it from the EUCLID page.

**Proposal**, in two parts:

- **A. ACCENTS field (S, no file change).** A second Euclidean pattern over the hits: ACCENTS 0–HITS spreads that many accents evenly over the pattern's hits (and follows ROTATE). Accented hits stay FLAT (100); the others become GHOST (50). Uses the beat states that already exist, so songs load on any firmware. Tab 7 on the EUCLID page is free for it. Example: E(5,8) with 2 accents gives `X.xX.xx.` (X loud, x ghost; the accents are E(2,5) over the five hits). The device shows ghost hits as `+` (`X.+X.++.`): its font has no lowercase.
- **B. VELOCITY field (M).** Apply the fill VELOCITY modes across the Euclidean hits: FLAT, STEP (100/75 alternating), DESCEND and ASCEND over the cycle, and RANDOM (40–100) for variance; optionally a SPREAD amount (± random per hit, drawn once and stored, so the pattern stays the same on every loop). This needs a velocity per plain beat. The beat's 4-bit level field is unused on plain beats and is already saved and loaded, but the loader resets any level above 4 (`setBeatFill` range check), and older firmware plays all plain beats at FLAT/GHOST anyway. Decide the encoding together with [9](#9-songkit-file-format-version) (file format version), then play plain beats at their stored velocity in the sequencer (`kNumberDataLibrary[...]` multiplier instead of the fixed 100/50/0).
- Put the accent and velocity distribution in `Euclid.h` with host tests (accent spacing, rotation, RANDOM stored per hit, values stay within 0–100).
- The app's Euclid tab gets the same fields, so the result can be heard before building.

**Done when.** On the device, E(5,8) with 2 accents plays two loud and three ghost hits on every loop; with VELOCITY RANDOM the levels vary per hit but repeat identically each loop and survive save/load; older kits and songs sound the same.

### 15. Song mode: chain the banks

**Status: done in V1.12** (`SongChain.h`, `test_songchain`). SONG page: tap the SONG key (the one held to pick banks); fields STEP, BANK, REPEATS, LENGTH, END (LOOP/STOP), CHAIN. Decided: a manual bank pick jumps the chain to the step using that bank; since V1.14 a bank not in the chain plays one loop as a detour and the chain goes on (it used to turn chain play off, which the owner found confusing; `chainManualBank`); STOP keeps the position, RESET goes to step 1. The chain is saved after the song file's EOF (marker `CHN`), so older firmware ignores it and no format version change was needed. Also in V1.12: whole-bank copy/paste on the SONG page (long COPY / PASTE, all 10 layers; clipboard in SDRAM after the preview ring).

**Today.** Each layer has 5 song banks (`kBankLibrarySize`), and the active bank (`activeSongBank`) is the same for all layers. Holding the SONG key and pressing a pair of layer pads picks a bank (pads 1–2 = bank 1 … 9–10 = bank 5). While playing, `layerSong_triggerBank()` arms the change (`bankShiftFlag`, `targetSongBank`) and the sequencer switches at the next loop end; when stopped it switches at once (`layerSong_selectBank()`). Nothing plays the banks in sequence: every change is by hand.

**Proposal.**
- **Chain:** a list of up to 16 steps, each a bank and a repeat count (1–16 loops), for example `1×4, 2×2, 1×4, 3×1`. Optionally an END step that stops, or the chain loops.
- **Playback:** with chain play on, count loops at the loop end (where `bankShiftFlag` is handled today) and, when a step's repeats are done, switch to the next step's bank exactly like a manual trigger. A manual bank press while the chain plays either jumps the chain to that bank's first step or pauses the chain (decide on the device).
- **Page:** a SONG page (e.g. tap the SONG key, the same tap pattern as I and S) with the chain as a list: STEP, BANK, REPEATS, plus INSERT/DELETE step and CHAIN ON/OFF. The top-right area shows the chain with the current step and the repeats left; the bank tabs keep showing the active bank.
- **Transport and sync:** RESET goes back to step 1; STOP keeps the position (or resets, decide). With external sync, follow the incoming clock; loop ends are already counted by the sequencer, so nothing new is needed for sync.
- **Files:** the chain is saved with the song (about 33 bytes: count + 16 × bank/repeats). Needs [9](#9-songkit-file-format-version) so older firmware ignores it and older songs load with chain play off.
- Put the chain stepping (count, advance, END, jump) in a hardware-free header with host tests.

**Done when.** A chain such as `1×4, 2×2, 3×1` plays back by itself with bank changes exactly on loop ends, survives save/load, RESET restarts it, manual bank presses behave as decided, and songs without a chain play as before.

### 16. Kids firmware

**Idea (open, "we will see").** A separate, much simpler firmware for children on the same hardware: few pages, big obvious actions, nothing that can break a kit or song, safe volume.

**Approach to decide first.**
- **A build variant of this firmware** (e.g. `make KIDS=1`), sharing the audio engine, sample player, sequencer, files and bootloader, with a different, reduced UI layer. Recommended: every engine fix reaches both, and the hardware-free headers (`Fill.h`, `BeatList.h`, `Euclid.h`, `Pitch.h`, `Preview.h`) are reused as they are.
- **Or a KIDS MODE inside the normal firmware** (a locked mode entered with a key combination). Simpler to ship (one file), but the full UI code stays reachable, and every new feature has to be hidden from it.
- **Or a firmware written from scratch.** Most freedom, most work; only worth it if the kids version shares little.
- The update file must still match the bootloader's `Drumboy_Pro_Fw?*.bin` pattern and stay within 31 characters (e.g. `Drumboy_Pro_Fw_01_11_kids.bin`, 29). Switching between the normal and the kids firmware is then just flashing the other file.

**First ideas for what it does** (to try with a child before building much):
- Pads play sounds straight away; a fixed set of kits (animals, instruments, voices) chosen with one knob, no instrument/sample browsing.
- A simple loop: press record, play the pads, it repeats; CLEAR erases the loop (with a confirm). Maybe the EUCLID idea as one "make a rhythm" knob.
- One knob each for tempo, volume, and one fun effect (e.g. pitch in octaves, echo).
- Big, colourful screen; no numbers or menus deeper than one level.
- **Safety:** a hard cap on master and headphone volume (`kMaxMixerHpVolume` is 20 steps today), no file deletion, no firmware or SD maintenance actions, settings that can't get stuck.

**Decided (owner, 2026-11-02).** On hold until the owner says go.
- Ages 9–11.
- All the ideas above are in.
- A separate firmware file (the build variant above; switching = flashing the other file).
- Saving is not needed for the proof of concept.

**Still open.** Which kits ship with it, and whether 9–11-year-olds want more than one effect knob (try the POC with a child first).

**Done when.** To be defined once the shape is chosen; a first milestone could be a kids build with pads, kit knob, volume cap and a one-button loop.

### 17. Sample rate conversion (48 kHz and others)

**What happens.** The device plays at 44.1 kHz, but samples at several common rates are not converted, only repeated or thinned out by whole frames, so they play about 8.8% slow (roughly 1.5 semitones low, and 9% longer):

| File rate | What the loader does | Plays as |
|---|---|---|
| 8, 16, 24 kHz | repeats each frame 6, 3, 2 times | 48 kHz content at 44.1 kHz: 8.8% slow |
| 48 kHz | as is | 8.8% slow |
| 96, 192 kHz | keeps every 2nd / 4th frame, no filter | 8.8% slow, and can alias |
| 11.025, 22.05 kHz | repeats 4, 2 times | correct (but stair-stepped, no smoothing) |
| 44.1, 88.2, 176.4 kHz | as is / every 2nd / every 4th | correct (the last two can alias) |

Same rule in the layer loader (`layerInst_setSampleLoaded()`) and the sample preview (`Preview.h`, which copies it on purpose so the preview sounds like the loaded sample).

**Proposal.**
- A hardware-free `Resample.h`: convert any accepted rate to 44.1 kHz with a fractional step (ratio = file rate / 44100) and interpolation (linear at least; a short windowed-sinc or polyphase filter for downsampling 88.2–192 kHz so it doesn't alias). Used by both the loader and the preview, streaming-friendly (keeps its phase between chunks).
- Check the cost: the loader converts once at load (fine); the preview converts in the main loop per chunk (measure, it must still keep up; see the V1.11 throughput fix).
- The 5.44 s limit (`kSampleSize`) then counts in 44.1 kHz samples, so a 48 kHz file holds 8.8% less of its length than today; document it.
- **Compatibility to decide:** kits made with 48 kHz samples were tuned by ear to the slow playback and will sound about 1.5 semitones higher after the fix. Options: accept it (it's the correct pitch), or for files saved before the change (format version 1 or older, `FileFormat.h`) add -1.5 semitones back. Semitone pitch can't express that exactly, so an old-file flag would be needed.
- Related, optional: stereo files use only the left channel today; mixing to mono would keep both sides.

**Done when.** A 48 kHz and a 44.1 kHz recording of the same sound play at the same pitch and length, loaded and previewed; 96/192 kHz files don't alias; host tests for the converter (pitch of a sine at each rate, no clicks at chunk boundaries); the preview still never underruns on 48 kHz 24-bit stereo.

---

## Ideas from the LXR firmware (items 18–29)

Reviewed from the owner's fork of the Erica Synths LXR V2 desktop firmware (MiguelMoraleja/lxr-desktop-app, 2026-11-05). **Licence:** that firmware is GPL-3.0 and Drumboy-Pro is MIT, so its code must not be copied here (it would put the Drumboy firmware under the GPL), and "LXR" / "Erica Synths" are trademarks. Take the ideas only and write our own code. Not taken: the LXR's synthesised drum voices (the Drumboy is sample-based), its second stereo output (no such hardware), a kit per pattern (the Drumboy keeps one kit per song).

### 18. Swing / shuffle (LXR)

**LXR:** one shuffle amount per pattern that delays the off-beat steps. **Today:** only the SWING fill type, inside one beat; nothing swings the whole groove. **Proposal:** a SWING amount per song (or per bank) on the RHYTHM page that delays beats on off-beat 16ths (or 8ths) by a fraction of a step at playback time, without moving the stored beats, so it can be changed live and saved. Applies to fills' micro-hits too. Host tests for the timing.

**Done in the V1.25 test build (2026-12-15, sprint 3 of [78](#78-the-manufacturers-v110-brought-into-our-firmware-plan-of-2026-12-06)):** SWING 50 to 75 % and SWING GRID 8TH / 16TH for the whole song on RHYTHM's second page (GROOVE), at play time, fills included, saved with the song (`Groove.h`, `test_groove`).

### 19. Choke groups (LXR)

**LXR:** open and closed hi-hats cut each other off. **Today:** every layer rings over the others; cheap to add per layer. **Proposal:** a CHOKE group per layer (OFF, 1–4) on an instrument page; a hit fades out (a few ms, no click) any other layer in the same group still sounding. Saved per kit (needs a spare byte; see item 9).

### 20. Parameter locks per beat (LXR)

**LXR:** each step can set up to 2 parameters (e.g. pitch, decay), recorded by turning a knob while recording. The biggest creative gain of the list. On the Drumboy it is per beat, built on the beat list (`BeatList.h`, item 12), and needs a format version bump (item 9 makes that possible). **Today:** parameters only per layer or through an LFO. **Proposal:** up to 2 locks per beat (parameter + value) applied at the hit like the LFO values in `layer_playBeat()`; set by turning an instrument knob while a beat is selected (or while recording). Needs per-beat storage beyond `Beat` (16-bit data is full): extend the song section with item 9; plan together with 21, 24 and 14B.

### 21. Probability per beat (LXR)

**LXR:** a 0–100% probability per step. **Today:** one PROB per layer. **Proposal:** a probability per beat (and per fill micro-hit?) on the song page, rolled at each hit. Same per-beat storage as 20. **Done in V1.14** as CHANCE on the NOTE page ([33](#33-per-note-editing-velocity-probability-and-more)), per beat; a fill plays or not as a whole.

### 22. Live roll (LXR)

**LXR:** hold ROLL and a pad: the pad repeats at a set rate (1/16, 1/32, …) in time with the sequencer, with the step probability applied. **Today:** rolls only as fill types. A performance feature that sits next to fills; apply the layer's PROB to each repeat. **Proposal:** a roll modifier (key combination to choose) + pad repeats the layer at a rate (1/8, 1/16, 1/32, triplets) locked to the tempo while held; while recording, the repeats are written as beats (or as one beat with a ROLL fill).

### 23. Per-layer length / polymeter (LXR)

**LXR:** each track has its own length (e.g. 5 steps against 16). **Today:** every layer loops over the song length. **Proposal:** a LENGTH per layer and bank (in 16ths, up to the song length); the layer's beats wrap at its own length. Larger change for the free-placement beat model (playback pointers per layer, drawing the lane); host-test the wrap.

### 24. Velocity modulates a parameter (LXR)

**LXR:** `modulationNode` sends each hit's velocity to any parameter. **Today:** velocity only changes volume. Pairs with the MIDI velocity fix in 30 (incoming velocity becomes a real value) and is a cheaper first step toward 3 (LFO → filters/FX): the same "modulate a module parameter per hit" plumbing. **Proposal:** per layer, a VELO → destination (pitch, start, filter, ...) and amount, applied at the hit. Needs per-beat velocity (14B).

### 25. LFO retrigger and free-running (LXR)

**LXR:** an LFO can restart on each note of a chosen voice, can run synced or free, and has exponential up/down shapes. **Today:** LFOs are tempo-synced, never restart, and have SIN, TRI, SAW, SQR, RND. **Proposal:** per LFO a RETRIG source (OFF or a layer): a hit on that layer resets the LFO phase; optionally a FREE mode in Hz; add EXP UP and EXP DOWN shapes (`kLfoDataLibrary`, Lfo.h). Small; Lfo.h + `layer_playBeat()`.

### 26. Random step in the song chain (LXR)

**LXR:** each pattern says which pattern comes next, including "random among the previous ones", and switches every N bars. **Today:** song mode is a fixed chain (item 15) whose REPEATS already cover "every N bars". Adding RANDOM as a step type costs almost nothing. **Proposal:** a step's BANK can be RANDOM (any bank, or not the same as the last); `SongChain.h` with a seeded random for tests; file block version 2.

### 27. Erase while recording (LXR)

**LXR:** while recording, hold a key and the hits that pass the play position are erased. **Today:** only CLEAR (one beat or the whole layer). **Proposal:** while recording, hold CLEAR + a layer pad: beats of that layer under the play position are removed as it passes.

### 28. Undo for bank edits (LXR)

**Status: done in V1.14** (`UndoLog.h`, `test_undo`). Multi-level undo and redo (MUTE + LEFT / RIGHT) for every beat and bank edit: 64 entries of one bank each in SDRAM after the bank clipboard (about 185 KB); undo/redo swap the stored bank with the live one under the interrupt lock; a knob gesture (2 s), an EUCLID visit and a recording take are one step; a whole-bank paste is one step of 10 banks. The history is cleared on LOAD, NEW, restore and when MEASURE/BAR/QUANTIZE change the grid. Sound settings (knobs) are not undoable (see the owner's choice, 2026-11-08: note level is enough).

**LXR:** a backup buffer to return a pattern to how it was. **Today:** only EUCLID CLEAR. **Proposal:** one level of undo per bank for destructive edits (paste, EUCLID apply, CLEAR all, SHIFT ALL): snapshot before, a key combination to swap back. The SDRAM gap has room (one bank of 10 layers is ~28 KB, like the bank clipboard).

### 29. New effects: ring modulator, tilt EQ, master saturation (LXR)

**LXR:** ring modulator and compressor on the FX bus, a tilt EQ, and a tube-style saturation on the master. **Today:** 9 effect types in the two effect slots (no ring mod), a 6-band EQ, a soft-knee clip at the LIMITER ceiling. **Proposal:** ring modulator as a 10th effect type; a TILT control (one knob, dark ↔ bright) on the mixer; an optional warm saturation before the output clip. Measure DSP load for each (`make PROFILE=1`).

### 30. MIDI in/out: velocity, running status, note queue, CC

**Status: done in V1.13 except CC input** (`MidiParser.h`, `test_midi`). Running status, velocity 0 = note off, a 16-event queue, notes at their velocity (soft notes record as GHOST until 33), MIDI out with each hit's velocity (FLAT 127, GHOST 64), UART RX FIFO on and receive interrupts above the sequencer timer, receive errors shown as `ERR nnnn` instead of SLAVE on the Rhythm page. CC input still open.

Matters for playing the Drumboy from Loopy Pro (through a Scarlett interface). Checked in the code (`Controller.cpp`: the MIDI byte parser and the inbound processing in the main loop):

- **Velocity ignored:** the parser stores the note-on velocity, but the main loop plays every received note at full level (`layer_playBeat(layerNum, 1.0f)`) and records it as a FLAT beat.
- **Note On with velocity 0** (sent by many controllers instead of Note Off) plays a hit at full level.
- **No running status:** each note must start with its own status byte (`rxNoteOnReadStage` only leaves stage 0 on a status byte), so when a controller omits repeated status bytes, the second and later notes of a run are dropped.
- **One pending note:** a single slot (`rxNoteOnKey` / `rxNoteOnWriteFlag`); a second note arriving before the main loop handles the first overwrites it, so two notes landing together lose one.
- **MIDI out velocity** is always 100 (0x64) in Note On and Note Off.
- **No CC input** at all (the LXR maps its parameters to CC and NRPN).

**Proposal.**
- A hardware-free MIDI parser (e.g. `MidiParser.h`) with running status (data bytes reuse the last channel status; real-time bytes 0xF8–0xFF don't cancel it, other system messages do), note-on velocity 0 = note off, and a small queue (e.g. 16 events) between the UART interrupt and the main loop. Host tests with byte streams: running status runs, interleaved clock bytes, chords, velocity 0.
- Play received notes at their velocity (cubed like the other levels, or as is; decide by ear), and record them with it once per-beat velocity exists (14B); until then, map low velocities to GHOST.
- MIDI out sends the velocity the hit actually played with (fill level × FLAT/GHOST).
- CC input (M): a fixed CC map for the main per-layer parameters (level, pitch, start, end, …) and the mixer, on the receive channel; learn mode later. NRPN not needed at first.

**Done when.** From Loopy Pro: soft and hard notes play at different levels, a fast run with running status plays every note, two simultaneous notes both play, velocity-0 notes are silent, and the MIDI monitor shows the real velocity on MIDI out.

### 31. Kit morph (LXR)

**LXR:** one knob crossfades every sound parameter of the kit toward a second kit; the interpolation is spread over audio ticks, one parameter per tick, so it never spikes the CPU; routing is excluded. **Today:** nothing; a kit is loaded whole. **Proposal:** load a second kit as the morph target (parameters only, not samples: a layer whose sample differs keeps its own), a MORPH knob 0–100% that interpolates level, pitch, start/end, filter, EQ, effect and reverb parameters, updated a few parameters per audio block; routing (OUT and the ROUTING page) and samples stay as they are, which matches the routing design. Host-test the interpolation (endpoints exact, no parameter left half-updated across a full sweep).

### 32. Autosave

**Status: part A done in V1.13** (`Autosave.h`, `test_autosave`). AUTOSAVE OFF/2/5/10/20 min on Metronome tab 6 (system preset byte 23); files `System/File/Autosave_A.rwf` / `_B.rwf` sealed with a trailer instead of written via rename (a cut-short write fails the CRC, the other file survives); SAVE deletes them; LOAD and NEW autosave unsaved work first. Part B open.

**Today.** Nothing is saved unless SAVE is used on the FILE page (`file_saveAction()` → `sd_saveFile()`), so a power cut, a crash or loading another song without saving loses the work. A song file is small (kit 1,500 bytes + 10 layers × 1,286 bytes + the 38-byte chain block, about 14 KB) and is written in one go with the keys disabled (`keyboard_disable()`), so a save takes tens of milliseconds. The system and encoder presets already use a "dirty flag, save later" pattern (`systemPresetSaveFlag`).

**Proposal**, in two parts:

- **A. Simple autosave (M).**
  - **When something changed:** instead of hooking every edit, keep a checksum of the song state (kit block, the song banks, routing, chain) and compare it every minute; the STM32H723 has a hardware CRC unit, and 14 KB takes well under a millisecond. Changed since the last save (manual or auto) = dirty.
  - **When to write:** an AUTOSAVE setting on the Metronome/system page: OFF, 2, 5, 10 (default), 20 minutes, stored in the system preset (byte 23, growing it to 24 bytes the way the preview bytes did). Write only when dirty and safe: not recording, no precount, no load or save in progress; while playing, at a loop end, so the short SD write never lands in the middle of the user's gesture. Decide on the device whether writing during playback is inaudible (the audio runs in the interrupt, so it should be); if not, autosave only while stopped plus once on STOP.
  - **Where:** never over the user's numbered slots. A reserved file outside the 1–99 library (e.g. `Song/Autosave/AUTO_A.rwf` and `AUTO_B.rwf`), written alternately, each first to a `.tmp` name and then renamed, so a power cut during the write always leaves the previous good copy. Each file also records the slot it came from and a running sequence number (the board has no battery-backed clock, so no wall-clock time).
  - **Restore:** at power-on, if the newest autosave is newer than the last manual save, show `RESTORE AUTOSAVE?` (YES loads it like a song file, NO keeps the normal start). It also appears as an AUTOSAVE entry on the FILE page, so it can be loaded and then saved into any slot.
  - **Safety net for LOAD:** loading another song while the current one is dirty writes an autosave first.
  - Hardware-free logic (`Autosave.h`): the timer and dirty decision, which of A/B to write, which is newest, the restore decision, with host tests (power cut mid-write simulated by an unrenamed `.tmp`, sequence wraparound, setting OFF).
- **B. History and branching (M–L), later.** Keep the last N autosaves per song slot (e.g. 8, as a ring in `Song/Autosave/NN/`), browsable on the FILE page with their age in minutes and the slot they belong to. Loading one and saving it into a new slot is the "branch"; the autosave history then follows the new slot. Pairs with [28](#28-undo-for-bank-edits-lxr) (undo inside a session); autosave covers the time between sessions.

**Done when.** With AUTOSAVE 10, editing and then pulling the power loses at most 10 minutes of work; the next power-on offers the restore; pulling the power during an autosave write still leaves a loadable autosave; manual slots are never touched by autosave.

### 33. Per-note editing: velocity, probability and more

**Status: phase A done in V1.14** (`BeatNote.h`, `test_beatnote`). Stored in the Beat itself in 3 bytes (velocity + a 16-bit word: chance in 5% steps, 51 conditions, nudge ±12 steps of 2 ticks), because internal RAM is tight (Beat 8 → 10 bytes, about 4 KB left); the BTX block is sparse (7 bytes per beat with settings) and matched by start on load. !A:B only for B up to 4 and no NEI, to fit 6 bits. Phase B (PITCH, DECAY) needs RAM: move the song banks to SDRAM first.

**Today.** A beat (a note on Layer Song) has a start, a fill (type, pattern, time, level) and an active flag, stored in 4 bytes per beat in the song file (257 bytes per bank per layer). Plain beats only have FLAT (100), GHOST (50) and MUTED (0). Probability exists only per layer (PROB). Incoming MIDI velocity is ignored ([30](#30-midi-inout-velocity-running-status-note-queue-cc)), and MIDI out always sends 100.

**Proposal.** One per-beat extension that several items need, done once:

- **Data:** four extra bytes per beat: VELOCITY (0–127), PROBABILITY (0–100%), CONDITION (7 bits, see phase A) and NUDGE (signed ticks), with PITCH in a fifth byte when phase B starts; reserve the room now so the block version only changes once. In memory next to `beatLibrary`; in the file as a block after the song's "EOF" with its own marker (e.g. `BTX`), the same trick as the song chain: older firmware stops at "EOF" and ignores it, and a file without the block loads with velocity from FLAT/GHOST/MUTED and probability 100%. About 13–16 KB per song for 10 layers × 5 banks × 64 beats × 4–5 bytes. Bank copy/paste, the bank clipboard, BeatList moves and rebuilds, EUCLID and record must carry the new fields along with the beat.
- **Editing on the device:** on Layer Song, with a beat selected (the MOVE cursor from 12), a NOTE page with tabs VEL, PROB, COND, NUDGE (later PITCH) for that beat; ADD + turning the encoder changes all beats of the bank at once (relative), for quick humanising. The pattern line can show low-probability beats differently (the font has no lowercase, like the `+` ghost hits).
- **Playback:** the sequencer plays a plain beat at its stored velocity, rolls its probability at each loop (combined with the layer's PROB), and MIDI out sends the velocity actually played.
- **Recording:** live and MIDI-in recording store the velocity that came in (needs 30's velocity fix); pads record at FLAT.
- **What the Elektron step sequencer (Digitakt / Digitakt II) offers, compared** (researched 2026-11-07; Elektron's names, used here only as reference):
  - Per-step velocity, probability (1–100%), trig conditions, micro timing, retrig, note/pitch, note length, parameter locks, trigless lock trigs, slide (Digitakt II), sample/sound locks, per-track length and speed, swing, a Euclidean generator per track, and a FILL performance mode.
  - The Drumboy already has: retrig and more (the fills: ROLL, RATCHET with ACCEL/DECEL, TRIPLET…, with VELOCITY modes DESCEND/ASCEND/RANDOM), a muted step (MUTED), Euclid (11), coarse beat moves (12).
  - Elsewhere in this backlog: parameter locks, trigless locks and slide → [20](#20-parameter-locks-per-beat-lxr); per-layer length → [23](#23-per-layer-length--polymeter-lxr); swing → [18](#18-swing--shuffle-lxr).
  - Left out for now: sample lock (each layer holds one sample in SDRAM), the NEI condition (neighbour track).
- **Phase A, the core (this item):**
  1. **VEL** 0–127.
  2. **PROB** 0–100%, combined with the layer's PROB.
  3. **COND:** `A:B` (plays on loop A of every B, up to 8:8) and its negation `!A:B`, `1ST` / `!1ST` (first time the bank plays since START or a bank change), `PRE` / `!PRE` (the previous conditioned beat of this layer played / did not), `FILL` / `!FILL` (plays only while a FILL key is held / only while it is not; shown as `FKEY` / `!FKEY` on the device so it isn't mistaken for the layer's FILL switch). FILL needs a performance key: hold a key combination (e.g. ADD + PLAY) while playing. The loop counter per layer and bank resets on START and on a bank change (song chain steps included).
  4. **NUDGE:** micro timing, a signed offset of up to ± half a quantize step applied at playback. The beat keeps its place in the beat list, so moves, Euclid and copy/paste are unaffected. Resolution: the sequencer tick (800 per quarter, 200 per 16th), finer than Elektron's 1/384 of a step.
- **Phase B, toward parameter locks (after A is tested):** **PITCH** per beat in semitones (reusing `Pitch.h`), then **DECAY / LENGTH** per beat, then the full parameter locks of [20](#20-parameter-locks-per-beat-lxr).
- **Ties to other items:** this is the storage that [14](#14-euclid-velocity-and-variance) part B (EUCLID VELOCITY / RANDOM spread) and [21](#21-probability-per-beat-lxr) (probability per beat) were waiting for, and the base of [20](#20-parameter-locks-per-beat-lxr) (parameter locks). EUCLID can then fill VEL and PROB with its own patterns.
- Hardware-free code (`BeatExt.h` or inside `BeatList.h`): the block's read/write with checks, carrying the fields through move/rebuild/copy, the probability roll and the condition logic, with host tests (old file without the block, round trip, a move keeps each beat's velocity, probability 0/100 exact, condition "1:4" plays exactly once in four loops).
- The app gets a tab to try velocity and probability on a pattern before building.

**Done when.** On the device a single beat can be set to velocity 30 and probability 50%, it plays softly about half the time, a beat with `1:4` plays exactly once every 4 loops and one with `FILL` only while the FILL key is held, a nudged beat plays measurably early/late, its settings survive move, copy/paste and save/load, MIDI recording keeps the played velocity, and the same song still loads (and plays at FLAT/100%) on V1.12.

### 34. MIDI clock slave: drift and 200 BPM runaway

**Status: done in V1.13** (`MidiClock.h`, `test_midi`: 10 minutes at 97.43 BPM with ±1 ms jitter stay within one clock, echoed clocks ignored, lost clocks counted, tempo changes followed). While following MIDI clock the Drumboy sends no MIDI clock or transport of its own; the sync jack follows the incoming clock.

**Reported (V1.12).** Setup: Loopy Pro → Scarlett → MIDI IN, sending clock, transport and notes. (1) The Drumboy ran away at 200 BPM; the owner traced it to a MIDI loop sending signals back into the system. (2) Even without the loop it slowly drifts out of sync, "as if the signal did not arrive continuously".

**What the code does (checked).**
- **The clock only sets the tempo; it never steers the playhead.** On 0xF8 the UART handler (`receiveMidiCommand()`) counts 48 ticks, measures them with `HAL_GetTick()` (1 ms) and computes an **integer** BPM (`rxClockBpm`). The main loop applies it with `rhythm_setTempo()`, which only changes the period of the sequencer timer TIM15. After START the sequencer runs free on its own timer; the incoming ticks never move the play position again (`rxClockTickPhase` is only used to start on a beat). So any difference between the two tempos accumulates until the next STOP/START.
- **Integer tempo.** `rhythm.tempo` is a `uint8_t`. Loopy Pro's tempo is often fractional (it comes from the length of the first loop, e.g. 97.43 BPM). Running at 97 instead of 97.43 is 0.44% slow: a 16th note behind after about 57 beats, well under a minute. When the real tempo sits near .5, the measurement flips between two values every 2 beats.
- **Timer rounding.** `playTimerPeriod = 60,000,000 / (tempo × 800)` in whole microseconds (TIM15 at 1 MHz): exact at 120 or 125 BPM, but e.g. 133 BPM gives 563 µs instead of 563.9 (0.16% fast). This adds to the drift even when the master's tempo is a whole number.
- **Lost clock bytes would make it worse.** MIDI IN (USART1) receives one byte per DMA transfer and re-arms in the completion callback, with the UART FIFO disabled. That interrupt has the same priority as the sequencer timer (preempt 2) and below audio and SD (preempt 0). If it is held off for longer than about two byte times (640 µs), the UART overruns and bytes are lost; `HAL_UART_ErrorCallback` re-arms it, so it recovers silently. Lost 0xF8 bytes read as a slower tempo; lost note bytes drop notes. Not confirmed on the device yet. Count the overruns to check: add a counter in the error callback and show it on the test page.
- **Clock out while slaved enables the loop.** MIDI OUT clock (`txClock`, TIM4 at the Drumboy's own tempo) is independent of MIDI IN clock (`rxClock`), so a slaved Drumboy keeps sending its own clock. If anything echoes MIDI OUT back to MIDI IN (MIDI thru in Loopy Pro or the interface routing), the input sees roughly twice the ticks, measures about twice the tempo, clamps at `kMaxTempo` = 200 and sends 200 BPM clock back: the runaway.

**Proposal.**
1. **Lock the playhead to the incoming clock (the real fix).** While slaved to MIDI clock, the sequencer may advance only as far as the clock allows: tick k since START corresponds to position k × 800 / 24 sequencer ticks (33⅓, so keep the fraction). The timer runs about 1% faster than the measured tempo and waits at the allowed position until the next 0xF8. It can never get ahead, and it is never more than one clock tick (1/24 beat) behind. A clock tick that arrives early lets it catch up at once. Song position after CONTINUE: keep the counter. Measure the tempo with microsecond timestamps (DWT cycle counter or a free-running timer) averaged over 24–48 ticks. Keep a fractional tempo internally for the timer, the delay effects and the LFOs; the screen can still show whole BPM.
2. **No echo loop.** While MIDI IN clock is on, MIDI OUT clock either forwards the incoming ticks (true thru) or is off. It never sends a second, independent clock. Ignore 0xF8 that arrive impossibly fast (more than 2× the measured rate) as a safety net.
3. **Robust MIDI IN.** Enable the USART1 RX FIFO, or move to a circular DMA ring read by the parser (this fits the parser and queue planned in 30), so no byte is lost while higher-priority interrupts run. Count overruns for diagnostics.
4. Hardware-free logic (`MidiClock.h`): tempo estimation from timestamps, the allowed-position rule, start/stop/continue, rejection of doubled ticks. Host tests: a fractional tempo (97.43 BPM) for 10 minutes stays within 1/24 beat; jittered ticks (±1 ms); one dropped tick; doubled ticks from an echo; tempo changes.

**Done when.** Slaved to Loopy Pro at a fractional tempo for 30 minutes, the Drumboy stays in time (by ear and on a recording, against a click from Loopy). With a MIDI loop deliberately set up, it neither runs away nor doubles its tempo. The overrun counter stays at 0 with clock and dense notes coming in together.

**Workarounds until then.** Turn the Drumboy's MIDI OUT clock off while it is slaved (or turn MIDI thru off in Loopy Pro) to avoid the loop. Set Loopy Pro to a whole-number tempo, preferably one that divides evenly into the timer (120, 125, 100, 150…); this reduces the drift but does not remove it. STOP/START from Loopy realigns it.

**Update V1.16, built and released (hardware test of the thru pending):** MIDI thru of the real-time bytes (`midiThruForwards` in `MidiParser.h`, `midi_thru`, host test in `test_midi`). With SYNC on MIDI IN and on MIDI OUT, an accepted incoming clock tick and the transport bytes (start, continue, stop, reset) are passed on to MIDI OUT from the receive interrupt; the Drumboy sends no clock or transport of its own while it follows (already so since V1.13). A tick the clock lock rejects as too fast is not passed, so a loop through an interface dies out. Notes and controllers are not passed on: the Drumboy plays incoming notes and sends its own, so forwarding them could double.

**LFO overview, released in V1.21 (2026-11-24; not yet heard on the unit; owner's go 2026-11-23; `LfoView.h`, `LfoScreens.h`, `test_lfoview` with 2732 checks, `lcd_drawLfoViewData`; also in the app's Screen ideas tab):** while the LFO page is open the lane area shows the ten LFOs as rows (number, small wave, how many things it moves), the selected one as a big wave with a phase dot, and a USED BY list of every layer field and filter field that follows it, each with a bar of its value now. Reads existing tables only; the small graph with the period stays in the corner; read-only (assign with SHIFT + turn). **Found while building it: INVERT never reached the sound** (only the picture flipped); every LFO reader now takes the wave through `lfoTableValue` (1 - value when inverted), the filter LFOs too. **Done when** (on the unit): the page shows ten rows with the right counts, the selected LFO's wave and USED BY list match what the fields say, the dot moves in time while playing, INVERT on a level LFO now inverts what you hear, and the CPU bar does not climb with the page open.

### 35. LFO destinations for the per-note settings

**Asked by the owner (2026-11-08):** can VELOCITY, CHANCE, CONDITION and NUDGE (NOTE page, [33](#33-per-note-editing-velocity-probability-and-more)) be moved by an LFO?

**Today.** No. They are fixed values stored in each beat. The layer's LFO slots (LEVEL, PITCH, DIRECTION, RESOLUTION, START, END, TIMING, PROB, only while the layer's STYLE is on, sampled at each hit) get close:
- LFO → LEVEL multiplies with each note's velocity.
- LFO → PROB is a second roll on top of each note's chance.
- LFO → TIMING only delays hits.

**Proposal.**
- **New LFO destinations per layer:**
  - **NOTE VEL:** an offset to each note's velocity, so accents keep their order and the line breathes.
  - **CHANCE:** an offset to each note's chance, applied before the roll.
  - **NUDGE:** an offset in both directions, unlike TIMING, clamped to ±12 % of a 16th like the field.
- **No CONDITION destination:** conditions are on/off rules per loop, not a scale.
- **Where the offsets apply:** at playback, in `note_plays` and in the level and due-time computation (`BeatNote.h`). The beats themselves don't change, so turning the LFO off gives the written pattern back.
- **Applies to:** plain beats and fills alike, like the fields. Only while STYLE is on, like the other LFO slots.
- **Depth:** the existing LFO DEPTH, mapped to a fixed full-scale range per destination (e.g. ±64 velocity, ±50 % chance, ±12 nudge steps).
- **Storage:** the layer record in the kit block is full (25 bytes per layer: 0–22 parameters and LFO slots, 23 routing, 24 semitones). The three new LFO slot numbers need a format extension. Either:
  - a kit block after the song's BTX block (same "older firmware stops before it" trick), or
  - a format version bump together with [3](#3-lfos-cant-modulate-filters-or-effects) and [24](#24-velocity-modulates-a-parameter-lxr), which also add modulation slots.

  Doing all three at once costs one format change instead of three.
- **UI:** a fourth layer instrument page (LFO slots for NOTE VEL, CHANCE, NUDGE, and later the [3](#3-lfos-cant-modulate-filters-or-effects) destinations), or extra fields on instrument page 3.
- **Tests:** hardware-free offset math in `BeatNote.h` with host tests (clamping at 1/127, 0/100 %, ±12; depth 0 = no change; nudge offsets keep neighbours from swapping, so the ±12 limit stays).

**Done when.** A RANDOM LFO on NOTE VEL makes a straight 16th hi-hat vary in loudness while its accents stay louder than the rest; a SINE LFO on CHANCE thins the layer out and fills it back over the LFO's period; with the LFO off or STYLE off the pattern plays exactly as written; songs from V1.14 load unchanged.

### 36. Per-layer panning

**Asked by the owner (2026-11-08).**

**Today.**
- **One PAN only:** the Mixer page has a single PAN (0–40, centre 20, `mixer.pan`, saved in the system preset and the song's kit block). It is a balance on the whole output: `mixer.volumeLeftFloat` and `mixer.volumeRightFloat` are applied at the very end of `processAudioBlock`, after the reverb.
- **Mono up to the reverb:** layers are summed into one channel and EQ, filters and effects process mono ("copy mono accumulation to stereo output" when an effect is bypassed).
- **The reverb is the only stereo:** its SURROUND makes the right side. There is no per-layer or per-note pan.

**Proposal**, in three parts:

- **A. Pan on the direct path (S–M), first.**
  - **Field:** a PAN per layer (e.g. 0–40 like the mixer, constant-power law) on an instrument page.
  - **Where it acts:** only on what a layer sends straight to MASTER (layer OUT = MASTER in the routing patch). Those layers are summed into a separate left/right direct bus, added to the output before master volume and the mixer PAN.
  - **Other routes:** layers routed through EQ, filters or effects stay centred, as now. The field shows that when the layer's OUT isn't MASTER, e.g. the header dimmed like unused modules on the ROUTING page.
  - **CPU:** two gains per active layer per sample, plus one stereo sum.
  - **Storage:** one byte per layer. The layer record in the kit block is full (25 bytes), so it needs the same format extension as [3](#3-lfos-cant-modulate-filters-or-effects), [24](#24-velocity-modulates-a-parameter-lxr) and [35](#35-lfo-destinations-for-the-per-note-settings): do them together, one change.
  - **Old songs:** load centred, so they sound the same.
- **B. Stereo all the way (L), only after measuring.**
  - **Change:** the whole chain processes left and right, and PAN works for every route.
  - **Cost:** roughly doubles the DSP cost of EQ, filters and effects. V1.04 worst case was 34 % of the audio block, more since routing.
  - **Gate:** measure with `make PROFILE=1` first, against the gate of [4](#4-routing-multiple-destinations-per-source) (< 80 % of the block, UDR/OVR = 0).
  - **Effects:** some (delay, chorus) could become true stereo; others may need to stay mono to fit.
- **C. Modulation, on top of A or B.**
  - **Auto-pan:** an LFO → PAN slot per layer, in the same new LFO page as [35](#35-lfo-destinations-for-the-per-note-settings).
  - **Pan per note:** a PAN on the NOTE page. Beats have no room left (RAM about 4 KB free since V1.14), so this waits until the song banks move to SDRAM, like phase B of [33](#33-per-note-editing-velocity-probability-and-more).

**Tests.** Hardware-free pan law (`Pan.h`) with host tests: centre −3 dB per side, the ends fully one side, monotonic, and sums that don't clip more than today.

**Done when (A).** Hats panned left and a shaker panned right are heard on their sides through headphones while kick and snare (through the EQ) stay centred. The mixer PAN still balances everything. CPU is measured before and after. Songs from V1.14 load centred and sound the same.

---

## UX and signal path (items 37–53)

From the analysis in [`docs/ux-and-signal-path-analysis.md`](docs/ux-and-signal-path-analysis.md), which has the facts about the screen (960×540, 16-bit colour, drawn directly, no frame buffer), the layout, the cost estimates and the reasoning. The codes in brackets (U1, E2, S1…) are that document's. Mockups of the proposed screens, drawn with the device's own fonts and frame, are in the app's **Screen ideas** tab. Nothing here was measured on the device: item 37 comes first.

### 37. Measure first: drawing speed, loop time, audio load

[E1, S0, analysis section 5.] Every size and viability claim in items 38–48 rests on estimates.

- **Drawing benchmark** on the test page: fill, text and image speed in megapixels per second (DWT cycle counter).
- **Main-loop pass time** while idle, while playing, and during a full lane redraw; shown like the DSP profile.
- **Audio load today** on full songs with `make PROFILE=1`: average, peak, UDR/OVR. The last figure is 34% worst case at V1.04, before the routing engine.
- **Data cache experiment** (separate): is `SCB_EnableDCache()` safe with the DMA buffers for audio, SD and MIDI, and what does it save.

**Done when.** The four numbers are in this file, and a draw budget per main-loop pass is set from them.

**Status: the audio load is now on screen in every build** (V1.14, `LoadMeter.h`, `test_loadmeter`): the CPU bar in the top-right box shows the worst audio block of the last quarter second as a share of the block time, with its percentage, magenta from 80%. So the audio-load figure can be read on real songs without a special build; `make PROFILE=1` still adds average, peak, maximum and the I2S error counts as text. Open: the drawing benchmark, the main-loop pass time and the data-cache experiment.

### 38. Per-note settings and layer state visible in the lanes

[U1, U6.] **Today:** a beat with velocity 20, chance 30% and a condition looks the same as a plain beat; a muted or non-soloed layer differs only by a 10 px box.

- **Beats** (`lcd_drawBeat`): height or brightness = velocity; hollow = chance below 100%; a dot above = has a condition; drawn at its nudged position.
- **Lanes:** a muted layer, or a layer silenced by another layer's solo, is drawn dimmed (name and beats).
- Hardware-free helper for the beat's look (velocity → height, flags) with a host test.

**Done when.** On the main screen you can tell loud from soft beats, see which beats are uncertain or conditional, and see at a glance which layers sound.

**Status: built in V1.14, tested on hardware, released in V1.14** (`LaneView.h`, `test_laneview`). Height = velocity (FLAT 9 px, GHOST 6 px, velocity 1 = 2 px), hollow = chance below 100%, a yellow dot above = condition; a layer that is muted or silenced by a solo is drawn in dark gray (number, name, beats). A beat without note settings looks as before. Open: drawing a beat at its nudged position (a nudge is at most 2 px on a 32-step loop).

### 39. Graphic overviews: NOTE, EUCLID, SONG, ROUTING

[U2–U5.] The 325×60 area on tabs 2–3 shows text on these four pages.

- **NOTE:** one bar per beat (height = velocity, hatch = chance, tag = condition), the selected beat highlighted. 64 beats fit at 5 px each.
- **EUCLID:** the pattern on a ring (radius about 28 px) with hits, accents and rotation, next to the linear row.
- **SONG:** one block per chain step, width = repeats, colour = bank, the playing step highlighted with its loop count.
- **ROUTING:** boxes for EQ, F1, F2, FX1, FX2, REV, OUT joined by lines; modules nothing feeds are dimmed.

**Done when.** Each page can be read without parsing text, and the drawing stays inside the 325×60 area and the draw budget from 37.

### 40. Curves and cursors on the sound pages

[U7–U13.] Computed in the main loop when a field changes (no audio cost). The Filter, EQ, effect and reverb pages use all eight fields, so their graphics go in a panel over the song part of the top three lanes (about 623×90 px) while the page is open, and those lanes are redrawn on leaving. The LFO and instrument pages keep their 325×60 area.

- **Filter:** response curve from type, cutoff, resonance and slope (magnitude at about 160 frequencies).
- **EQ:** the six bands summed, a marker per band.
- **Compressor / expander:** transfer curve; a live gain-reduction bar (needs a value from the audio interrupt, see 41).
- **Delay:** taps on a beat grid. **Reverb:** pre-delay gap and decay slope.
- **LFO:** a phase dot moving on the existing shape while playing, and the list of what the LFO modulates.
- **Sample waveform:** play cursor, start and end handles, direction.
- Curve maths in hardware-free headers with host tests (known filter magnitudes at known frequencies).

**Done when.** Turning CUTOFF or an EQ gain moves the curve as you turn, also while playing, with no audio glitches.

**Status: the filter curve is built in V1.14 as a full-area view** (see [45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance)), tested on hardware, released in V1.14. The EQ curve is built too. Open: cursors on the effect and reverb pages.

### 41. Live feedback: layer meters and status indicators

[U14–U18, E4.]

- **Meter taps in the audio interrupt:** peak per layer per block (one compare per sample), gain reduction of the compressor and limiter; read and reset by the main loop.
- **Layer meters** in the lanes with a clip mark. The master already has the two 12-LED meters.
- **Indicators** in the strip between the top menu and the lanes: MIDI in / out / clock (locked or free, tempo with decimals, error count), unsaved-changes dot and time since the last autosave, undo depth.

**Done when.** Each layer's level is visible while it plays, and the strip shows MIDI, save and undo state without opening a page.

**Status: layer meters and part of the strip built in V1.15, tested on hardware, released in V1.15** (`StatusLine.h`, `test_statusline`): a peak tap per layer in the audio interrupt (one compare per sample), a 22 x 4 px bar in each lane, 25 times a second; the strip shows the MIDI clock tempo and the autosave age. Open: the compressor and limiter gain reduction, the unsaved-changes dot and the undo depth.

**Status: a first indicator is built in V1.14** (asked by the owner with a picture of it): CPU and MEM bars in the top-right box of every page (`lcd_drawMonitor`). MEM is the loaded samples as a share of the ten sample slots. The rest is open.

### 42. Key hints, status line, page dots, value popup

[U19–U22.] The confusion met while testing V1.14 (two S keys, hidden combinations, FILL meaning two things, a 5-character status spot) is about finding functions, not about missing ones.

- **Key-hint line:** while ADD, M, F, S, SONG, L, I, the right S or the encoder key is held, show what the other keys do on the current page (a table per page and modifier, in flash).
- **Status line** instead of the 5-character spot: "UNDO: MOVE", "CHAIN: BANK 3 FOR 1 LOOP", "FKEY HELD", "SAVING".
- **Page dots** for pages that cycle (instrument 1/2/3, song / EUCLID / NOTE).
- **Value popup** while a knob turns: name, value, unit and a bar for the range.

**Done when.** Holding any modifier shows its combinations for the current page, and every action confirms itself in words.

**Status: key hints built in V1.15, tested on hardware, released in V1.15.** While M, F, the left S, I, the right S or SONG is held, the status line (right aligned, 5x7 font, in the strip) says what the other keys do with it. The hints are the same on every page; a table per page is open. Not built: the line replacing the 5-character spot (UNDO, COPY, FULL stay there), page dots, the value popup.

### 43. Fonts with lowercase and symbols; colour roles

[U23, U24.]

- **Glyphs:** lowercase for the 7×9 and 10×14 fonts, and symbols (arrows, note, mute, solo, lock, ghost). About 256 KB of flash is free. Removes workarounds such as `+` for ghost hits and uppercase-only text.
- **Colour roles:** one colour per meaning (header, value, status, error, selected, modulated), and optionally a colour per layer, applied across all pages.

**Done when.** `X.xX.xx.` shows as written on the EUCLID page, and the same colour always means the same thing.

### 44. Notes triggered outside the main loop; draw budget

[E2, E3.] **Today:** pad and MIDI-in notes are triggered from the main loop, the same loop that draws, reads keys, writes to the SD card and runs autosave, so anything slow there delays notes.

- **Trigger notes from an interrupt** (a short timer tick reading the MIDI note queue and the pad events), keeping recording and undo capture in the main loop.
- **Draw budget:** a small queue of dirty regions, drawn a few per pass, so a large redraw never holds the loop.
- Check the shared state touched by `layer_playBeat` (it already runs from the sequencer interrupt) and the recording path.

**Done when.** A note from Loopy sounds at the same time whether or not an autosave, a bank redraw or a sample load is running; the loop-time figure from 37 stays under the budget during a full redraw. Required for 45.

### 45. Full-area views: MIX, note editor, sample editor, patchbay, performance

[U25–U29.] **Owner's direction (2026-11-13): the dedicated visualizations should use the big main area**, where the ten lanes are (920×310), not only the small 325×60 spot. While a feature's page is open, the lane area shows that feature; leaving the page redraws the lanes. Mockups of each are in the app's Screen ideas tab.

- **Euclid rings:** the ten layers as rings around one centre with the playhead as a clock hand, the selected layer highlighted, and every layer's pattern as a row beside it (different lengths compare at a glance).
- **Song timeline:** the chain across the full width (step width = repeats, the playing step and loop marked) and all five banks as thumbnails of their ten lanes.
- **Routing:** the modules along the top joined as patched, one row per layer with a mark under the module it enters; with sends (46) each mark becomes a level bar. This is the patchbay.
- **Filter and EQ curves:** the response over the whole area (both filters, cutoff marked); replaces the three-lane panel of [40](#40-curves-and-cursors-on-the-sound-pages).
- **Sample:** the waveform at full width with START and END handles, the unused part dimmed, a play cursor; later zoom and slices. The waveform shown today has 60 points, so this needs a pass over the sample in SDRAM.
- **MIX view:** the ten lanes as channel strips: level, pan, sends and filter as bars with live meters ([41](#41-live-feedback-layer-meters-and-status-indicators)). The home of the sends (46).
- **Note editor:** one layer across the full width, beats as blocks, a velocity lane and a chance lane below.
- **Performance view:** large mute and solo states, chain progress, bar counter and tempo.

**Cost.** Opening such a view draws the whole area once (about 285,000 pixels, like a bank change today), then only what changes: a playhead, a bar, a handle. That does not need [44](#44-notes-triggered-outside-the-main-loop-draw-budget). Continuous animation of the whole area does. Measure the page-open time in [37](#37-measure-first-drawing-speed-loop-time-audio-load) first.

**Order.** Euclid rings and Song timeline first (the data exists, no new engine work), then Routing and the Filter curve, then MIX with 46, then the editors.

**Status: Euclid rings built in V1.14, tested on hardware, released in V1.14** (`LaneView.h`, `lcd_drawEuclidView`). While the EUCLID page is open the lane area shows the ten layers as rings (layer 1 outside, one turn = one loop from the top, the selected layer cyan with its grid as ticks, larger dots for louder beats) and every layer's beats as a row with its count. The playhead is a marker that orbits outside the rings and one above the rows, not a clock hand: a hand would have to be erased and redrawn across all the dots. Everything that draws into a lane is held back while the view is shown (`laneViewHidden()`) and asks for a refresh of the view instead, at most every 80 ms; leaving the page redraws the lane frames, measure marks and lanes (`lcd_restoreLanes`). The mechanism is now general (`lcd_drawLaneView`, `lcd_updateLaneView`): a page names its view, the view redraws only what changed. To check on the device: how long the view takes to open and to refresh while a knob turns, and whether pads still feel immediate meanwhile.

**Also built in V1.14, tested on hardware, released in V1.14:**
- **Song timeline** (`lcd_drawSongViewData`): the chain as boxes as wide as their repeats (the selected step cyan), a bar in the playing loop that fills in yellow, a line back to the start for LOOP or a stop mark, a status line (step, loop, what comes next, also a detour), and the five banks as thumbnails. A thumbnail is redrawn only when its beats or its colour change (a fingerprint per bank), so a bank change at a loop end redraws two thumbnails, not five.
- **Routing** (`lcd_drawRoutingViewData`): the six modules and the master as boxes joined as patched (next module: a line between the boxes; further: over them, each module at its own height), unfed modules dimmed, and one row per source (ten layers, metronome, line-in) with a mark under the module it enters. With sends ([49](#49-dub-mixer-page-dub-mode)) the marks become level bars.

- **Filter curve** (`FilterCurve.h`, `test_filtercurve`, `lcd_drawFilterViewData`): on the FILTER 1 and FILTER 2 pages, the response from 20 Hz to 20 kHz (+18 to -48 dB) computed from the coefficients the audio code runs, including the 6 dB setting and DRY/WET with their phase; the page's filter in cyan (gray while off) with its cutoff as a dotted line, the other filter behind it when it is on. A changed curve is erased by redrawing it in black (its points are kept in a scratch area at the end of the SDRAM), so turning FREQ does not clear the plot.

- **EQ curve** (`lcd_drawEqViewData`): on the EQ page, the six bands in series as one curve (+24 to -36 dB) with a handle per band at its frequency and gain and its name above the plot (LO, 1-4, HI); gray while the EQ is off.

- **Sample** (V1.15, tested on hardware, released in V1.15; `SampleView.h`, `test_sampleview`, `lcd_drawSampleViewData`): on instrument page 2 (START, END) the sample at full width: 840 columns, each the peak of its stretch (read from the sample's SDRAM sector, at most 64 reads per column, computed again only when the sample changes), cyan between START and END and gray outside, yellow handles with their values, title and length of the played part. Moving START or END redraws only the columns the handle crossed. Not built: a play cursor, zoom, slices; instrument pages 1 and 3 do not use the view.

- **Step edit screen** (V1.15, tested on hardware, released in V1.15; `NoteView.h`, `test_noteview`, `lcd_drawNoteViewData`): the NOTE page's view. The layer's beats across the full width (852 px; 1/32 steps of a two-bar loop still get 13 px each): blocks (a fill as long as it lasts, a muted beat an outline, a ghost half height), a velocity lane and a chance lane under them (a hollow bar below 100 %), a yellow dot for a condition, a ruler with a tick per beat and the bar numbers, the selected beat in magenta and its details at the top right. A knob turn or another selected beat draws only the changed columns (a fingerprint per beat, kept in the SDRAM scratch); ADD + turn, a new layer or bank draws everything. Selecting and editing still use the NOTE fields (beat, velocity, chance, condition, nudge). Placing and moving beats from this screen, pad entry and a play cursor were built in V1.22 (item 75).

Built since: the MIX view as the dub mixer ([49](#49-dub-mixer-page-dub-mode), V1.15, 13 columns since V1.21) and the Note editor as the step edit screen (V1.15). **The Performance view is released in V1.21 (2026-11-24; not yet heard on the unit; owner's decisions 2026-11-23: the second step of the SONG key, a pad mutes, the fields TEMPO, BANK, STEP, REPEATS, FILL, UNDO): `PerformView.h` (numbers), `PerformScreens.h` (drawing, seven-segment digits from rectangles, no new font), `test_performview` (4550 checks on a pixel buffer), `songPage` 1 in the SONG page, `lcd_drawPerformViewData`. The tap on the SONG page that turned the chain on and off now opens this page (the CHAIN field does it). FILL is a latch of the F key's condition that lasts while the page is open. Done when (on the unit): SONG, SONG shows the page with the right bar and beat while playing; a pad mutes and unmutes and the tile follows; SOLO (the S key plus a pad) shows SOLO and SOLO OFF; the pattern rows and the level bars move; TEMPO, BANK, STEP, REPEATS and UNDO work; the page does not slow the audio (CPU bar).** The mockup (2026-11-23) in the app's Screen ideas tab: the bar and beat, the tempo and the chain as big numbers on top (the 10x14 glyphs drawn as 3x3 blocks, one new routine), and one tile per layer with its state in big letters (MUTE red, SOLO yellow, silenced by a solo grey), its 16-step pattern with the playhead and a live level bar. It reads only flags and meters that already exist (no audio change). Open: where the page lives (a second step of the SONG key, or after DUB in the MIXER cycle), the fields it has, and whether a tile should also be playable (pad = mute toggle).

### 46. Sends: a level per layer into the shared effects (SENDS mode)

[S1.] Finishes [4](#4-routing-multiple-destinations-per-source) and [5](#5-routing-send-levels): the routing engine already sends one source to several destinations with a gain per sample; the UI and the file side are missing.

- **Per layer:** dry to MASTER plus SEND A (Effect 1), SEND B (Effect 2) and SEND REV, each with a level that follows the knob with a short ramp.
- **Per song:** a mode, CHAIN (today) or SENDS. In SENDS mode Effect 1, Effect 2 and Reverb return to MASTER, and an effect's DRY is off (its WET is the return level). Old songs load as CHAIN and sound the same.
- **Files:** about 8 bytes per layer for sends, pan (36) and the channel filter (47) in one block after the song's `CHN` and `BTX` blocks; older firmware ignores it. The same block serves [3](#3-lfos-cant-modulate-filters-or-effects), [24](#24-velocity-modulates-a-parameter-lxr), [35](#35-lfo-destinations-for-the-per-note-settings).
- **UI:** a MIX page per layer (a fourth instrument page): FILTER TYPE, CUTOFF, RESONANCE, DRIVE | PAN, SEND A, SEND B, SEND REV. The ROUTING page shows the mode.
- **Gain staging:** dry plus three returns is louder than the serial chain; set return levels and the limiter ceiling by ear.
- **Cost (estimate):** 1–2% of the audio block. Host tests in `test_routing` for levels, ramps and the mode.

**Done when.** The snare has a long reverb and the kick almost none, on the same reverb; a V1.14 song loads as CHAIN and sounds identical.

### 47. Channel filter and drive per layer

[S2.] The part that makes it "per-channel effects".

- **Per layer:** one multimode filter (12 dB) and a drive stage, processed on the layer's own buffer before routing. State in the unused DTCM RAM (128 KB, the fastest memory), since internal RAM is nearly full.
- **Modulation:** LFO → cutoff per layer, a first part of [3](#3-lfos-cant-modulate-filters-or-effects).
- **Not per layer:** delay, chorus and reverb (384 KB and 96 KB of SDRAM per instance, and ten times the cost); the sends cover them.
- **Decide:** whether Filter 1 and Filter 2 stay as bus filters or go.
- **Cost (estimate):** filter 1.6–3.2% of the audio block, drive under 1%; idle layers cost nothing. A 2-band EQ per layer would add 3–6.5%.

**Done when.** A low-pass on the hats does not touch the snare routed the same way; load measured before and after stays under the 80% gate.

### 48. Master EQ stage, stereo returns, a third send effect

[S5.] Only after the measurements of 37 and the experience of 46–47.

- **Master EQ:** modules run in a fixed order with EQ first, so EQ on the sum needs a separate master stage (simpler than a user-set module order, [7](#7-routing-open-design-questions)). On a stereo master it costs twice the mono EQ.
- **Stereo returns:** stereo through the effects doubles their cost ([36](#36-per-layer-panning) B).
- **A third send effect:** a delay plus a chorus buffer is 480 KB and about 650 KB of SDRAM is free, so one more fits; two (960 KB, [6](#6-routing-extra-effect-slots)) do not unless the undo history shrinks or a sample slot (960 KB) is given up.

### 49. Dub mixer page (DUB mode)

Asked by the owner on 2026-11-13: the mixer page in the fashion of a dub desk, with sends to the effects and filters. Design: [`docs/dub-mixer-design.md`](docs/dub-mixer-design.md); mockup in the app's Screen ideas tab ("Dub mixer"). It is the concrete form of [46](#46-sends-a-level-per-layer-into-the-shared-effects-sends-mode), [47](#47-channel-filter-and-drive-per-layer) and the MIX view of [45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance).

- **Mode per song:** CHAIN (today) or DUB. In DUB mode each layer and line-in is a strip: channel filter, level, a bus (FILT: EQ and Filter 1 as the dub filter; DIR: straight to master), sends to the echo (through Filter 2 into Effect 1), the reverb and Effect 2. The echo return can feed the reverb.
- **Page:** MIXER → DUB → ROUTING. The lane area shows eleven strips with faders, the ECHO and VERB returns, and the DUB FILTER as a big dial over the master meters. Top row = selected strip (LEVEL, FILTER, ECHO, VERB); bottom row = the desk, always the same (FEEDBACK, ECHO RTN, VERB RTN, DUB FILTER).
- **Gestures:** drop (MUTE + pad; tails ring on), throw (EFFECT 1 + pad or REVERB + pad opens that send fully while held, also on a muted strip), feedback past 100 % with a soft clipper, the dub filter in steps.
- **Stereo** (owner: yes, if the processing room allows): everything is mono until the reverb today. The design adds pan on strips that go straight to the master (DIR) and a ping-pong echo (the repeats alternate left and right, from a second read point in the same delay buffer, ECHO WIDTH 0–100 %). Estimated under 1 % of the audio block together; to confirm with [37](#37-measure-first-drawing-speed-loop-time-audio-load).
- **Phases:** D1 mode, sends, returns, page, file block; D2 throws, feedback past 100 %, dotted echo times, echo into reverb, ping-pong echo; D3 channel filter and drive, pan on DIR strips ([36](#36-per-layer-panning) A), page 2; D4 meters ([41](#41-live-feedback-layer-meters-and-status-indicators)) and the line-in strip; D5 a stereo FILT bus and a filter over the whole mix ([36](#36-per-layer-panning), [48](#48-master-eq-stage-stereo-returns-a-third-send-effect)).
- **Decided by the owner (2026-11-13, "yours on all of them"):** a filter per strip plus a BUS switch (FILT or DIR); throws with EFFECT 1 + pad and REVERB + pad; a throw pad does not play the sound; the big knob acts on the FILT bus only; Effect 2 is a third send; page order MIXER, DUB, ROUTING. Details in section 6 of the design. Phase D1 starts after the owner has tested V1.15.

**Status: D1 first step built in V1.15, tested on hardware, released in V1.15** (`DubMix.h`, `test_dubmix`; page `DUB_MENU`). MIXER, then DUB, then ROUTING. DUB mode per song with the fixed patch (`kDubRoutePatch`: EQ to Filter 1 to the master, Filter 2 to Effect 1 to the master, Effect 2 and the reverb to the master). Per layer: BUS (FILT or DIR), ECHO and VERB send levels (FX send exists in the engine and file, no field yet), applied as gains that follow the knob with a ramp per block (`routeScatterGains`). In DUB mode the effects and the reverb run without their DRY (`fxDryScale`) and a switched-off effect returns silence; turning MODE to DUB therefore makes Effect 1 a delay if it is another type and switches Effect 1 and the reverb on (found in the first hardware test: effects start off, so the echo was silent). FEEDBACK shows NO DELAY while Effect 1 is not a delay. Fields: top LEVEL, BUS, ECHO, VERB (the strip a pad press selects); bottom MODE, FEEDBACK (the delay's, up to 80), ECHO RTN (Effect 1's WET), VERB RTN (the reverb's WET). File: a `DUB` block after the notes. Line-in and the metronome keep their entry points. The desk view is built too, and redesigned on 2026-11-14 at the owner's request in the style of an old mixing console: twelve columns of 76 px fill the whole lane area (before, ten strips of 60 px took about two thirds), a fader of 128 px instead of 208 to make room for the sends (two knobs with names and values per column), scribble plates, a FILT | DIR switch, a pan bar, a scale and an LED ladder per fader, and foot plates with a mute lamp. Geometry in `DubView.h`, drawing in `lcd_drawDeskColumn`. Earlier version: ten strips (number, name, ECHO and VERB bars, a LEVEL fader with a live meter, the bus) and the ECHO and VERB returns in the lane area, each strip drawn again only when its fingerprint changes. Not built yet: the FL row, the line-in strip, the dub filter dial and master meters of the mockup, throws, feedback past 100 %, ping-pong and the dotted times, the dub filter steps, the channel filter, pan, page 2, the line-in strip, meters on the strips.

**Done when (D1 + D2).** With a pattern playing, the snare is thrown into the echo for one hit, FEEDBACK is ridden until the echo builds and pulled back, and the dub filter thins the drums while a kick on DIR keeps its weight. A V1.14 song loads as CHAIN and sounds identical.

### 50. Filter slopes: 24 dB and a real 6 dB

Asked by the owner on 2026-11-13: "a 24 would be nice, actually the 6 is more EQ than filter".

**Before:** SLOPE 12 was one biquad; SLOPE 06 was that same biquad mixed half and half with the unfiltered signal, so it never took off more than 6 dB.

**Status: built in V1.14, tested on hardware, released in V1.14** (`filterDesign` in `FilterCurve.h`, `test_filtercurve`). The design moved out of `Global.h` into a hardware-free function that the audio code and the curve share.
- **24:** two sections in series. Low- and high-pass: the first at Q 0.54, the second at 1.85 x the RESONANCE's Q, which is a Butterworth response at the lowest RESONANCE and one peak of about Q above it. Band-pass and band-stop: the same section twice. Costs one more biquad per sample for that filter.
- **06:** low- and high-pass are a first-order filter (6 dB per octave, RESONANCE has no effect); band-pass and band-stop use one section at half the Q, a wide band. **A song that used 06 sounds different.**
- **12:** unchanged.
- **Files:** SLOPE is stored as before (0, 1, now also 2). Older firmware refuses the value 2 and keeps its default for that filter.

To judge on the device: whether 24 dB with high RESONANCE is too loud at the peak (up to about +15 dB), and whether the old 06 sound is missed. If it is, it can come back as a separate SLOPE value.

### 51. Watchdog for stalls

**Status: built in V1.14, tested on hardware, released in V1.14.** The independent watchdog (IWDG1) starts when start-up ends (start-up, with its animation and SD scan, is not watched) and is fed once per main-loop pass; 6 seconds without a feed restarts the device. The loop writes a stage number and the page into DTCM RAM as it goes (`WdStage` in `CrashRecord.h`), which survives the restart, so at start-up the record reads `CRASH 7 S06 P18 L98` since V1.15 (stage, page in hex, audio load; before: `CRASH 7 AT 0000sssm`) and goes to `System/Crash.log` like a fault. Stages: 1 keys, 2 screen, 3 full-area view, 4 SD, 5 rhythm, 6 mixer, 7 autosave, 9 test page, and (V1.15) 11 presets, 12 clipboards, 13 navigation, 14 MIDI out, 15 MIDI notes in, 16 MIDI transport, 17 sync. The log line carries `lr` = loop passes since power-on and `sp` = the audio load (the CPU bar, tenths of a percent) as last shown, to tell a blocked loop from an audio engine that starved it. **First real catch (owner, 2026-11-13): `CRASH 7 AT 00000618` while testing the dub mixer: stage 6, page DUB (0x18).** Stage 6 covered the whole tail of the loop then, so the cause is not found yet; the finer stages and the load figure are there to find it. It cannot name the exact function, only the part of the loop. Unverified: that the bootloader leaves the reset flag (RCC_RSR) alone; if a freeze restarts the device but shows no CRASH 7, that is why. Open: feeding it inside very long operations if a legitimate one ever exceeds 6 s (autosave, loading a song).

### 52. Bug: fills do not appear in the new views

Reported by the owner (2026-11-13) while testing V1.15: fills are not drawn on the step edit screen ([45](#45-full-area-views-mix-note-editor-sample-editor-patchbay-performance)), and the owner says they do not appear in the other views either ("neither"). Not investigated yet. To check first, on a layer with a fill: the step edit screen (NOTE page), the Euclid rings and rows, the Song thumbnails, and the main lanes, to see which of them show it. The views take a fill from `getFillType() != 0` with its end from `getEndInterval()`; if fills are stored another way (for example as a beat with a fill pattern and a time, as the lane code reads them), that is the first place to look. Left in the backlog by the owner's choice.

### 53. Stereo engine: pan per channel through the whole path

**Asked by the owner (2026-11-13):** panning by channel is what is missed most, and sound quality comes first: never sacrifice it, and specialized firmwares are fine if the engine needs them (rule recorded in `CLAUDE.md`). This is [36](#36-per-layer-panning) B, made the main plan: A alone (pan only for a layer that goes straight to the master) would do nothing in the default chain, where every layer goes through the EQ.

**Law.** Constant power with 0 dB at the centre (left = √2 cos a, right = √2 sin a): a centred layer is exactly as it is today, so old songs sound the same, and a hard-panned one is as loud as a centred one. Smoothed per block, no zipper noise.

**Phases, each a test build:**
1. **Pan on the direct path and the DUB DIR strips:** a PAN field per layer (0-40, centre 20; the song block, shared with 3, 24, 35), applied to what goes straight to the master. Cheap, and the first thing to hear and judge the law. Layers that go through the chain stay centred and the field says so.
2. **Stereo buses:** EQ, Filter 1 and Filter 2 process left and right (the same coefficients, a second set of states): twice the cost of those three, no change in the sound of a centred signal. Pan then survives the chain up to the effects.
3. **Stereo effects (first part built in V1.16, ping-pong echo, below):** the reverb already makes stereo from a mono input and stays so. Delay, chorus, flanger, phaser, overdrive, distortion, bitcrusher and the dynamics get a right channel. The cost is the memory, not the processor: a second 384 KB delay line per delay (about 650 KB of SDRAM is free, so two stereo delays need the undo history or a sample slot, a choice for the owner) and a second chorus buffer. Until then an effect's wet is mono and its dry stays stereo, which keeps the pan of the dry signal but not of the repeats.
4. **The whole mix in stereo:** the DUB mixer's FILT bus, dub filter and returns in stereo ([49](#49-dub-mixer-page-dub-mode) D5, [48](#48-master-eq-stage-stereo-returns-a-third-send-effect)).

**Status of the headroom work: the data cache is on by default since V1.15, and it works.** Owner's measurement with the PROFILE build on the same song (CHAIN, ten layers, reverb page open), per stage as a share of the audio block:

| Stage | no cache | cache |
|---|---|---|
| Layers | 9.8 | 3.5 |
| Reverb | 8.9 | 2.7 |
| Routing | 8.2 | 2.8 |
| EQ | 4.4 | 1.1 |
| Effect 1 / Effect 2 | 3.0 / 3.0 | 0.9 / 1.0 |
| Filter 1 / Filter 2 | 2.5 / 2.6 | 0.8 / 0.8 |
| Output | 2.4 | 1.1 |
| **Total (average, peak)** | **45.0, 46.4** | **14.8, 16.6** |

No underruns or overruns in either. About a third of the cost everywhere: the audio code was waiting for memory (the SDRAM, uncached at about 100 MHz, and the state in the main RAM), not computing. The sound is the same: the same code and data, only cached. (The first "saves little" report of that day came from the old firmware: the 31-character `_dcache` file was ignored by the bootloader.)

How it works: the SDRAM is cacheable through the MPU (write-back, write-allocate; only the CPU uses it); RAM_D3 (the I2C DMA buffers) is not cacheable; the DMA buffers in the AXI RAM are cleaned and invalidated by address (the I2S halves around each audio block, the MIDI-in byte alone in its 32-byte line, the MIDI-out buffer); the SD driver's cache maintenance and aligned scratch buffer are on. `make DCACHE=0` builds without it. The Makefile does not see a change of DCACHE or PROFILE: use a clean build directory after changing them. To keep watching while testing: sample loading, song save and load, MIDI in and out, keys and LEDs (a missed DMA buffer shows up as odd data, not a crash).

**Headroom first, now mostly done.** Stereo EQ and filters, and then effects, add to a load that the owner's heavy dub test (several effects, 24 dB filters, reverb) took to a watchdog restart before the cache (`CRASH 7`, [51](#51-watchdog-for-stalls)). So the order is: read the load figure of the next restart, [37](#37-measure-first-drawing-speed-loop-time-audio-load) measurements, then room: the data cache (off today; the audio, SD and MIDI DMA buffers need cache-safe placement), faster inner loops that sound the same, and a specialized build for heavy use if all that is not enough. No thinning of the sound.

**Status: step 1 built in V1.15, tested on hardware, released in V1.15** (`Pan.h`, `test_pan`; the router's master pan in `Routing.h`). PAN on instrument page 3 (tab 6, next to STYLE; ADD + turn moves all layers), 0 to 40 with 20 the centre, constant power with 0 dB at the centre (the centre is exactly 1 on both sides, tested), gains ramped per block. Stored in the DUB block (version 2, 55 bytes; version 1 still reads, everything centred), in CHAIN and in DUB.

**Step 2 built in V1.15, tested on hardware, released in V1.15:** the router, the EQ, Filter 1 and Filter 2 run left and right (same coefficients, their own history: `EqState`, `FilterState`), so PAN is heard for every layer in CHAIN and DUB and the field is never gray. The right channels and the route/pan gain memory sit in the DTCM RAM (`StereoDsp`, section `.dtcm`, 1,216 bytes, zeroed in `main`, linker assert below the crash record), which also freed the RAM_D1 slack. Effects and reverb run once on the mid signal (L+R)/2 and carry the dry difference around it with their own DRY level (`effectDryGain`), so a centred signal is bit-identical to the mono engine (host test: centred stereo chain equals V1.04, worst difference 1.4e-6) and a panned layer keeps its pan in the dry part; the effects' own wet stays centred until step 3. Sound rule: the stereo path does not thin any filter, effect or bit depth; it costs a second run of EQ and filters (to measure with the PROFILE build). Also fixed: distortion and bitcrusher DRY ignored the DUB dry-off.

**Done when (1).** A hat panned left and a shaker panned right, both on DIR, are heard on their sides; a centred layer and a song from V1.14 sound identical. **(2)** The same through the EQ and filters.

**Step 3a, ping-pong echo, built in V1.16, tested on hardware, released in V1.16** (`PingPong.h`, `test_pingpong`; the delay in `processAudioEffectHelper`). ECHO WIDTH (0-100 %, steps of 5) is on the second DUB page (press MIXER again while on DUB; MIXER, DUB 1, DUB 2, ROUTING): the delay reads its buffer at two points, one echo time back for the left channel and two for the right, and feeds back from the right one, scaled by FEEDBACK so every repeat is FEEDBACK times the one before it (left at 1, right at 2, left at 3 echo times and so on). No second delay line, so no memory and no change to the sound at width 0, where the output is bit-identical to V1.15 (tested against a plain delay). It needs two echo times inside the 2.18 s buffer; past that the echo stays centred. Stored in the song's DUB block as a 56th byte (older firmware reads 55 bytes and ignores it; older songs read as 0). The same page has the selected strip's PAN and FX SEND. Sound rule: nothing was thinned; the cost is one more buffer read per sample for Effect 1 while the width is above 0.

### 54. Stereo samples

**Asked by the owner (2026-11-15).** A stereo WAV used to load as its left channel only (the loader read one value per frame). The sample memory is the hard limit: the SDRAM is 16 MB (9 column and 12 row bits, 4 banks, 16 bits wide) and the fifteen 240,000-sample slots of 32-bit floats take 14.4 MB of it.

**Decision (owner, "it makes sense, yes"):** a stereo sample keeps its two channels in one slot, as two planes (the left at the start of the slot, the right half a slot later, `kStereoPlaneBytes`). The length is half (120,000 frames, 2.7 s; mono stays 5.44 s), the memory is unchanged and the storage stays 32-bit float: nothing is thinned. All ten layers can be stereo at once. Longer stereo files are cut at 2.7 s, as long mono files are cut at 5.44 s. Packing samples as 24 bits would give longer stereo samples (later, if needed).

**Status: step 1 built in V1.16, tested on hardware by the owner ("the stereo is fine").** The loader reads both channels (`SampleSector::stereo`, `BeatPlayData::stereoOffset`), the normalisation looks at the louder of the two, and the sample graph shows the louder one. The layer engine fills a right buffer (`StereoDsp::layerR` in the DTCM RAM) with the same position, fades, bitcrush and level as the left, in both the fast and the interpolating path. The router (`routeScatterStereoLR`, host-tested in `test_dubmix`) sends the left to the left of every node and the right to the right, so the PAN of a stereo layer is a balance with 0 dB in the centre (a centred stereo layer is untouched). The layer meter takes the louder channel. Mono samples are unchanged.

**Sample rates (read while in the loader, unchanged).** The engine runs at 44.1 kHz. Files at 44.1 and 48 kHz play at their own sample count, so a 48 kHz file sounds about 1.5 semitones low (the factory library is 48 kHz and tuned that way: do not change it silently). Files below 44.1 kHz are filled by repeating each sample (8 kHz six times, for instance) and files from 88.2 kHz up are decimated by skipping samples, with no filter. A proper resampler (interpolated filling, low-pass before decimation) would improve those rare files and keep their pitch; it is step 2 and needs its own host-tested module.

**To do.** Step 2: the resampler. Step 3: the SAMPLE page text showing STEREO, a stereo sample view, and a stereo preview check. Measure the cost of ten stereo layers with the PROFILE build (estimated 1-2 % of the audio block).

**Done when.** A stereo sample with different left and right content is heard on both sides, a hard-panned stereo layer is a balance (one side silent), a mono sample sounds as before, and a 4 s stereo file loads cut at 2.7 s.

### 55. MISSING SAMPLE names the sample

**Asked by the owner (2026-11-15).** After an SD card recovery, presets reported MISSING SAMPLE with no hint which sample, so the cause (a card copy that dropped files) was guesswork. The alert now has a second line under its box with the first missing layer, instrument and sample (`L3 Kick/Name`, cut to 35 characters), and stays on screen 3 s instead of 1 s. It covers song and kit loads and the in-use check (`missing_note`, `missingDetail`). The count (MISSING SAMPLES) still tells how many; only the first is named.

**Status: built in V1.16, released in V1.16 (not yet seen on a real missing sample).** Done when a preset that names a sample that is not on the card shows its layer, instrument and sample.

### 56. SD card corruption with the data cache (V1.15), fixed in V1.16

**Found by the owner's second SD card failure (2026-11-15), the first being the card recovered on 2026-11-14.** Both cards showed damaged directories (`System/Preset` turned into a file, `Sample` holding macOS log files, PRESET FOLDER ERROR). The cause is in `FATFS/Target/sd_diskio.c`, added with the data cache (V1.15): FatFs writes its directory and table sectors through buffers that are not 32-byte aligned, and for those the driver copies each sector into a scratch buffer and lets the DMA write it. With the data cache on, the copy stays in the cache (write-back) and was never cleaned, so the DMA wrote what the RAM held before: stale sectors, into the directory and the FAT. The fast path (aligned buffers) did clean, and the read path invalidates correctly. V1.14 had no data cache and does not have the bug.

**Fix:** `SCB_CleanDCache_by_Addr` on the scratch buffer after each sector copy, before the DMA write.

**Who is affected:** V1.15 (released, tag `v1.15`) with the data cache on. Anything that writes the card can damage it: saving files, the autosave, the system preset, the crash log. Test builds from V1.15 on until this fix have the same bug. Reads are safe.

**Status: fixed in V1.16, tested on hardware and released in V1.16 (the owner's card recovered and works).** Done when a card survives a long session of saving songs and presets and a check of its file system afterwards shows no errors. Until the release, use V1.14, or V1.15 with the card backed up.

### 57. Sample pool: samples up to 20 s

**Asked by the owner (2026-11-15):** the sample length (5.44 s) is too low; a maximum of 20 s, with the loader ignoring longer samples.

**Why it was not just a setting.** `kSampleSize` was the size of each of fifteen fixed 960 KB slots that fill the 14.4 MB sample area of the 16 MB SDRAM (it is also reused by the LFO rate code, so it keeps its value). Ten layers of 20 s would need 35 MB.

**Decision (owner, "lets continue as you say"):** one shared pool (`SamplePool.h`, `test_samplepool`). A sample takes `frames x 4` bytes (a stereo sample two planes, each rounded up to 64 bytes) wherever it first fits between the others; the fifteen sectors stay as descriptors (address, bytes, plane size, owner). 32-bit float storage, no thinning.

**Status: built in V1.17, tested on hardware by the owner (the swap, the packing, SAMPLE MEMORY FULL, the long and the stereo samples), released in V1.17.**
- **Limit:** `kSampleMaxFrames` = 882,000 frames (20 s at 44.1 kHz), mono and stereo alike. A longer file is **ignored** (marked unsupported, like an unsupported format), not cut. Room: four 20 s mono samples fit at once (14.4 MB), or about 80 s mono in total, 40 s stereo.
- **Loading:** the new sample gets its block while the old one keeps playing when there is room (seamless swap); if there is room only without the layer's own sample, that is released and replaced (the old note stops, as before when the slots ran out); if not even then, the layer is left empty and the alert **SAMPLE MEMORY FULL** shows for 2 s.
- **Playing, the sample view and the MEM bar** read the sector's address; the MEM bar now shows the share of the pool in use.
- **Old samples:** nothing changes for samples under 5.44 s; a factory sample that used to be cut at 5.44 s now plays in full.

**First hardware test (owner, 2026-11-15):** SAMPLE MEMORY FULL works. Swapping a long sample on a playing layer left it NOT loaded (the sample view said LOADING, MEM 66 %): the new sample needed one gap, and the free space was scattered between the other samples (first-fit with no packing). Fixed in the second V1.17 build: **packing** (`samplePoolPlanCompact`, `Controller::samplePool_compact`): when the layer's own sample is released and the gap is still too small, the other samples are moved down (a moved sample's notes in flight stop, no new note starts on it while it moves) so the free space is one gap; only if the total free space is too small is it SAMPLE MEMORY FULL, now with a second line `NEEDS 4.2 MB  FREE 3.1 MB`. A layer with no sample in memory says NOT LOADED, not LOADING.

**Second report (owner, same day):** when the layer had a sample and the new one did not fit, the old one was dropped and the new one stayed selected but not loaded. Now, when the new sample does not fit even without the layer's own, **nothing is released**: the old sample stays loaded and playing, the alert says what is needed, and the selection goes back to the old sample (`prevLoadedData`). Only when the failure comes after the old sample was released (not expected: the free space is checked first) is the layer left empty.

**Done when.** A 15 s mono sample plays in full and shows its waveform; a 25 s sample is refused; a 12 s stereo sample plays in full on both sides; loading several long samples fills the MEM bar and the next one that does not fit gives SAMPLE MEMORY FULL; a short sample swapped on a layer that plays does not cut. Test files: `Long_Test_15s.wav`, `Long_Test_25s.wav`, `Stereo_Test_12s.wav`.

### 58. Review of V1.15 to V1.17 (2026-11-15)

**Asked by the owner:** a deep review of everything since the V1.14 release, especially the SD card. A reviewer pass over the whole diff found ten things; each was checked against the code. Fixed in the third V1.17 test build:

1. **Reverb off collapsed every pan to mono.** The bypass copied the left channel into the right (`memcpy(audioReverb_R, audioReverb_L)`), which was right for the old mono chain and wrong since the router fills both channels. With the reverb off (its default) and the reverb last before the master, a layer panned hard right vanished and every pan became mono. The bypass now leaves the pair unchanged.
2. **Watchdog during long loads.** Loading up to ten samples of up to 20 s, plus the alerts (up to 3 s each), can exceed the 6 s watchdog within one pass of the main loop and restart the device in the middle of a load. The loader feeds the watchdog on every chunk, and the alerts wait in 100 ms steps that feed it (`alertDelay`).
3. **A kit or song load counted the old kit's samples as taken.** Layers load one by one while the others still hold the previous kit's samples, so a kit that fits could report SAMPLE MEMORY FULL. A kit or song load now releases the whole pool first (`samplePool_releaseAll`).
4. **Notes under a block that gets overwritten.** Packing only stopped notes reading the block it moved, not notes reading a freed block it copies over. It now stops notes in both ranges.
5. **SD read, aligned path:** the destination's cache lines are now cleaned and invalidated before the DMA (a dirty line could be written back during the transfer); the invalidate after it stays.
6. **The sample loader's 24 KB buffer was not 32-byte aligned,** so every read went sector by sector through the scratch buffer (slow, which made 20 s loads and the watchdog problem worse). It is aligned now: reads go straight into it.
7. **The pack checker** (`tools/check_drumkit.py`) still used the V1.16 limits and compared file frames, not playback frames. It now uses the 20 s limit on playback frames with the loader's per-rate factor.
8. **Audio cost:** the pan gains (`cosf`, `sinf` for ten layers every block) are recomputed only when a pan changes.
9. **PAN encoder:** the two copies (turn up, turn down) with dead branches are one helper; with ADD held, every layer that can still move does.
10. **EQ reset:** the right-channel reset sat inside the peak loop; moved after it.

**Checked and found fine for the SD card:** the write path (aligned: clean before the DMA; unaligned: copy into the scratch buffer, then clean, which was the bug of item 56); the read path for unaligned buffers (DMA into the scratch buffer, invalidate, copy); every other DMA in the firmware (I2S halves cleaned and invalidated by address, the MIDI receive byte alone in its own cache line, the MIDI transmit buffer aligned and cleaned, the I2C buffers in the uncached RAM_D3, the SDRAM only touched by the CPU).

**Still open:** a restart (the watchdog or a power cut) during a write can leave the file system inconsistent (FatFs is not power-fail safe); the watchdog is now fed in the long loads, but a card should still be ejected properly and backed up. Not yet tested on hardware: this build.

### 59. Quantization modes (proposal written 2026-11-21; to build after V1.18 is released)

**Asked by the owner (2026-11-15):** more quantization modes; the owner likes the concept of **patterning with 3-regular quantization**. I looked for what the app Patterning 3 (Olympia Noise Co.) calls that and could not confirm it from public pages (its manual lists the options; the search found reviews, not the quantize page), so this is my reading, chosen so that it covers the likely meanings and can be cut down: a regular grid and a triplet ("3") grid that can be used together, so a pattern can hold straight and triplet hits.

**Today.** `rhythm.quantize` (RHYTHM page) picks one straight grid for recording: 1/64, 1/32, 1/16 (default), 1/8, 1/4, 1/2, 1 (`kQuantizeInterval` = 50, 100, 200, 400, 800, 1600, 3200 in units of 1/800 of a beat). A recorded hit snaps to the nearest grid point (`layerSong_quantizeInterval`); beats are stored as whole intervals, the EUCLID page uses the same grid.

**Proposal (best options).**
- **More grids in the same list:** straight 1/4, 1/8, 1/16, 1/32, 1/64 as now, **triplets** 1/4T, 1/8T, 1/16T, 1/32T (a third of the straight grid's note: 1/8T = 800/3 intervals, rounded to a whole interval: the error is under one 800th of a beat, inaudible), and **MIXED** grids: 1/16 + 1/16T and 1/8 + 1/8T, which snap a hit to the nearest point of either grid. That is the "regular and 3" idea: you can play straight and triplet hits in one pattern and each lands on the grid it is nearest to.
- **OFF:** no snap (the finest resolution, 1/800 of a beat), for a human feel.
- **Strength** (0 to 100 %): how far a hit moves towards the grid point (100 snaps, 50 moves it halfway). Off by default (100).
- **Not in this step:** swing (it moves every other grid point at playback and needs the sequencer's tick to apply it: a separate item), and per-beat or per-layer grids (the grid stays one setting; the NOTE page's NUDGE already moves single beats).
- **Where it shows:** the RHYTHM page's QUANTIZE field names the grid (`1/16T`, `1/16+T`); the NOTE and EUCLID screens draw the grid's ticks from the same table; the EUCLID page's GRID field offers the same list (a triplet grid gives a triplet Euclid pattern, which is the clearest use).
- **Files:** the quantize index is a byte in the kit block that older firmware clamps; new indexes above the old range are read by older firmware as out of range, so the list is appended (old songs keep their meaning) and a song saved with a new grid loads on older firmware with its default.
- **Code:** a hardware-free `Quantize.h` (the grid table with names, `quantizeSnap(interval, grid, strength, songInterval)`, the nearest point of a mixed grid) with a host test (every grid is within half a step of the input, mixed grids pick the nearer of two, wrap at the song end, strength 0 and 100, a song length that is no multiple of the grid), then `layerSong_quantizeInterval`, the RHYTHM page and the EUCLID grid use it.

**Approved by the owner ("Go", 2026-11-21)** as proposed: triplets, both mixed grids, OFF and strength. (Still open to correct after trying it: whether "3" in Patterning 3 means this triplet reading.)

**Built (hardware-free part, not in the firmware yet): `Global/Quantize.h` and `test_quantize` (859,336 checks, mutation-checked).** The V1.18 file the owner is testing is unchanged (clean build, same sha256 as the tested file); the module is not included by the firmware until V1.18 is released.
- **Grids (indices):** 0 to 6 are the seven straight grids as today (same order, same names, same result: the test compares every interval of seven song lengths with the old formula), then 7 `1:32T`, 8 `1:16T`, 9 `1:8T`, 10 `1:4T`, 11 `1:16+T`, 12 `1:8+T`, 13 `OFF`. A step is stored in thirds of an interval, so no float: triplet point k is the rounded k x period / 3 (error under half an interval and it does not drift: 3000 points of 1:8T are exactly 1000 beats).
- **`quantizeSnap(interval, grid, strength, songInterval)`:** the nearest point (checked against a brute-force nearest for every single grid), a mixed grid takes the nearer of its two grids (the two never tie), OFF returns the interval, strength 0 to 100 moves that share of the way (rounded away from the hit's position; a full snap onto the end of the song wraps to 0 as today, a partial one stays inside), an index from a newer file falls back to 1:16.
- **For the integration:** `quantizePoint(grid, k)` and `quantizePointsIn(grid, songInterval)` give the EUCLID page its points (a triplet grid is not a whole number of intervals, so `euclidApply` and the ring ticks walk points instead of adding a step); `quantizeIsSingleGrid` says which grids EUCLID may offer (not a mixed grid or OFF); `quantizeEditStep` is the step MOVE, SHIFT ALL and insert-after take (the straight step of a mixed grid, 1:64 for OFF), and those must re-snap to the grid after each step or a triplet move drifts.
- **Not yet (V1.19):** `kMaxQuantize` 6 to 13 and the names table in `Global.h`; `layerSong_quantizeInterval` and `rhythm_setQuantize`; the RHYTHM page's QUANTIZE field (and a STRENGTH field); the EUCLID GRID list and `euclidApply` (grid in points, a host test with a triplet pattern); the NOTE page's ticks; the file format (a song saved with a new grid index loads on older firmware as out of range: clamp it) and the strength byte (appended, older firmware never reads that far).

**Built into the firmware in V1.19 (test build, 2026-11-21).**
- **Grids:** `kMaxQuantize` is 13; the names, the snap (`layerSong_quantizeInterval` with the full strength, `quantizeSnap` where a hit is recorded) and the re-quantization of a grid change (`layerSong_quantizeActiveBeats`, which skips OFF so the beats keep their places and fills) come from `Quantize.h`; the straight grids give what they always gave (`test_quantize`, `test_beatlist` with 23 million checks and `test_euclid` pass unchanged through the generalised code).
- **STRENGTH** is the fifth field of the RHYTHM page (tab 4, `ENC_RHYTHM_STRENGTH`, 0 to 100 in steps of 5, no lock, no alert during playback). The three recording paths (the pad, MIDI IN notes and the sequencer interrupt's pre-count and record hits) pass it to `layerSong_setBeat`; every other caller (generate beat, load) snaps fully or, for a load, not at all. It is saved in a `QNT` block (5 bytes: the marker, a version and the strength) after the GEN block, read back only when the GEN block was whole; a song without the block, NEW and `rhythm_reset` give 100; the autosave CRC includes it.
- **Loading keeps the saved positions** (the loader calls `layerSong_setBeat` with strength 0). Before, each loaded beat was snapped to the song's grid, which would undo a hit recorded with STRENGTH below 100; a song saved with beats off the grid now loads as saved (a review finding).
- **EUCLID:** `euclidApply` walks grid points (`P(k) = (k x period + 1) / 3`), the GRID list is the eleven single grids (`kEuclidGridCount`; a file with a mixed grid or OFF reads as the default), and the rings' ticks follow.
- **MOVE, INSERT, SHIFT ALL:** `BeatList.h` takes a `QuantizeSpec` (a step in intervals makes the spec of a straight grid, so the old calls and tests are unchanged). MOVE and INSERT use the next, previous and floor points of the grid (mixed: of both grids; OFF edits by 1:64). SHIFT ALL rotates by the step on a straight grid and OFF (reversible exactly, as always); on a triplet or a mixed grid it moves each beat to the next grid point when all beats sit on the grid (three presses of 1:8T are exactly one beat, and back again), else it rotates by the rounded step. The shown distance is what the selected beat (or the first) moved.
- **Files:** `data[16]` of the kit block now holds 0 to 13. V1.18 and older firmware ignore an index above 6 (they keep their own QUANTIZE) and snap the loaded beats to it; the strength block is never read by them. A song saved with a straight grid and strength 100 is the same file as before plus 5 bytes.
- **App page:** the EUCLID tab is a port of the new `Quantize.h` and `BeatList.h` (grids, MOVE, SHIFT ALL, INSERT, EUCLID on triplets); an explanation item, the V1.19 row and a panel "How quantization works" (EUCLID tab: pick a grid, move a hit and the strength, see the grid points, the nearest point and where the hit lands, with the rules in words) are in.
- **The quantize screen (owner's request, 2026-11-21):** while the RHYTHM page has its QUANTIZE or STRENGTH field selected (tabs 3 and 4) the lanes give way to a full-area view (`laneViewHidden`; `QuantizeView.h` has the numbers, `QuantizeScreens.h` the drawing, `test_quantizeview` and `test_quantizescreens` draw it on a pixel buffer with the firmware's font tables and check it stays inside the lane area, the texts are legal and do not overlap, and that every point is drawn where the numbers put it). Left: all 14 grids as rows of points over two beats (the chosen row lit, yellow for straight points, cyan for triplet points, white where both have one; the others dim) with the beat lines; right: the chosen grid's name and what it is, a note on what changing it does (a new grid moves every beat onto it, OFF leaves them), and STRENGTH with a bar and a demo: a hit played up to 30 intervals late of a point, where it lands (the firmware's own `quantizeSnap`). It is redrawn whole when the grid, the strength or the selected field changes (fingerprint `quantizeViewState`), at most every 80 ms, through the same machinery as the other views; no buffer, no RAM. Pictures are in the app page (EUCLID tab, the quantization panel).
- **Review fixes (high), same day:** loading and pasting keep a beat where it is (strength 0); the point count reads "A POINT EVERY 4 BEATS" for 1:1, not "1 POINTS IN A BEAT"; the screen says that a new grid moves every beat. GENERATE BEAT still snaps fully, so on 1:4T (points 0, 533, 1067) its beat-aligned positions move to the nearest point, as they moved on 1:2 before.
- **Not done:** the NOTE page and the lanes draw no grid lines; a STRENGTH of its own per layer; swing (needs the sequencer's tick); asking before a grid change re-quantizes every beat (it also resets their fills and clears the undo log: an old behaviour, now more costly with STRENGTH below 100).

**Status: released in V1.19 (2026-11-21); the owner tested the file on the unit: everything works fine. Done when** (on the unit): the QUANTIZE field lists the 14 grids and STRENGTH is the fifth field; recording on 1:8T puts hits on the triplet points and on 1:16+T on the nearer of the two grids; with OFF a hit stays where it was played; STRENGTH 50 puts a hit halfway between where it was played and the grid point, and a song saved and loaded keeps it there; EUCLID E(3,8) on 1:8T gives three hits per two beats; MOVE and SHIFT ALL on a triplet grid step through the points; a V1.18 song loads and plays as before.

### 60. Load and save screen (built in V1.18 as the grid, 2026-11-21)

**Asked by the owner (2026-11-15):** a screen for loading and saving songs and kits, in the manner of the other full-area views (item 45): a list or grid of the 100 song slots and the 100 kit slots with their state (empty or used, name or number), the current slot marked, and a clear confirm for overwrite. Today a slot is picked by number (FILE_043, up and down) and confirmed with an alert; the lanes stay behind it. To settle: what a slot shows (name? date? the first bars as a thumbnail?), naming of slots, and copy, rename and delete.

**What a slot can show without changing any file.** The files hold no name and the card has no clock (a file's date would be whatever the last writer set), but a song file holds its tempo, MEASURE and BAR, every beat of every bank (so a thumbnail of the first bank) and the ten instrument names (the kit block), and a kit file holds the ten instruments and their samples. That is enough to tell slots apart at a glance; a name can come later as a field of the file format (the version byte exists; older firmware would ignore it).

**Two layouts drawn** (`Global/FileScreens.h`, the numbers and the drawing as templates like the generator screens, `test_filescreens` draws them on a pixel buffer with the firmware's fonts and checks them: inside the lane area, legal characters, no overlaps; the pictures are written with `GS_DUMP_DIR`):
- **GRID** (recommended): all 100 slots as a 10 x 10 grid (used = filled, empty = outline, unreadable = red cross, the cursor = yellow frame, the slot last loaded or saved = magenta corner), and a card on the right for the selected slot: tempo, MEASURE and BAR, the ten lanes as a thumbnail, the ten instruments, and a banner that says what ADD will do. SAVE shows the song in memory and the slot's song side by side, with a yellow banner when it replaces something ("THE OLD FILE IS KEPT UNTIL THE NEW ONE IS CHECKED", true since V1.18) and a green one for a free slot. CLEAR has a red banner. A kit slot's card lists its ten instruments and samples. It shows which slots are free at a glance, which is what a SAVE needs.
- **LIST**: ten rows like the ten lanes (number, state mark, tempo, MEASURE and BAR, a thumbnail across 420 px, the first six instruments), scrolling by ten with a scroll bar. Richer per slot, but it reads ten files per page and shows only ten slots at a time.

**Cost.** The start-up scan already opens every slot's header, so the grid's states (used or empty) are free (keep them in a 100-entry table, updated by SAVE and CLEAR). The card reads one file when the selection moves (about 10 small reads: tempo, MEASURE and BAR from the kit block, the first bank of each layer, the names), a few tens of milliseconds, with the watchdog fed. The list would read ten per page.

**Built in V1.18 (the owner said "go with your best options"): the GRID, a slot shows only what its file holds (no format change), UP and DOWN move one slot and a held key moves ten after 8 repeats (the ADD key is SHIFT on these pages and also fires the action, so SHIFT and a key could not mean "ten"), ADD opens the existing confirmation and ADD again confirms; copy and rename are left for later.**
- The grid and card are drawn by `FileScreens.h` (the LIST was removed); `FileSummary.h` parses what a slot file holds (offsets of the song file, the kit block's tempo, MEASURE, BAR and names, a bank's beats as marks; `test_filesummary`, also against the repository's factory slot files).
- The slot states (`fileSlotState`, `kitSlotState`) are filled by the library scans (`sd_getFileLibrary`, `sd_getDrumkitLibrary`, which run at start-up and after every SAVE and CLEAR): a file with its '*' marker, the right signature and its EOF is used; a marker without a whole file (cut short) or another signature is not readable (red); the blank template of a cleared slot is empty.
- The LOAD, SAVE and CLEAR tabs are full-area views (`laneViewHidden` is true for `menuTab > 0` of the two pages); the NEW tab keeps the lanes. `lcd_drawFileViewData` draws the whole screen when the tab, a state or the marked slot changes and only two cells and the card when the cursor moves (`test_filescreens` proves the incremental picture equals a fresh one for every mode and kind, and caught a real glitch: a neighbour's clear cut the cursor's frame). The card reads one file (`sd_readSlotSummary`: the kit block and the first bank of each layer, about 15 small reads, the watchdog fed) and keeps it until the slot changes or is saved or cleared. The slot last loaded or saved is marked in magenta (`fileSlotCurrent`, `kitSlotCurrent`; NEW forgets it).
- **Also in this step (review fix):** the note publish of a layer (`layer_publishBeat`) is now one step with interrupts off for the TIMING offset, the pending copy and the hand-off to the active note, for samples and generators alike (a review found that the timer interrupt could land between those writes for the same layer and leave one note under another's timing, or lose it). With STYLE off the TIMING offset of the layer is now cleared for the note instead of keeping the previous note's.

**Settled:** grid (not list); a slot shows only what its file holds; UP and DOWN, held for ten; ADD opens the confirmation, ADD again confirms. **Still open (later steps):** a short name for a slot (a format change and a way to type it), COPY from slot to slot, RENAME, and a bank of kits beyond 100 (item 61).

**Status: released in V1.18 (2026-11-21); the owner tested the file on the unit: everything seemed fine.** **Done when** (on the unit): the LOAD, SAVE and CLEAR tabs show the grid with the factory slots filled; the cursor moves with UP and DOWN and ten at a time when held; the card shows the right tempo, length, lanes and instruments for each used slot; SAVE into a used slot shows the yellow banner and the song in memory beside the slot's; after a SAVE the new slot is filled and marked; a cut-off file shows red; the FILE page still loads, saves and clears as before.

### 61. More drumkits (planned for the week of 2026-11-16)

**Asked by the owner (2026-11-15):** more drumkits. Today there are 100 kit slots (`kDrumkitLibrarySize`, files `Drumkit_001.rwd` to `_100`), each 1500 bytes, picked by number. The limit is the slot count and the picker, not memory. Options: more slots (the file names have three digits, so up to 999), banks or folders of kits, and names for kits (needs a field in the kit file; the layout is in `docs/drumkit-specs.md`). The kits themselves are prepared in another thread from sample packs: the specifications for them are in `docs/drumkit-specs.md` and the checker is `02 Software/tools/check_drumkit.py`. Goes together with item 60 (the load and save screen).

### 62. Whole-code review after the owner's CRASH 7 (2026-11-20)

**Reported by the owner:** the unit works but sometimes crashes: the alert `CRASH 7 S02 P0F L13` (watchdog; stage 2, the screen; page 0x0F, the instrument page; audio load 13 %, so the audio did not starve the loop). Three review passes (storage and crash handling; audio engine and DSP; input, MIDI, sequencer, file formats and the display) read the whole firmware; each finding was checked against the code. Fixed in the fifth V1.17 test build:

**What the crash most probably was (two routes to the same signature).**
1. **The SD driver waited up to 30 s for a transfer that could not finish.** The HAL's error callback was not connected (the template had it commented out), so a CRC error or a timeout on the bus never ended the driver's wait, which was 30 s; the main loop stalled, and the 6 s watchdog restarted the unit. The instrument page streams the sample preview from the card in stage 2. Fixed in `sd_diskio.c`: the error and abort callbacks end the wait at once, one transfer or readiness wait is 0.8 s, a failed transfer is aborted by hand (not with `HAL_SD_Abort`, whose wait has no useful bound), the disk is marked failed (`SdBad`) so later calls fail at once, and `update()` mounts the card again. The HAL's command timeouts (`SDMMC_CMDTIMEOUT` 5000 ms, `SDMMC_STOPTRANSFERTIMEOUT` that wrapped to about 20 s) are 200 ms (the vendored `stm32h7xx_ll_sdmmc.h`: re-apply it if CubeMX regenerates the driver) and the software data timeout is 1 s (`-DSDMMC_SWDATATIMEOUT` in the Makefile). The status check no longer says "not initialised" while the card is programming, and `CTRL_SYNC` waits for the card, so a save is on the card when it reports success.
2. **A glitch of the card-detect line triggered a full rescan.** `interruptSd` (every 0.5 s) treated one reading of "no card" as a removal; `sd_reinitialize` then rescanned 2,500 samples without feeding the watchdog (the screen update inside it relabels the stage as 2), and the rescan overwrites the start of the sample pool with names. Now two readings in a row are needed, the interrupt only sets flags (`update()` closes, unmounts and draws), a loss shorter than 4 s skips the rescan, a real removal releases the pool and reloads the samples after the rescan, and the waits and scan loops feed the watchdog.

**Other crash and hang causes fixed**
- **Lane drawing:** two beats in one pixel column, or a short fill, gave a negative width that the LCD treated as billions of pixels (about a minute, then the watchdog). `lcd_drawBeat` clamps it and `Lcd::fillRect`, `clearRect` and `drawRect` refuse an empty size and cut an oversized one to the screen.
- **Bitcrusher wavefolder:** an unbounded loop in the audio interrupt (a very loud float sample took milliseconds; an infinity never ended). Now constant time (`foldSignal`, host-tested).
- **WAV header search:** a streamed file (RIFF size 0 or 0xFFFFFFFF) or a big metadata chunk made the loader step byte by byte for billions of reads. It walks the chunk list (`wavFindChunk`); an empty data chunk is unsupported (it ran away as size 0 - 1).
- **NaN and infinity** in a float WAV poisoned filters for good: the float compare is folded away by `-ffast-math`, so the test is in the bits (`finiteOrZero`), at the loader, the preview and the master. 32-bit integer PCM files are decoded as integers (they were read as floats).
- **Codec I2C** used `HAL_MAX_DELAY` (a stuck bus froze the loop) and wrote uninitialised data back after a failed read; now finite timeouts and no write after a failed read.
- **I2S DMA error** stopped the audio for good (the callback it used does not exist in this HAL): `HAL_I2S_ErrorCallback` marks it and the main loop restarts the stream. **MIDI OUT** had the same for UART6 (`txBusy` stuck).
- **Long press of the beat key** ran the beat generation (undo copy, LCD drawing) inside a timer interrupt at the audio's priority: now only a flag, the main loop does it.
- **layer_playBeat** built the beat in place while the sequencer timer interrupt could call it for the same layer: built apart, published at once.
- **Songs and kits:** a file cut short (no "EOF" marker, e.g. a save interrupted) is an empty slot, not zeros loaded over the current song; the arrays of the loaders are initialised; LFO, filter and effect values from a file are range-checked before they index tables.

**Sequencer and sound fixes**
- **NUDGE:** a beat with a negative nudge could be selected after its due time and stop the layer for the rest of the loop (V1.14).
- **PONG:** it faded out 50 samples into its forward half and restarted at the first frame instead of START; fixed. PROBABILITY 0 % played once in 10,000 hits; an LFO on END could index the number table at -1; an LFO phase change wrapping below zero ended 180 degrees off; quantizing could place a beat at or past the song end; `(menu = LAYER_SONG_MENU)` (an assignment) in `layerSong_resetAllBeats`.
- **Sound (the master soft clip and effects):** the soft knee went over full scale (peak 1.056) and stepped down above 1.25: it now ends at exactly 1.0 with zero slope (1.1667). The overdrive curve jumped by 0.125 at its threshold at the default -6 dB (continuous now, identical at 0 dB). The bit depth reduction truncated, so silence became a DC offset (-0.125 at 4 bits); it rounds now (silence stays silence). The flanger's read head ran past its buffer at TIME 5 ms and WIDTH 100. The audio interrupt now runs with flush-to-zero like the main loop (`FPDSCR`). All in `DspMath.h` with `test_dspmath` where pure.
- **Reverb off** no longer collapses every pan to mono (backlog 58).

**Found and not done yet (candidates for the next steps).** Four of them are done in V1.18 (item 65), marked below.
- **Coefficient changes are not atomic with the audio interrupt** (filters, EQ, effects: a dozen separate stores while the interrupt can run; a block can run with new `b` and old `a`). Build the coefficients apart and publish them in one step. **Done in V1.18 (item 65).**
- **The sequencer timer interrupt draws on the LCD** (`stop()`, `reset()`, precount hits) while the main loop may be mid-draw: set flags in the interrupt, draw in `update()`. **Done in V1.18 (item 65).**
- **A module that is switched off keeps its state** (reverb tail, filter history, compressor): it comes back when it is switched on again.
- **`setBeatFill(n, 0, 0, 0, 0)`** (set beat, reset, quantize) resets every beat's fill, pattern and ghost notes; `beatListRebuild` keeps them.
- **Measure and bar, START and END are validated against each other's old value when a song or kit loads**, so a song can load with the wrong length; and beats past a shorter song end stay as invisible beats. **Done in V1.18 (item 65).**
- **Saving is not atomic**: a slot is truncated and rewritten in place (write a temporary file, check every length, sync, rename); `f_write` results are not compared with the length. **Done in V1.18 (item 65).**
- **Refactoring:** `sd_loadFile` and `sd_loadDrumkit` decode the same kit twice; `sd_saveDrumkit` repeats `file_encodeKit`; `encoder_incValue` and `encoder_decValue` are two mirrored 650-line switches; `interruptTransition` is about 700 lines of ramps; `rhythm_setQuantize` repeats the beat rearrangement about ten times.
- **Performance:** the pitched layer path reads each sample three times through a volatile lambda; the distortion's `2.0f / M_PI` is a double.

**Status: released in V1.17; the owner reports it works fine (no crash since).** The crash may be gone for good or only rarer: if `CRASH 7` comes back, the cause is not one of the two found here.

**If it crashes again:** the alert text and `System/Crash.log` tell the stage and page; `SdErrorCount` (driver) and `audioFaultCount` (I2S) are new counters for a later diagnostics line.

### 63. EUCLID settings per layer (owner's report, 2026-11-20)

**Reported by the owner:** there is one set of EUCLID settings (and so one ACCENTS count) for all layers; changing it on one layer changes it for all, so there is no accent logic per channel.

**Cause.** The page's STEPS, HITS, ROTATE, GRID, MODE and ACCENTS were single variables of the machine. Applying them rebuilt only the selected layer's beats, but opening the page on another layer showed the settings of the layer edited last, and the next turn of any field applied that whole set (including its accents) to the new layer.

**Built in V1.17, released in V1.17** (`EuclidSettings` in `Euclid.h`, `test_euclid`): each layer has its own set. Opening the page on a layer loads that layer's set; every turn stores the set back for that layer. The sets are saved in the song file as an "EUC" block (64 bytes: marker, version 1, six bytes per layer) after the DUB block; older firmware never reads that far, and a song without the block (older songs, a new song) starts every layer at the defaults (16 steps, 4 hits, no rotation, the default grid, REPLACE, accents off). Values from a file are clamped. The autosave notices a change of the settings. Note: what is stored is the layer's settings, not the beats: the beats are in the song as before; the settings are what the page shows and edits for that layer.

**Not changed:** the settings are per layer, not per bank (the same set applies to whichever song bank is active when the layer is edited). Per bank would be 10 sets per bank; say if you want it.

**Status: released in V1.17.** **Done when.** Layer 1 with ACC 2 and layer 2 with ACC 4 keep their own values when moving between the pages; saving and loading the song keeps them; an older song loads with the defaults.

### 64. Check of the DUB reverb and the line-in (2026-11-20)

**Asked by the owner:** does the reverb of the dub machine work; does the audio input work (not tested on the device yet). Checked by reading the code and with host tests (`test_dubmix`: the reverb send and every line-in entry point through the DUB patch); not heard on the device.

**DUB reverb: the path is right, one leak fixed.**
- A strip's VERB send feeds the REV node at its own gain (a throw opens it fully); the node's stereo output goes to the master (`kDubRoutePatch`); VERB RTN is the reverb's WET; MODE to DUB switches the reverb on; the reverb's DRY is off in DUB (`fxDryScale`) and a switched-off reverb returns silence. A DIR strip is heard dry plus its send through the reverb (host-tested: dry 0.5, send 40 % gives 0.5 x (1 + 0.4 x the reverb's gain) at the master).
- **Fixed:** the dry part of a *transition* (switching the reverb or an effect on or off, changing its type, its damping, its surround) ignored `fxDryScale`, so for the length of the fade the raw send leaked to the master in DUB mode. All ten places multiply it now (the CHAIN sound is unchanged: the factor is 1).
- Known and left: VERB RTN turns are ignored while a previous mix change is still ramping (`reverb_setWet` refuses during `mixTransition`), so a fast turn can feel sticky; the reverb's DRY is lowered when WET goes above 25 (the DRY+WET limit of 125), so a reverb used in DUB comes back with less DRY in CHAIN; ECHO > VERB (the echo return into the reverb) is not built (design D2).

**Line-in: the chain looks right, with three things to know before the test.**
- It is **muted at start-up** (`kInitialMixerLiMute`): on the MIXER page, LI-VOL tab, hold ADD to unmute (it powers the codec's ADC, about half a second), hold CLEAR to mute. The codec setup was checked against the SGTL5000's registers: ADC and I2S output powered, line-in selected, stereo, unity gain (the source comment says the earlier measurement at +4.5 dB hit full scale).
- The signal is the **mono sum** of left and right, high-passed at about 35 Hz (the code's comment said 5 Hz: the pole 0.995 is 35 Hz; corrected to 5 Hz in V1.23, [78](#78-the-manufacturers-v110-brought-into-our-firmware-plan-of-2026-12-06)), then goes through the line-in's own **low-pass (one pole, about 7 kHz)** and a **downward expander** (closes below -62 dBFS to -18 dB, opens at -56 dBFS, 50 ms hold) before the LI-VOL level (`processAudioReceive`).
- **In DUB mode line-in has no strip** (design D4): its MIXER IN entry point picks a single path: EQ (through the dub filter, dry), FILTER 2 or EFFECT 1 (into the echo, with no dry), REVERB (only the reverb), SEND (straight to the master). So line-in cannot be heard dry and with an echo send at the same time yet (host-tested for every entry point).
- **Sound-quality note (the owner's rule):** the 7 kHz low-pass and the expander are there for the codec's noise, but they darken the input and eat quiet passages (reverb tails and fades of the source). They are fixed in the source (`LINE_IN_LPF_ENABLE`, `LINE_IN_GATE_ENABLE`). If the test shows they hurt, make them settings (or off by default) and judge the noise by ear.

**Status: the DUB leak fix released in V1.17; the owner reports V1.17 works fine; the line-in unmute and the reverb tail are still to be confirmed one by one.**

**To test on the device.**
1. Reverb: MIXER to DUB, MODE DUB; raise VERB on a strip and VERB RTN; hits should ring into a tail; MUTE the strip: the tail keeps ringing (a drop); a reverb throw (REVERB + pad) opens the send; with VERB 0 nothing reaches the reverb; turn the reverb off on its own page: silence, with no burst of the dry send.
2. Line-in: unmute on the LI-VOL tab, play a source into the input: the meter/level should move, check the tone and the quiet passages; try MIXER IN = EQ, FILTER 2 (echo) and REVERB while in DUB.

### 65. Stability first (V1.18, owner's choice 2026-11-21)

**Decided by the owner:** after the review (item 62) the next work is stability, before the planned features (59 to 61). Four of the review's open findings are built in V1.18; none changes the sound.

**1. Saving a song or a drumkit is atomic and checked** (`Global/SlotFile.h`, decisions in `Global/AtomicSave.h`, `test_atomicsave`).
- A slot (`File_NNN.rwf`, `Drumkit_NNN.rwd`) is no longer truncated and rewritten in place. The new content goes to `File_NNN.tmp`. Every write must put out all its bytes (a write that comes up short, as on a full card, was not noticed before), the file must be as long as what was written, and it is read back and compared by CRC-32 (a card that took a write wrongly is found now, not at the next load). Then it is renamed `File_NNN.new` and replaces the slot (delete, rename). If anything fails the slot is untouched and the temporary file is deleted; SAVE shows its error.
- A power cut or crash in the middle: at start-up (`sd_recoverSaves`, before the slots are counted) a `.tmp` file is deleted (never finished) and a `.new` file that is a whole slot file becomes the slot (the cut came between the verified write and the replacing). So a slot is always the old file or the new one, whole. CLEAR (the blank template of a slot) goes the same way.
- The autosave files keep their own scheme (two files, a seal with a CRC): they are written in place and now also get the length and read-back checks.
- Tested on the PC against a mock of FatFs (`tests/mock/ff.h`): every kind of failure (a write that fails, is short or stores a wrong byte, close, delete, rename), and a power cut at every step of a save, with and without an existing slot, then the recovery (and a cut during the recovery): the slot always holds the old or the new content, whole, and no temporary file remains. 203 checks.
- Known limit: FAT has no journal. A cut inside the single directory-entry rename could leave two names for one file; the window is a few microseconds and is not covered.

**2. Coefficient sets are published with interrupts off** (`IrqGuard` in `Global.h`). The filters, the EQ bands, the input low-pass and the overdrive and distortion tone filters computed their coefficients in the main loop and stored them one by one while the audio interrupt could run in between: one block could run with half old and half new coefficients (two stable filters mixed can ring or click). The maths is done first; the 5 to 12 stores happen inside a scope with interrupts off (well under a microsecond).

**3. The sequencer timer interrupt no longer draws on the LCD.** `stop()`, `reset()` (both also run from `interruptPlay`) and the pre-count commit drew on the display from a timer interrupt, which is long, can interleave with a draw of the main loop and delays the next tick. They set flags (`countDownClearFlag`, `bankTabRedrawFlag`, `precountDrawMask`) and `update()` draws. The beats hit during the pre-count are still stored in the interrupt at the same tick (so they play in sync); only their drawing is deferred (`layerSong_setBeat(..., draw_ = false)`).

**4. Loading a song or a kit sets pairs together.** `rhythm_setMeasure` and `rhythm_setBar` each check the product against the other's current value, so a song of 12 x 6 loaded over a song of 8 x 8 kept measure 8 (the file's beats then lay past the song end, and the song had the wrong length); likewise START and END of a layer's sample (a file's start 60 / end 100 over a layer at 0 / 50 kept start 0). The loader now uses `rhythm_setMeasureBar` and `layerInst_setStartEnd`, which validate the pair from the file (a damaged pair leaves the current values), and a beat at or past the song end is dropped.

**Review of the V1.18 changes (code-review, high):** a save that fails at its last step (the slot deleted, the rename failed) leaves its verified `.new` file; the next `slotSave` now renames it back into place before it starts, so a second failure cannot lose it (tested with a power cut at every step of the second save); the save pipeline takes a tick function that feeds the watchdog after every card operation (a failing card makes each one take up to 0.8 s); `SlotFile.h` moved to `Global/` as the repository's rule asks. A save needs room for two copies of the file (about 30 KB): a card that is full to the last cluster fails the SAVE with the error alert.

**Still open from item 62:** a switched-off module keeps its state (reverb tail, filter history, compressor) and comes back when switched on; `setBeatFill(n, 0, 0, 0, 0)` resets a beat's fill and ghosts when a beat is inserted after it; the refactoring and the performance notes.

**Status: released in V1.18 (2026-11-21); the owner tested the file on the unit: everything seemed fine.** **Done when** (on the unit): SAVE and LOAD of songs and kits work as before (SAVE a little slower: it writes, reads back and replaces); a song saved with a different MEASURE and BAR than the one in memory loads with the right length; recording over the pre-count still plays the first hits in time, and the beats appear in the lanes right after; no `CRASH` and no stray files except at most a `.tmp` or `.new` after a power cut (they are tidied at the next start).

### 66. Generators: noise and tones on a layer, a hiss bed on the mixer

**Asked by the owner (2026-11-21):** a noise generator for hiss, sirens and effects. Design agreed in chat: a layer plays a generator instead of a sample, and the mixer gets a continuous hiss bed. The DSP is hardware-free in `Generator.h`, host-tested in `test_generator`.

**GEN on a layer** (page 3, tab 7: OFF, WHITE, PINK, BROWN, TAPE, DUST, SIREN, RISER, LASER). The sequencer, fills, notes, MIDI, LFOs, routing, pan, sends and the 50-sample fades work as for a sample, and no sample needs to be loaded. The layer's fields keep their meaning where they can:

| Field | With GEN on |
|---|---|
| SAMPLE (page 1) | shows the generator's name, in yellow |
| LEVEL | level |
| PITCH | the generator's frequency: the tone of a noise (low-pass from 12 kHz at 0), the band of TAPE (4 kHz) and RISER (1.5 kHz), the clicks per second of DUST (6), the pitch of SIREN (600 Hz) and LASER (800 Hz) |
| DIRECTION | the shape of the sweep: up, down, up-down, down-up |
| RESOLUTION | bitcrush, as for a sample |
| START → LENGTH (page 2) | the note's length in 16ths (1-64), following the tempo; the LFO on START moves it |
| END → SWEEP (page 2) | 0 to 4 octaves over the note, on what PITCH sets (on SIREN: its warble rate); the LFO on END moves it |
| TIMING, PROB | as for a sample |
| STYLE OFF | the generator plays plain: its own pitch, no sweep, no bitcrush, for its LENGTH |

The sample's own START and END are kept and come back when GEN is OFF. The generators: white, pink (Paul Kellet's filter) and brown noise through a low-pass; TAPE (pink noise through a band-pass with a slow random wobble of the level); DUST (sparse crackle over a quiet hiss); SIREN (a band-limited square, PolyBLEP, whose pitch warbles half an octave each way, softened by a low-pass); RISER (white noise through a resonant band-pass, Q 5); LASER (a sine). Filters are state-variable filters (stable under fast sweeps). A note starts with a 2 ms fade-in.

**HISS on DUB page 3** (the next press of MIXER after DUB page 2: MIXER, DUB, DUB page 2, HISS, ROUTING; first row: HISS = OFF, TAPE, VINYL, PINK, WHITE; HISS LEVEL; HISS TONE; HISS DUCK). The first version had these four fields on DUB page 2; they moved to a page of their own in V1.18 so that the bed has a full-area screen (below) and page 2 keeps PAN, FX SEND and ECHO WIDTH. A stereo bed (left and right are independent noises) added to the master before master volume, in CHAIN and in DUB. LEVEL sets the target (-18 dBFS at 100, 12 dB lower at 50), but each type's source has its own loudness: at LEVEL 100 and TONE 70 the bed measures about -21 dBFS RMS for TAPE, PINK and WHITE and -29 for VINYL, and the HISS screen prints the measured figure; TONE is a low-pass from 1 kHz to 19.7 kHz; DUCK pulls the bed down while the layers play (envelope of the loudest layer, release about 0.25 s). Level and ducking glide across each block (no zipper noise), and setting HISS to OFF fades it out over one block, after which it costs nothing.

**Files.** A `GEN` block after the `DUB` and `EUC` blocks of a song (38 bytes: version 1, type, length and sweep per layer, the four hiss settings; V1.17 files keep their DUB and EUC offsets). Older firmware stops reading before it; a song without it loads with GEN OFF everywhere and no hiss. Autosave sees GEN edits. Not in kit files (loading a kit leaves GEN as the song set it) and not in layer copy/paste yet. The song is saved through `slotSave` like everything else (item 65).

**Sound rule.** All at 44.1 kHz in 32-bit float. Swept filter coefficients are recomputed every 4 samples (an 11 kHz control rate), which is inaudible on a sweep and saves most of the cost. Estimated cost: under 1 % of the audio block per playing generator and under 1 % for the hiss bed; to measure with `make PROFILE=1`. Voices and the hiss bed sit in the DTCM RAM (`GenDsp`).

**Screens (V1.18, asked by the owner: "nice screens for the noise generator and their related sounds").** Two full-area views like the others, plus names:
- **GEN view** (instrument page 2 while GEN is on; it replaces the sample's waveform): the **NOTE** as the real generator makes it (520 columns, each a short burst of the generator at that point of the note: a dim outline of the peaks, a bright body of RMS, a tick for every 16th of LENGTH), the **SWEEP** path (the generator's frequency over the note, +-2 octaves around what PITCH sets, DIRECTION shape, SWEEP octaves; markers at the start, middle and end, with the frequencies in text: low-pass or band in Hz, clicks per second for DUST, the warble rate for SIREN; clamped to the 19.8 kHz the filters stop at), and the **SPECTRUM** from 20 Hz to 20 kHz at the start (magenta), middle (white) and end (cyan) of the note, computed from the same filters the generator runs (curves for the noises; lines for SIREN's odd harmonics with its warble range, and LASER's sine). With STYLE off it shows the plain note.
- **HISS page** (DUB page 3): **TEXTURE** (one second of the bed, left above and right below, in dBFS from -60 to 0 with lines every 12 dB; the pops of VINYL stand out of the body), live **level bars**, the **SPECTRUM** with the TONE low-pass marked, and the **duck meter** (the bed's gain right now, green; the floor DUCK allows in yellow; grey when the bed is off).
- A layer that plays a generator reads **GEN TAPE** and so on in the lane, the EUCLID and DUB views and the NOTE page title.
- How it is built: the numbers are in `GeneratorView.h` (host test `test_generatorview`: the analytic spectra are compared with a measurement of the real generator, the peaks are deterministic, the sweep shapes, the lines, the hiss texture and the duck meter) and the drawing is a template in `GeneratorScreens.h`, run by the firmware's Lcd and by `test_generatorscreens` on a pixel buffer with the firmware's own font tables: every pixel is inside the lane area, only characters the font has are used (it has no `=`, `(` or `)`, and its `%` is unreadable at 7x9: the small font draws it), no two texts overlap, every pixel of the area is painted, and the live part's incremental drawing equals a fresh drawing. The pictures are in the app's Generators tab. Full redraws cost a few tens of milliseconds (the burst rendering); they happen when a setting changes, at most every 80 ms.

**Memory note.** `RAM_D1` (the 320 KB of AXI RAM) had 1.4 KB left with the generators; item 67 moves the reverb out of it.

**Status: released in V1.18 (2026-11-21); the owner tested the file on the unit: everything seemed fine.** Host tests cover the file block, lengths, sweep shapes, every generator (finite, bounded, audible, fades in, reproducible, extremes), the noise colours, PITCH and sweeps, the siren's pitch and warble, the laser's direction, the crackle density, and the hiss bed's level, stereo, ducking, release, glide and fade-out.

**To judge on the device:** the levels of the generators next to the samples (they sit around -12 to -17 dBFS RMS at LEVEL 100, DUST much lower with loud clicks); whether the 50-sample fade at the end of a long noise is too abrupt (a RELEASE could come later); the hiss levels.

**Next:** GEN in kit files and in layer copy/paste; a stereo generator (the noises could fill the right channel like a stereo sample); a release time; LFOs that run during a note (with [3](#3-lfos-cant-modulate-filters-or-effects) and the per-block LFO idea), which would let an LFO move a siren continuously.

**Review (code-review, high) before the merge into V1.18:** two bugs found and fixed: `layer_playGen` built the note in `tempBeatPlayData` while the sequencer interrupt could call it for the same layer (now built apart and published at once, as `layer_playBeat`), and its probability test used `>` where the sample path uses `>=` (a 0 % note played once in 10,000). The hiss page's texture first kept 20 KB of arrays on the 16 KB stack (found while building the screen) and now streams column by column.

**Second review (code-review, xhigh, of the whole V1.18 diff, then high on the fixes), all fixed before the hardware test and the release of V1.18:**
- **A GEN layer with RESOLUTION below the maximum had a DC offset** (`processAudioGenLayer` truncated by hand: silence became -0.125 at 4 bits, a click at every note onset, and a sample over 1.0 wrapped to the wrong polarity or cast a negative float to unsigned). It uses `quantize24()` now, like a sample (rounds, clamps; `test_dspmath` checks out-of-range input).
- **The CLEAR tab offered to clear an unreadable (cut-short) slot but ADD did nothing**, and an unreadable slot on the SAVE tab said "ADD SAVES HERE" with "THE SLOT IS FREE". ADD now acts on the same slot table the banner comes from (a used or unreadable slot can be cleared, an empty one cannot), and the SAVE tab says "ADD REPLACES THIS FILE" with "THE SLOT: NOT READABLE" (`test_filescreens` checks the banner and the gate rule for every case). A slot whose file was deleted on a computer reads as empty, so CLEAR does nothing for it (SAVE creates the file).
- **The HISS screen printed the LEVEL setting as dBFS** (-18 for every type); it prints what the bed measures (`hissViewTexture` returns the RMS of the second it draws): at LEVEL 100 and TONE 70, TAPE -21.8, PINK -20.8, WHITE -21.1 and VINYL -28.8 (`test_generatorview` compares it with an independent measurement of every type, level and tone). A silent or off bed keeps its LEVEL on the line.
- **NaN tests that `-ffast-math` may fold away** (`hissViewGainPx`, `gsSpectrumCurve`) use `isFiniteBits` / `finiteOrZero` now (`DspMath.h`).
- **Layer RESET and NEW DRUMKIT left GEN on**: `layerInst_reset` now sets GEN to OFF and LENGTH and SWEEP to their defaults (the layer plays its sample again). **NEW DRUMKIT therefore also switches off the generator layers of the song** (it already reset every other setting of the layers); a kit load does not touch GEN (GEN is not in kit files yet, see Next). Say if NEW DRUMKIT should keep them.
- **Loading a song with generators** redraws the lane names after the GEN block is read (an autosave restore at power-on showed the file's instrument name on a GEN lane); swapping the SD card forgets the grid's cached card and the "last loaded or saved" marks; `slotSave` with `atomic` refuses a path whose side files do not fit instead of writing the slot in place (`test_atomicsave`).
- Not done: `FsView` (about 3 KB) could live in the DTCM instead of the scarce AXI RAM.

**Done when.** A PINK layer with LENGTH 16 and a long reverb plays a hiss swell every bar; a SIREN thrown into the echo warbles; a TAPE bed with DUCK 60 breathes with the kick; a V1.16 song loads with no generators and sounds the same; page 2 of a GEN layer shows its note, sweep and spectrum and the HISS page shows the bed and a duck meter that moves with the kick.

### 67. RAM: the reverb lives in the DTCM RAM (V1.18)

**Why.** The main RAM (`RAM_D1`, the 320 KB of AXI SRAM) had 1.4 KB left once the generators and their screens were in. The linker refused a build that added 4.5 KB of static buffers; the next features (the load and save screen, item 60) would not have fitted.

**What was in it** (the `Controller` object is 252 KB): `layerLibrary` 153 KB (the beats of 10 layers: 5 banks of 64 beats with their fills), `reverb` 72 KB (its delay lines), the SD file objects 12 KB, the effects 4 KB, the rest small; and two static DMA buffers outside the object (24 KB for sample loading, 12 KB for the preview).

**Change.** The reverb is a reference member (`Reverb& reverb`) into a buffer in the DTCM RAM (`reverbStorage`, section `.dtcm`). `main()` zeroes the whole DTCM after the static constructors have run, so the object is built in place (`Controller::dtcmInit()`, placement new, the same zero-fill and default values the initializer list gave it) right after that. Nothing else changed: no DMA touches the reverb, and the DTCM is also faster than the cached main RAM (single-cycle, no cache misses), which helps the reverb's eight combs and four all-passes. Same algorithm, same numbers: it sounds the same (the owner's rule).

**Now.** `RAM_D1`: 73.5 KB free (was 1.4 KB). DTCM: 76.5 KB used of 128 KB, 54.5 KB free. Where to look for more room if it is needed again: the 24 KB and 12 KB DMA buffers can only move to another DMA-capable RAM (the D2 SRAMs are free, but the SDMMC2 internal DMA reaching them has to be checked in the reference manual), `layerLibrary` could drop the per-bank fill tables that are mostly empty, and anything the CPU alone touches (the effects' small state, the filter states) can follow the reverb into the DTCM.

**Status: released in V1.18 (2026-11-21); the owner tested the file on the unit: everything seemed fine.** **Done when** the reverb sounds exactly as before (tail, DECAY, SIZE, DAMPING, PRE-DELAY, SURROUND, a song with the reverb on loads and plays the same) and the CPU meter shows the same or lower.

### 68. nanoKONTROL Studio on the DUB mixer (V1.20, owner's request 2026-11-21)

**Asked by the owner:** the nanoKONTROL Studio to control the dub mixer, mapped to its third scene (proposal with my picks accepted: "let's go").

**Built in V1.20 (released with v1.21):** `Global/MidiCc.h` (hardware-free, `test_midicc`, 947 checks) and the Controller's `midi_serviceCc`.
- **Input:** `MIDI_EVENT_CC` (the parser already produced it) on any channel goes, in the receive interrupt, into a table that keeps the latest value of each controller (`CcTable`: only the interrupt writes value, a 16-bit sequence and the press count, the main loop keeps its own copies, so no lock). A fader costs one change per main-loop pass however fast it moves; a button press that came and went between two passes still counts.
- **Map (the Studio's own numbers, read from the unit by the owner, so no Korg editor is needed; any MIDI channel):** faders 1 to 8 = CC 2 3 4 5 6 8 9 12, knobs = 13 to 20, M buttons = 21 to 28, TRACK < and > = 60 and 61; the Studio's eight strips control eight of the desk's twelve columns (ten layers, ECHO, VERB), TRACK slides the window one column at a time (0 to 4). Fader: a layer's LEVEL, the echo's WET (Effect 1 as DELAY), the reverb's WET. Knob: a layer's ECHO send, the echo's FEEDBACK, the reverb's DECAY. M: toggles a layer's mute. A cyan bar above the desk's plates marks the window once a mapped controller has sent a message.
- **Take-over (`CcTakeover`):** a fader or knob applies only when it has reached the value shown (within 2 %) or crossed it between two messages, so a level never jumps; it lets go again when the shown value differs by more than 4 % from what the controller set last (the encoder, a loaded song, undo), and at every window move. A setter that refuses a value (the echo's and the reverb's WET while their mix transition runs) is tried again each pass.
- **Review (high) fixes:** a 16-bit sequence (exactly 256 messages between two passes hid the last value), take-over lets go on outside changes, the retry of refused values, the marker only for mapped controllers.
- **Known, accepted:** CC control has no switch of its own (MIDI IN off switches it off) and listens on every channel; the same CC numbers from any other device would act too.
- **D2, released in V1.21 (2026-11-24; CC numbers read from the unit):** S 29 30 31 33 to 37 and R 38 to 45 = echo and reverb throws on the strip while held (a per-strip mask `dubThrow`, a smoothed envelope per strip stepped once per audio block, `dubThrowStep` and `dubSendWithThrow` in `DubMix.h`, tested; the audio routing applies them in DUB mode); the unit has no X-Y pad (the large disc is the jog wheel), so the planned pad mapping (X = Filter 1 FREQ, Y = echo FEEDBACK past 100 % with `ccFeedbackFromPad` and `Delay::boost`) is dropped for now and the helper is kept; its design was: 0 to 80 % of the travel is the normal feedback index 0 to 80, the last fifth adds `Delay::boost` up to 0.35 so the loop gain reaches 1.15; **while `boost` is above 0 the echo's loop is soft-clipped (`softKneeClip`), otherwise the echo is untouched (sound-quality rule)**, so it self-oscillates but stays bounded; boost is cleared by NEW, a load and a Y below 80 %; jog (86) = echo TIME, one step per click (values 1 to 63 one way, 65 to 127 the other; a step the setter refuses while its transition runs waits). **A monitor** in the DUB desk's bottom-left corner shows the last controller message of any number (`CC 37 = 127`) for 3 seconds, so the real numbers can be read off the Drumboy; correct them in `MidiCc.h`.
- **The jog wheel moves the dub filter (owner's request 2026-12-03: "I want to use the jog wheel to control the cutoff for the filter, the main dub filter"; released in V1.22, 2026-12-06; not yet tried on the unit).** CC 86 no longer steps the echo TIME: it sets Filter 1's FREQ (the filter the FILT bus runs through; `filter_setFrequency(0, ...)`, the same setter as the encoder, so the FILTER 1 page and the curve follow). `ccJogTarget` and `ccJogMultiplier` in `MidiCc.h`, tested in `test_midicc` (961 checks): one step of the 200-step cutoff table per click, 2, 4 or 8 steps a click when the gap between clicks is under 60, 30 or 15 ms (the gap since the last pass with clicks, shared among that pass's clicks; a pause of 250 ms starts again at one), so a sweep bottom to top is 25 fast clicks; held at 0 and 199. It works whether Filter 1 is on or off and does not switch it on (the DUB switch leaves Filter 1 alone as before; to decide with the owner if the wheel should). With an LFO on the filter's FREQ the wheel moves the middle of the sweep. The thresholds are a guess (the wheel's clicks per turn are not known): **done when** the wheel sweeps the cutoff of an active Filter 1 smoothly from low to high in about a turn and a half when flicked and finely when turned slowly, the FILTER 1 page's FREQ follows, and the direction is right (clockwise opens); if not, tell me what it does and the numbers change in one place. **Reworked in V1.25** (the owner, 2026-12-14: it does not work well): the encoding is found from the messages, a click is 1/24 octave instead of a table step, the monitor shows the encoding and F1 OFF; see 78, sprint 6. `ccJogPending` and the echo-TIME code are gone (the echo's TIME is set on the EFFECT 1 page as always). Flash +16 bytes (895,884 in all).
- **Not yet:** MIDI learn (no numbers needed); a settable channel; LFOs on the echo; a limit on how long the self-oscillation may run.
- **Setup:** `docs/nanokontrol-studio.md` (the CC list for the Kontrol Editor, the connection through Loopy Pro and the Scarlett or a USB host to DIN box).

**Status: released with v1.21 (2026-11-24; V1.20 had no tag of its own); the owner tested the new nanoKONTROL mapping on the unit: it works. Done when** (on the unit): with the Studio as it is (no editor), a fader moved to the level shown takes hold and then sets that layer's LEVEL; the knobs set the ECHO send (the DUB desk follows); an M button mutes and unmutes the layer; TRACK > shows the cyan bar one column to the right and the faders take over again only when they reach the new values; the ECHO and VERB columns follow with their WET, FEEDBACK and DECAY; moving a fast fader does not slow the Drumboy.

### 69. LFOs on the filters (V1.21, owner's request 2026-11-22: "start with more destinations for LFOs")

First slice of item 3: the four continuous destinations FREQ and RESONANCE of filter 1 and filter 2.
- **How:** `Global/LfoMod.h` (hardware-free, `test_lfomod`, 226 checks). The LFO value comes from the same table as a layer's (`kLfoDataLibrary[type][sampleCounter]`, `d` 0..1 around 0.5, depth `dep`). FREQ: `base x 2^(6 (d - 0.5) dep)`, so +-3 octaves at full depth, kept inside the filter's table range; RESONANCE: `round(range (d - 0.5) dep)` around the set index (+-50 % of the range at full depth). `Filter::designAt(hz, resonance)` designs and publishes under `IrqGuard` (the audio interrupt reads the whole set in one block); `calculateCoef()` is the set values.
- **When:** `Controller::lfo_updateModules`, main loop, every 5 ms, only while the sequencer plays and the filter is on; the filter is designed again whenever the cutoff moved by more than 1/512 octave (about 0.14 %) or the resonance step changed (so a moving LFO is followed almost step by step, a still one costs one design); when playback stops, or the LFO is taken off, the set values come back with one design; a knob turn, or a change of SLOPE, TYPE or DRIVE, while modulating, designs at the set values and the next pass takes up the modulation again (`calculateCoef` clears `modActive`). **Sound-quality note (the owner's rule):** the coefficients are published whole, without interpolation, at 200 updates a second with steps under 0.14 % of the cutoff (the biggest step of a full-depth sine over 3200 steps is under 1/48 octave per LFO step); if a sweep on a high resonance is heard to zipper, the next measure is a per-block interpolation of the coefficients or a faster update, not fewer designs. A bad LFO value (NaN, infinity) is no modulation.
- **UI:** SHIFT + turn on FREQ or RESONANCE on a FILTER page picks the LFO (-- , 01 to 10, wrapping), the layer pattern (on other pages that bind the filter encoders SHIFT does not pick); the text box under the field shows `LFO 03` in yellow (cleared on leaving the page). The LFO page is as before (type, rate, phase, invert, depth, active).
- **File:** an `LFD` block (marker, version 1, four numbers) after the `QNT` block, read back only when that block was whole; a song without it, NEW and a load of an older song have no LFO on a filter; the autosave CRC includes it. Not in drumkit files.
- **Not yet:** the layer's PAN, the effects' parameters and wet, the reverb, the EQ bands (the same `lfoModIndex` pattern fits them; each needs its UI slot and its smoothing); an LFO that restarts at each hit (backlog 25); the LFO value shown moving on the filter page.

**Live values (owner's report 2026-11-23, "the applied values do not show"):** while the LFO moves a filter, its FREQ field (with the HZ or KHZ unit) and its RESONANCE field show the value the LFO gives now, in yellow, like the layer's LFO values (item 1); 25 redraws a second at most, only when the shown text changes; the set value comes back in white when the sequencer stops or the LFO is taken off (`lfoFreqLabel`, `filter_liveKey`, `test_lfomod`).

**Status: released in V1.21 (2026-11-24); the owner tested the LFOs on the frequency (they work) and the yellow live values. Done when** (on the unit): a sine LFO (rate about 1 bar, depth 100 %) on filter 1 FREQ sweeps the sound smoothly and audibly while playing, with no clicks, and the cutoff comes back to the set value when stopped; RESONANCE moves the peak; two filters with different LFOs work together; the assignments save and load with the song; `UDR` and `OVR` stay clear.


## 70. DUB desk: LINE IN channel and harder returns (V1.21 test build)

- **Returns:** the signal lights of ECHO and VERB read the output peak of the echo and the reverb. In DUB mode the echo takes its input at full level and the reverb's output gets +12 dB (`kDubEchoLevel`, `kDubReverbGain` in `DubMix.h`): a simulated drum hit came back from the reverb at -11 dB at WET 100 % (comb inputs scaled by 0.015), and the echo's hidden LEVEL (default 50 %) lost another 6 dB. CHAIN mode is untouched. No filter, bit depth or rate was changed (sound quality rule).
- **LINE IN:** column 12 of the desk (13 columns of 70 px): fader = `mixer.liVolume` (0 to 20, 5 per step), BUS, ECHO and VERB sends, mute, signal light from the line-in peak. In DUB mode the line-in is routed with its own node gains (`dubLineGains`) instead of the MIXER IN destination. File: a `LIN` block (8 bytes) after `LFD`. nanoKONTROL: the window slides over 13 columns.
- **Not yet:** throws (S, R) on the line-in, an FX send, pan.

**Status: released in V1.21 (2026-11-24); the owner tested LINE IN and the harder returns on the unit: they work. Done when** (on the unit): a hit into the reverb at WET 100 % and send 100 % is clearly the loudest thing on the desk, the echo repeats are as loud as the dry hit at feedback 50 %, and a line-in source can be sent to the echo with the LINE IN knob while its light moves.

### Crash report 2026-11-23: `CRASH 7 S15 P16 L24` (V1.21 test build with the Performance page and the LFO overview)

- Decoded: a watchdog restart (the main loop did not run for 6 s), in stage 15 (MIDI notes in; this stage also holds the nanoKONTROL handler and the filter LFO update), on page 0x16 (the SONG page, chain or PERFORM), audio load 24 % (so not an overload).
- Nothing found by reading: no loop or wait in the code that runs in that stage. To see which of the three parts stalls, the nanoKONTROL handler and the filter LFO update now have their own stages (18 and 19, `WD_STAGE_CC`, `WD_STAGE_LFO`) in the next test build; stage 15 then means the note loop itself.
- Open: what the owner was doing (nanoKONTROL or MIDI notes in, which SONG page, playing or stopped) and whether it repeats.

### Quantize now: a utility for notes already recorded (released in V1.21, 2026-11-24; tested on the unit: works; owner: "go with your defaults")

On the RHYTHM page after STRENGTH: tabs 5 to 7, NOW GRID, NOW SCOPE, NOW APPLY (`ENC_RHYTHM_QNGRID/QNSCOPE/QNAPPLY`, `kMaxRhythmTab` 7); while one of them is selected the lanes give way to the screen (`QuantizeNow.h`, `QuantizeNowScreens.h`, `test_quantizenow` with 3184 checks, `lcd_drawQuantizeNowData`). Defaults taken: it lives on the RHYTHM page; the grid is its own (it starts as the page's QUANTIZE and does not change the song's grid or touch the QUANTIZE lock); the strength is the page's STRENGTH (partial moves as in recording); the scope starts on THIS LAYER (the selected layer, active bank), THIS BANK is every layer's active bank, ALL LAYERS is every layer and bank. **The encoders have no push, so "encoder press" became two turns of NOW APPLY to the right** (READY, SURE?, apply; left, five seconds or any new choice disarms; DONE stays until a choice changes). The apply snaps the starts with `quantizeSnap`, rebuilds each bank (`beatListRebuild`: sorted, notes landing on the same point joined, ends and fills recomputed) under the interrupt guard and stores every touched bank in one undo group (`UNDO_QUANTIZE`; ALL LAYERS is 50 banks of the log's 64). Not done: asking before the QUANTIZE field's own re-quantize of the whole song (it still happens at once when the lock is off), a per-layer strength.
**Tested on the unit again (2026-11-24): works after the layer fix.** **Second report (2026-11-24, "I am not able to do a quantization that works"): THIS LAYER was always layer 1 on the RHYTHM page (it used `selectedLayerNum`, which is -1 there), so the picture, the counts and the apply were about the kick whatever was recorded. Now a pad pressed while a NOW field shows picks the layer (`qnLayer`; the pad still plays), and the screen says so.** **Tested on the unit by the owner (2026-11-23): it works (after the fix below).** **Fixed after the first test ("it goes to SURE? but I cannot apply"):** the encoders work whatever tab is selected, and the arming was cancelled at once when the NOW screen was not the one showing (the field kept showing SURE? while the state was READY). Now turning a NOW encoder brings its tab and screen up first, and the arming no longer depends on the tab. **Done when** (on the unit): NOW GRID, NOW SCOPE and NOW APPLY follow the tab keys and show the screen; the picture matches the notes (the first two beats of the selected layer) and the counts match the scope; APPLY needs two turns; the notes then sit on the grid (at strength 100) or part of the way; MUTE + LEFT brings them back for all banks of the scope; it works while playing; the QUANTIZE and STRENGTH screens of tabs 3 and 4 still look as before.

### 71. Channel strip: a sound chain per layer (owner's idea 2026-11-24, decisions agreed the same day; builds on 47)

A new instrument page for one layer's own chain, before the layer goes to the mixer (Filter 1 and Filter 2 stay as they are). The sample is chosen on the page, then the chain runs in a **fixed order**: ENV (attack and decay of the tail, the gap today: one-shots can only be cut with START and END), DRIVE (a soft saturation, mild curve with a little oversampling so it does not alias or thin the sound), FILTER (LP, HP, BP and notch, resonance, a 6, 12 or 24 dB slope from the same `filterDesign`, plus an extra high-pass), EQ (one band: bell or shelf) and COMP (threshold, ratio, attack, release, makeup, and a sidechain from another layer), then pan, level and the sends as today. Each block has its own on switch; a block that is off costs nothing. Mockup: the app's Screen ideas tab, "Channel strip" (the sample list on the left, the five blocks as boxes with a small picture each, the selected block's own picture below, the eight encoders on the selected block).
- **Cost (estimates from 47, not measured):** filter 1.6 to 3.2 % of the audio block for ten layers, a one-band EQ about half of the 3 to 6.5 % of two bands, drive under 1 %, the compressor about 1 to 1.5 %, the envelope almost nothing: about 8 to 12 % with every block on in every layer. A stereo sample needs both channels filtered. The sound is not thinned to save time (owner's rule): if the audio runs short, the room comes from elsewhere; the CPU bar is read before and after each block.
- **State:** a few dozen bytes per layer in the DTCM RAM, the coefficients published inside an `IrqGuard` scope.
- **Files:** a block `CHN` after the `LIN` block of songs and in kits (marker, version, per layer the settings of each block); older song files load with every block off; an older kit (no CHN block) leaves the strips as they are.
- **Later:** a bit crusher, a transient shaper, polarity and width, LFO destinations (cutoff, drive, threshold: the filter LFO code takes them), choke groups (19).
- **Steps:** (1) the DSP in a hardware-free header (`ChannelStrip.h`: envelope, drive, filter, EQ band, compressor) with host tests of known responses and levels; (2) the audio path on the layer buffers and the file block, filter first with the CPU measured; (3) the page and its views; (4) the compressor with its sidechain; (5) ENV and DRIVE; (6) the EQ band.
**IMAGE block added (owner's idea, agreed 2026-11-24): a sixth block after COMP and a fifth instrument page, the stereo stage** (mockups in the app's Screen ideas tab: "Channel strip" with six boxes, and "Stereo stage": every layer as a bar on one stage, centred at its pan, as wide as its width, with the bass mono corner marked and a correlation number per layer). IMAGE: SPREAD (a mono layer becomes a decorrelated pair, all-pass chains, 0 to 100 %), WIDTH (0 = mono, 50 = as it is, 100 = twice the side) and BASS MONO (the side signal high-passed at 40 to 400 Hz, 24 dB per octave; the middle is never touched, so a mono signal comes out exactly as it went in). **Found while building it: taking the lows off with `L - lowpass(L)` leaves only 6 dB per octave of attenuation of the side (an anti-phase 60 Hz tone came out 14 dB down instead of silent); high-passing the side is the right way.** PAN stays the layer's own (`Pan.h`), shown on the stage page as the same value. A mono layer gets a right-hand buffer only when WIDTH, SPREAD or BASS MONO is on; the routing already carries stereo layers. Later: a Haas delay (about 35 KB for 20 ms across ten layers), auto-pan as an LFO destination, mid/side EQ, polarity of one side.
**Step 1 done (2026-11-24): `ChannelStrip.h` (the five blocks, the parameter scales, the `CHN` file block of 224 bytes, three bytes of it for IMAGE) with `test_channelstrip` (71 checks, with the IMAGE block): LP, HP, BP and notch at 6, 12 and 24 dB against their analytic response, resonance, the extra high-pass, the EQ bell and shelves, the ENV ramp and the -60 dB tail, the drive (unity for small signals, 2x oversampled: the folded harmonic of a hard-driven 7 kHz sine is 8 dB or more lower than the same curve at the sample rate, 7 samples of delay, a full-scale input stays within 1 dB of full scale), the compressor (4:1 over a threshold of -19.8 dB reduces about 14.9 dB, makeup, sidechain, stereo link, release), bypass bit for bit, NaN safety, the file block.** **Steps 2 and 3a released in V1.21 (2026-11-24; the owner tried the fields and the sound: works fine; the CPU bar with blocks on, the sidechain, IMAGE and save and reload are not yet checked on the unit):** `processAudioChannelStrips()` runs each layer's chain on its own block between `processAudioLayer()` and the layer meters (so the meters, the routing and the DUB desk hear the result); the state of the ten chains lives in the DTCM (`ChDsp`, built in `dtcmInit()`; `.dtcm` is now 82 KB of the 128 KB, the linker assert passes); the envelope starts with each note (`chDsp.trig` set where the active beat is taken over in `processAudioLayer`); a silent layer keeps its chain running for 3000 blocks (2 s) so tails ring out, then sleeps; a COMP sidechain reads a copy of the other layer's block as it came out of the sample; a layer with every block off costs nothing; a mono layer gets its right channel in `stereoDsp.layerR` only when IMAGE is on (the routing already carries it). The settings (`chSettings`, `ChSettings`) are saved in a `CHN` block after the `LIN` block of songs and in the autosave CRC, and a song without one (and NEW) has every block off. **The page (`CHAIN_MENU`, 0x19, the fourth instrument page: I + a layer pad, then the same pad again through pages 1, 2, 3):** BLOCK, ACTIVE (right on, left off) and the block's parameters (`chParam` table: names, ranges, texts, units), values gray while the block is off; a pad selects its layer and still plays through the chain. **The pictures are built (2026-11-24; `ChainView.h`, `ChainScreens.h`, `test_chainview` with 5753 checks):** while the chain page is open the lane area shows the layer and its sample, the list of the six blocks (on or off, with a short summary), the six boxes with a small picture each, and the selected block big: the filter's and the EQ band's response from the very coefficients the audio runs, the compressor's transfer curve (level in against level out, threshold marked), the envelope's level over time (the axis is 1.25 times the decay, or 1 s on HOLD), the drive's transfer curve and IMAGE's side (cyan) and mid (white) responses with the bass mono corner marked. **The stereo stage page is built (2026-11-24; `StageView.h`, `StageScreens.h`, `test_stageview` with 949 checks; `STAGE_MENU`, the fifth instrument page: the instrument key again on the chain page):** one bar for each layer on a stage, centred at its pan, as wide as its image (a mono layer is a point, SPREAD widens it, a stereo sample is 100 %, WIDTH scales it), the bass mono corner marked in yellow, and a correlation number at the right measured in the audio only while the page is open (three sums per stereo layer and block, read and smoothed every 40 ms: green from +0.60, yellow from +0.10, red below, `--` after a second of silence, MONO for a point). The fields are PAN (the layer's own pan, the same value as on instrument page 3), WIDTH, BASS MONO and SPREAD (the IMAGE block's parameters: the block switches itself on while one of them is not neutral and off when all are, so a neutral image costs nothing); a pad selects the layer. **Not yet:** the sample selection on the page (the sample is chosen on page 1), kits (the strip is saved with songs only), the compressor's gain-reduction bar, the stage page, LFO destinations, the CPU measurement (read the CPU bar with blocks on and off). **Kits (released in V1.22, 2026-12-06; built 2026-11-27): the channel strips are saved in drumkit files too**, as a CHN block after the `EOF` marker (older firmware stops at `EOF`, so kits stay readable both ways); loading a kit without the block (older kits) starts every strip with every block off, like a song without one. `sd_saveDrumkit` and `sd_loadDrumkit` (`chPublishSettings`: the audio interrupt never sees half a kit), format in `docs/drumkit-specs.md`, `test_atomicsave` builds a kit file with and without the block (262 checks). **Status: audio and page built; the owner tried the build on 2026-11-24: "works fine" (the CPU bar, the sidechain and IMAGE not yet reported); pictures, kits and stage page open. Done when** (on the unit): a low-pass on the hats does not touch the snare routed the same way; each block's picture matches what is heard; the CPU bar with every block on stays under the 80 % gate; old songs sound as before. **Values on the chain page (owner's test, 2026-11-24: "values for the chain parameters do not show, i.e. attack and decay on ENV or cutoff in the filter"):** the pictures had only a bare yellow line, so the numbers are now on them: a panel under the block list gives every parameter of the selected block with its unit (`chvDrawValues`, name left, value right, gray while the block is off), and the big picture writes the main values where they belong (`chvDrawPlotValues`: CUTOFF and HIGH PASS on their frequencies, the EQ band's frequency and gain, the compressor's THRESHOLD and RATIO, the bass mono corner and the width, the envelope's ATTACK and DECAY at their moments with dotted lines; the drive its amount and input gain); the envelope's time axis now always holds the whole attack. `chvValue` writes the value as the fields do, the percent unit as PCT (the font has no percent sign). `test_chainview` now draws every parameter at both ends for every block (48,478 checks: inside the lane area, only the font's characters, no overlaps).

**ENV fixed (owner, 2026-12-18: "ENV no funciona bien, el attack no afecta nada"; V1.26 test build of that day):** two faults of the design, not of the wiring (the envelope starts again with every note, generator layers included).
- ATTACK went from 0 to 50 ms in steps of 0.5 ms: a few clicks of the knob gave 2 to 5 ms, which no drum shows, and 50 ms took 100 clicks. Now 0 is none and 1 to 100 run from 1 ms to 2 s on a log scale like DECAY's (10 ms at 31, 20 ms at 40, 43 ms at 50, 200 ms at 70, 2 s at 100).
- DECAY ran from the note's start, during the attack, so a long attack met a sound already decayed. Now the tail starts where the attack ends, as an attack-decay envelope does; the picture and the DECAY line on the page follow (`ChainView.h`, `ChainScreens.h`).
- The attack stays a linear ramp of the level. The CHN block keeps its version: the same index is now a longer time (an older firmware reads a newer song's strips whole, with its own scale), so a layer whose ATTACK was turned far up while it did nothing now fades in slowly.
- `test_channelstrip` (the scale, the ramp to full level before the tail, a 2 s attack at a quarter after 0.5 s and half after 1 s, a 10 ms decay after a 2 s attack still peaks at full level) and `test_chainview` (the axis, the picture, the texts).

### 72. Review of the whole code, 2026-11-24: seven findings (released in V1.22, 2026-12-06)

The owner asked for a thorough review of the project; it ran over our own code (`Core/Library`, `Core/Src`, `FATFS/Target`, the tests and tools; not the vendored HAL and FatFs). It found no cause for `CRASH 7 S15 P16 L24`, but it found the only code that can hang the audio interrupt, and six smaller things. All released in V1.22 (2026-12-06) and covered by host tests where the logic is hardware-free:

1. **LFO PHASE could leave the counter negative.** `lfo_setPhase` wrapped with `> size - 1` on a float counter, so 3199.6 became -0.4, and the table read took index 65535. Now `lfoShiftCounter` wraps into [0, 3200) and `lfoTableIndex` (used by `lfoTableValue` and the filter LFO reader) can never return an index outside the table (`LfoMod.h`, `test_lfomod`).
2. **Unbounded wrap loops in the audio interrupt.** `sinFast` (phaser and the EQ and filter coefficient code) and the chorus and flanger read positions wrapped with `while (x >= 1) x -= 1`; an infinity never left the loop and the watchdog restarted the unit. `wrapRange` (`DspMath.h`) wraps in constant time and gives 0 for NaN and infinity; a value already inside is returned untouched, so the sound is bit for bit the same. It also closes a hole in `sinFast`: a phase of -1e-9 plus one is 1.0, which read the table at index 1024 (`test_dspmath`: 67,456 checks).
3. **Filters 1 and 2 and the EQ had no check of their history.** One NaN fed back for good (only the final output was guarded, so the route went silent). `historySanitize` looks at each filter's and EQ band's history once per block and clears it when a value is not a number (a click at worst, instead of a dead route).
4. **Loading a song or NEW could race the audio interrupt on the channel strips.** The settings are now read aside and published in one `IrqGuard` scope (`chPublishSettings`), and the strips' states are started again inside the audio interrupt (`resetAll`) instead of from the main loop.
5. **ENV with ATTACK 0 muted the first sample of every note** (the ramp started at 0). With no attack there is now no ramp. A real attack still ramps from 0 (`test_channelstrip`).
6. **`MidiCc.h`'s header table** is the real mapping now (S 29 30 31 33 to 37, R 38 to 45, wheel 86, no X-Y pad).
7. **The tools** `check_drumkit.py` (a `fmt ` chunk under 16 bytes) and `package_firmware.py` (a payload under 8 bytes) reported a traceback; they now say what is wrong. `--max-seconds 0` is no longer taken for "not given".

**Also in V1.22 (owner, 2026-12-02: "the STYLE switch on the instrument page doesn't work, I think"):** nothing wrong was found in what STYLE does (the knob, the field, the file and the three play paths all follow it: ON uses PITCH, DIRECTION, RESOLUTION, START, END, TIMING, PROBABILITY and the LFO slots; OFF plays the sample plain at its level; at the default values the two sound the same). But the knob **toggled on every step in either direction** with the slow resolution (about two clicks to the first flip at rest, then one per one and a half clicks), so a turn of three or four clicks flipped it twice and left it where it was. **It is direction-aware now: turn right = ON, turn left = OFF** (ADD + turn: every layer), like ACTIVE on the chain page. To tell by ear: set a layer's PROBABILITY to 0 (it never plays with STYLE ON) and turn STYLE OFF: it plays every hit. Other fields that toggle on any turn (the reverb's active, NORMALIZE, and so on) have the same habit and were not touched.

**Also fixed in V1.22 (found by the step edit screen's tests, backlog 75):** removing a beat with a complex fill left its fill slot in use for good (`Bank::resetBeat`), so deleting beats could use up a layer's fill slots.

**Not done, on purpose:** `FATFS/Target/sd_diskio.c`: in the slow (unaligned buffer) read path `ret` is not set when `count` is 0 (FatFs never asks for that) and the path does not wait for the card to be ready between two sectors as the fast path does. The wait would change how the SD card is driven and is not worth the risk without a test on the unit; noted here for the next time the SD driver is touched.

**Status: released in V1.22 (2026-12-06). Done when** (on the unit): everything sounds as in V1.21 (the changes in 1 to 4 only matter for values that never occur in normal use); the CPU bar with the phaser, chorus and flanger on is the same as before (the wraps are now a compare and a bit test in the ordinary case, but `sinFast` is inlined in many places and the file grew by 5 KB); an ENV block with ATTACK 0 on a hard transient keeps its first sample; a song loaded while playing does not click on the channel strips. The flash is 93 % full (857 KB of 917 KB), room for about 60 KB more.

### 73. Settings per song part (owner's request 2026-12-02; released in V1.22, step 1)

**Asked:** "the settings in the sample page, in the MIDI, need to have settings by song part. For example, the accents in an Euclid loop should be saved as part of the song part, so when switching song parts the number of accents changes accordingly to what it was saved." A song part is a bank (five of them, chained by the SONG page). The pattern the EUCLID page makes is the layer's beats in one bank, but until now its settings (STEPS, HITS, ROTATE, GRID, MODE, ACCENTS) were one set per layer for all banks, so after switching parts the page showed the settings of whatever part was edited last and the next turn re-made the new part's pattern with them.

**Step 1 released in V1.22 (2026-12-06; in the owner's test of 2026-12-03): the EUCLID settings are per layer and per song part.** `euclidSet[layer][bank]`; the page loads the set of the part it works on when it opens and **again whenever the part changes while it is open** (a chain step, SONG + a pad, a jump: `euclid_bankChanged`, polled in the main loop, it also rebases the page's CLEAR snapshot to the new part's beats); every turn stores into the part's set; long COPY and PASTE of a whole part carry the sets with them; NEW and songs without the block start every part at the defaults. **File:** a new `EUB` block after the `CHN` block (`Euclid.h`: "EUB", version 1, ten layers times five parts times the same six bytes as the EUC block, 304 bytes; older firmware never reads that far). The old `EUC` block stays and carries part A, so older firmware keeps working; **a song made before V1.22 has only the EUC block and every part of a layer starts with that layer's set, so it shows what it showed before.** Autosave counts the EUB block in its CRC (an edit in part C makes it write). `test_euclid` has the block (round trip, accents that differ by part, an old song, bad and short blocks, clamping; 51,693 checks).

**Open, needs the owner's answer: which other settings belong to a song part.** The EUCLID page is the clear case (the pattern is the part's). The instrument pages (LEVEL, PITCH, DIRECTION, RESOLUTION, START, END, TIMING, PROBABILITY, the LFO slots, the sends, MUTE, FILL, STYLE, PAN, and the channel strip) are one set per layer today and the audio reads them at every hit. Proposal if wanted: a "scene" per part, the layer record (25 bytes) times ten layers times five parts, switched in with the part; proposed first: MUTE, FILL, LEVEL and PAN (the mix of a part), then the rest. The NOTE page needs nothing: its VELOCITY, CHANCE, CONDITION and NUDGE already belong to each beat, and so to its part.

### 74. LFO pulse width (owner's request 2026-12-02: "for the LFO type pulse I want to be able to edit the length of the pulse")

**Released in V1.22 (2026-12-06; in the owner's test of 2026-12-03).** The SQR type is a pulse, high for the first part of its cycle and low for the rest, always 50:50. It has a WIDTH now: 1 to 99 percent of the cycle that is high (50 = the old square, entry for entry), `Lfo::width`, `lfo_setWidth`, `lfoPulseValue` (`LfoMod.h`; the pulse needs no table of its own, only a threshold on the table index, so the 3200-entry tables are untouched). Every reader takes the wave through `lfoWaveValue`, so the layers' LFOs, the filter LFOs and the overview all follow the width. **Where it is:** the LFO page has no free field (the small wave and the rate and duration labels fill the middle of the top row), so the width takes the place of the rate label at the left of the wave while the type is SQR ("25%" above "WIDTH"), and **the third encoder of the top row sets it** (it does nothing for the other types); the small wave and the overview's rows, big plot and title ("SQUARE W25") draw the real pulse. LFO copy and paste carry it. **File:** an `LPW` block ("LPW", version 1, ten width bytes, 14 bytes) after the EUB block in songs and after the CHN block in kits; older files have every pulse at 50; the autosave CRC counts it. **Tests:** `test_lfomod` (the pulse is the old square at 50, exactly width percent of the entries high at every width, one edge, the narrowest and widest pulse, the block: round trip, bad and short, out-of-range bytes) and `test_lfoview` (the plot of a pulse is high for its width's share of the columns). **Done when** (on the unit): SQR at 50 sounds and looks as before; turning the third top encoder on a SQR LFO moves the width from 1 to 99, the wave on the page and in the overview changes with it, a 10 % pulse on a filter's FREQ gives short jumps, and a saved song or kit brings the widths back. Not done: a width on the other types (a saw's ramp or a triangle's peak position would be the same idea), and a width on the arrow-key tabs.

### 75. The step edit screen as an editor, then automation (owner's idea 2026-12-02; decisions: "recommended" on all three questions)

**The idea:** "improve the step edit screen to be editable first, and then include automations for the drops, the reverb and the delay throws". **Step 1 released in V1.22 (2026-12-06; in the owner's test of 2026-12-03): the screen edits.** An **edit cursor** on the QUANTIZE grid (`noteCursor`, the new CURSOR field: the bottom right encoder of the NOTE page, `ENC_NOTE_CURSOR`, shows bar.beat.16th): turning it steps the cursor one grid point and a note at the new point is selected. **ADD** (a short tap, with no encoder turned meanwhile) places a plain note at the cursor and selects it (a note already there is just selected; a full bank says so). **ENC + the CURSOR encoder** moves the selected note one grid point, over other notes, and the cursor goes with it. **ENC + CLEAR** deletes the selected note (the one before it is selected afterwards, the cursor stays for the next one); CLEAR alone still resets the note's settings, as before. **Step entry:** with the song stopped, a pad of the selected layer places a note at the cursor (the pad still plays its sound) and moves the cursor on. Choosing a note with the NOTE field moves the cursor to it. **The band:** the cursor is a triangle and the play position (while the song plays) a yellow line, drawn in a band of their own between the condition dots and the velocity bars (`noteViewDrawBand`, `NoteView.h`; the triangle is magenta over a note and white over an empty point; the play line moves 25 times a second at most), so the beats' rows are never touched. Everything is one undo step like the other bank edits (UNDO_MOVE for place and move, UNDO_DELETE for delete) and goes through the bank swap with the sequencer held off (`layerSong_commitBank`), so it is safe while playing. `beatListPlace` and `beatListRemove` are in `BeatList.h` with `test_beatlist` (random banks with fills: every bank invariant holds after a place and after a remove, the other notes keep their settings, a refused place changes nothing, a full bank refuses; 41 million checks) and `test_noteview` (the band's geometry and a drawing on a pixel buffer: nothing outside the band, a redraw leaves no trace). CLEAR was kept as it was because the owner uses it to reset a note; I had proposed CLEAR for delete, and ENC + CLEAR is the same gesture with a modifier.

**Found while testing it (a bug as old as the beat list): `Bank::resetBeat` never freed the fill slot of the beat it removed** (it looked the owner up after it had made the beat inactive, and owners are looked up among the active beats). Every CLEAR of a beat with a complex fill on the Layer Song page left that slot in use until the bank was cleared, and a layer that had lost enough of them could not make a new fill (they fell back to plain beats). The slot is freed first now; `test_beatlist` removes beats of random banks with fills and checks that no slot is left.

**Step 2 released in V1.22 (2026-12-06; not yet heard on the unit): the automation lanes** (`Automation.h`, `test_automation` with 1.8 million checks). Three lanes for each layer in each song part (bank), up to eight events each, an event being [start, end) in intervals: **DROP** (the layer's own notes are held back, as MUTE does: the sequencer does not trigger them, and what is ringing and the tails in the echo and the reverb run on; a pad still plays), **ECHO** and **REVERB** (the layer's echo or reverb send is opened fully, exactly what the S and R buttons of the controller do while held, through the same smoothed throw; in DUB mode only, as before). **Playing:** the sequencer's tick asks each layer's three lanes at the current point of the song (`autoActive`, a few compares) and sets `autoDrop` and `autoThrow`; the audio ORs the automation's throws with the held ones (`auto_throwsNow`). **Recording** (while REC runs and the song plays): a mute made by a performance gesture (MUTE + pad, the M buttons of the controller, the PERFORM page's pad, MUTE + ADD, MUTE + CLEAR: `layer_performMute`) opens a DROP event when it goes on and closes it when it goes off; a throw held on the S or R button of the controller opens and closes an ECHO or REVERB event (`auto_recordThrows`). A gesture held across the song end is cut there and goes on from the start in the bank then playing; when REC or the song stops what is held ends at the last point seen (`AutoRecorder`). A take is snapped to the QUANTIZE grid like a recorded note (a take shorter than a point lasts one point) and merges with the events it reaches. (The pad gestures EFFECT 1 + pad and REVERB + pad that item 49 decided on were never built; the throws exist on the controller only, so that is what is recorded.) **Editing, on the NOTE page** (the overview text of the top right gave way to two fields): **LANE** (NOTES, DROP, ECHO, REVERB) chooses what the editor edits; with a lane chosen **ADD** places an event of **LENGTH** (points of the grid, 1 to 64) at the cursor (one it reaches or touches becomes one with it; a ninth event says FULL), **ENC + CLEAR** removes the event under the cursor, **ADD + ENC + CLEAR** clears the lane, and **LENGTH** stretches or shortens the event under the cursor (where there is none it is the length ADD will place). The screen shows the three lanes under the velocity lane (red, yellow, green; the chosen one in a bright frame; the cursor triangle is magenta over an event) and the keys along the bottom. **File:** an `AUT` block after the `LPW` block of songs (empty lanes cost nothing: a song without automation adds 54 bytes; damaged blocks are ignored whole), counted in the autosave's CRC; whole-bank COPY and PASTE carry the lanes; NEW and songs without the block have none. **Not built:** undo for automation edits (CLEAR the lane and record again), moving an event, kits (automation belongs to the song), automation of anything else. **Size:** 8.5 KB of flash (the loops over every lane are kept out of line, the first version was 19 KB: the build unrolled them), 6 KB of RAM; the flash is 95 % full, about 43 KB left.

**Done when for the automation** (on the unit): in DUB mode with a pattern playing and REC on, holding S on the controller for a bar's second half makes a yellow block on the ECHO lane there and the next loop opens the send at that place by itself; MUTE + pad on and off makes a red block on the DROP lane and the next loop leaves the layer out there while its echo tails ring on; LANE, ADD, LENGTH and ENC + CLEAR place, stretch and remove events by hand; a saved and reloaded song brings them back; whole-bank COPY and PASTE carries them; the lanes of another song part are its own.

**Done when** (on the unit): turning CURSOR moves the triangle along the grid and shows the position; ADD places a note at the triangle (it turns magenta, the note appears, the fields show it); ENC + CURSOR slides the note along the grid; ENC + CLEAR removes it; with the song stopped a pad press adds a note and the cursor steps on; while playing, a yellow line runs along the screen; UNDO (MUTE + LEFT) takes each edit back; a bank full of notes says FULL.

**Review of steps 1 and 2 (2026-12-03, before the owner's test of the automation): ten findings, all fixed before the V1.22 release.** *Important:* (1) a gesture that began just before the song end was snapped with the note quantizer, which wraps the end to the start, so `[3150, 3200)` of a song of 3200 became the whole song: `autoSnapSpan` (`Automation.h`) snaps both ends without the wrap (a gesture released near the end ends at it, one pressed after the last grid point is that last point; a take shorter than a point lasts one point), with a test on 2 million random takes over every grid, strength and song length; (2) the recorder was told the press or the release before it had seen the song loop, so a release just after the loop (smaller than the start) was lost: `auto_recordSync` reads the song position once, lets the recorder settle the loop and uses the same position for the press or release (`test_automation`: the old order loses the take, the new one keeps both halves); (3) turning an EUCLID field in the moment the song part changed built the new part with the old part's settings: `euclid_step` first moves the page to the new part (`euclid_bankChanged`); (4) a stop or a reset left the automation's drops and throws latched (an echo throw could stay open in the next pre-count): `auto_releaseHeld` clears them, and the pre-count (which has no song position) neither records nor plays automation. *Smaller:* ENC + CLEAR on the NOTE page deleted the selected note even when the cursor stood on an empty point; it now deletes the note under the cursor (none, nothing); the LFO header left the % of the WIDTH text when the type changed from SQR to another (one character wider than the rate text); a kit without a CHN block (older firmware) no longer resets the channel strips (it has no say in them; a song without the block still starts every strip off); the lane swaps use `IrqGuard`; the automation's 6 KB (events, bank clipboard, recorder) live in the DTCM RAM (no DMA touches them; the DTCM has 42 KB free, RAM_D1 6 KB more); bank-PASTE's UNDO does not cover the Euclid settings or the automation lanes of the bank (they come with the paste, not with the undo). Flash after the fixes: 873,740 bytes (95.2 %).

### 76. Autopan (owner's request 2026-12-03: "introduce the autopan; is it possible right now with an LFO on the balance?")

**Answer to the question:** not as it was. A layer's LFOs sample the LFO once per hit and none of them was a pan; the master balance had no LFO at all. **Released in V1.22 (2026-12-06; not yet heard on the unit):** the pan follows an LFO continuously, as a filter does (backlog 69). **Where:** the layer's pan on the STAGE page (the fifth field, AUTOPAN: OFF, LFO 01 to 10; the stage picture follows the movement while the song plays), the master balance on the MIXER page (hold SHIFT and turn PAN, the same idiom as the LFOs on the filters; "LFO 03" in yellow under the field). **What it does:** `position = the set pan + 40 steps * (d - 0.5) * depth` (`apanPosition`, `AutoPan.h`), so the LFO page's RATE, TYPE (SQR with its WIDTH too), PHASE, INVERT and DEPTH are the autopan's, and the pan you set is the middle of the movement; at full depth around the centre it sweeps wall to wall. The LFO must be ACTIVE and the song playing (stopped: the set pan). **Sound:** a layer keeps its constant power law (`apanGains`: a cosf and a sinf for each layer that has an LFO, once per 32-sample block, at most twenty calls: a few thousand cycles of the 377,000 a block has at 520 MHz, an estimate of 1 to 2 % that has not been measured) and the gains are ramped linearly through the block by the router, so there are no steps and no zipper. The fastest LFO rate (1/8, eight cycles a bar, 150 ms a cycle at 200 BPM) moves the pan about 0.4 of the 40 steps in a block, so the sweep is smooth; it is slower than a tremolo, which an audio-rate LFO would give, and that this LFO cannot (a TREMOLO would need its own faster oscillator). The master balance uses the mixer's own two gains (the side the sound moves away from gets quieter, as with the knob; interpolated between the 41 steps of its table, `apanBalanceIndex`, which `test_autopan` compares with the table in `Global.h` row by row), slewed (a jump, as a square LFO gives, takes 15 ms) and ramped through the block; the block after the autopan stops ramps back to the set balance. Without an LFO the master path is the old one, unchanged. **File:** an `APN` block (15 bytes: marker, version, the LFO number of each layer and of the master) after the `AUT` block of songs, in the autosave's CRC; a song without it has no autopan; kits do not hold it (the pan is the song's). **Size:** 3.6 KB of flash (877,336 bytes in all, 4.4 % left), nothing in RAM that matters. **Tests:** `test_autopan` (8,000 checks: the position over every base, depth and LFO value, the gains against `Pan.h` at every whole step and constant power between them, the balance against the table, the slew, the block).

**Other effects (owner's question "does it make sense to look for another effect?")**: the effect library already has CHORUS, FLANGER, PHASER, COMPRESSOR, EXPANDER, OVERDRIVE, DISTORTION and BITCRUSHER next to the echo. What is missing for this kind of music is mostly in the reverb (item 77 below, built in V1.22) and, much smaller, a TREMOLO (the LFO on the level, continuous: the same machinery as the autopan, one more destination per layer) and a tape-style saturation. Not started.

**Done when** (on the unit): STAGE page, AUTOPAN LFO 01 with that LFO ACTIVE (SINE, 1 BAR, depth 100 %) and the song playing: the layer's bar on the stage sweeps from side to side and the sound with it, smoothly; a SQR LFO flips it from side to side without clicks; MIXER page, SHIFT + turn PAN picks an LFO and the whole mix sweeps (quieter on the side it leaves); stop: the pan and the balance return to what is set; a saved and reloaded song brings the assignments back.

### 77. Reverb types: ROOM, SPRING, SPACE (owner's request 2026-12-03: "not very satisfied with how the reverb sounds ... something more spacey, something more spring")

**Status: released in V1.22 (2026-12-06; not yet heard on the unit). Reworked in V1.26 (item 82): ROOM is no longer the Freeverb, SPRING's TWANG, DRIP and TONE ranges and SPACE's DRIFT changed; the table below is V1.22's.** The owner chose "WAV auditions first, then build the one I pick", heard six renders and answered (2026-12-03) "Yes, keep room as a type and create both spring and space with their own params". The REVERB page now has a TYPE: **ROOM** (the Freeverb the unit has always had, unchanged), **SPRING** and **SPACE**; each type keeps its own SIZE, DECAY, DAMPING and SURROUND and has its own extra settings.

**Why the old reverb sounds the way it does (measured, not guessed):** the original Freeverb layout, 8 parallel combs and 4 allpass filters with a mono input; the right channel is the left one delayed by 0 to 20 ms. Eight undisturbed echo loops have about 0.25 modes per Hz, so each rings at its own pitch (the horizontal streaks in the click response, a "boing" on a drum), and the two channels are one signal (no real width). Tail roughness (the spectral ripple of the tail, in dB; an even noise tail is about 5.6) is 11.9 and 15.0 dB for ROOM at its defaults and set big.

**Where and how it is used:** REVERB key, then the REVERB key again for **page 2** (a "2" shows next to the menu icon; the key once more is page 1). Page 2: the TYPE (first field) and the type's four extra settings, named by the type. Page 1 is as it always was, and SIZE, DECAY, DAMPING and SURROUND on it are the shown type's own (turning from ROOM to SPRING and back leaves the ROOM as it was set). ACTIVE, PREDELAY, DRY and WET belong to the reverb as a whole. A change of type fades the return out in 10 ms in the audio path, starts the new engine from silence at the bottom of the fade and fades back in: no click, no state shared between engines (`typeFade`, `Reverb::startEngine`).

| | ROOM | SPRING | SPACE |
|---|---|---|---|
| SIZE | the room | the springs' length (16 to 39 ms the shorter one, the other 1.176 times that: a dual-spring tank) | the lines' length (0.55 to 1 of the longest) |
| DECAY | the tail | the loop gain 0.78 to 0.97 | the reverb time 0.4 to 10 s |
| DAMPING | highs die sooner | the loop's loss 7 kHz to 1.5 kHz | how much sooner the highs die (1 to 0.08 of the lows' time) |
| SURROUND | the right channel delayed 0 to 20 ms (as before) | the width of the pair, 0 to 100 % | the width of the tail, 0 to 100 % |
| X1 | - | TWANG: the dispersion, the pitch of the chirp | DIFFUSE: the input diffusers |
| X2 | - | DRIP: the dispersion sections 24 to 96, the chirp's length | DRIFT: how far the lines are read away, 0 to 8 samples |
| X3 | - | CRACK: the soft clip of a hard hit | SPEED: the drift's rate 0.1 to 1.5 Hz |
| X4 | - | TONE: the transducer's high cut 2.5 to 8 kHz | - |
| defaults (size, decay, damping, surround; X) | 25, 50, 30, 5 | 45, 50, 30, 20; 50, 50, 30, 50 | 40, 65, 50, 20; 78, 50, 35 |

**SPRING** (`Global/SpringReverb.h`, `SpringPair`; Abel, Berners, Costello and Smith, AES 2006, and Valimaki, Parker and Abel, JAES 2010): two loops (one per channel: the two springs of a tank, so the stereo image is real) of a delay, a cascade of first-order dispersive allpass sections and a lowpass for the loss; the highs travel faster than the lows, so a click comes back as a chirp, again and again with less each time. The input goes through a band of 140 Hz to the TONE cut and a soft clip (CRACK). The two springs run in the same loop over the sections so the processor can overlap them; a section is computed as `y = a x + (1 - a^2) w, w' = x - a w` (the same filter as the textbook form, one multiply fewer in the dependent chain; `test_reverbtypes` checks both agree). The delays and the dispersion coefficient glide to a new value (a cubic read while the delay moves, 0.02 sample per sample; the coefficient 2e-5 per sample), so SIZE bends the tail like a stretched spring and TWANG retunes the chirp and neither clicks. **SPACE** (`Global/SpaceReverb.h`): four allpass diffusers (DIFFUSE), then 8 prime-length delay lines tied by an 8x8 Hadamard matrix (a fast Walsh-Hadamard transform, 24 additions), per-line absorption designed from the line length (Jot's method: DECAY at the lows, DAMPING for the highs), the lines read at positions that drift slowly (Catmull-Rom, rotating-phasor LFOs, so no fixed resonance rings), and left and right taken with different sign patterns of the same eight lines (a decorrelated tail). The new types' wet signal is scaled so that **at their defaults each is as loud as the ROOM at its own** (tail RMS 0.35 to 1.35 s after a click: SPRING x0.160, SPACE x0.0755, `reverbOutScale`, within 0.02 dB; `REVERB_CAL=1 test_reverbtypes` prints the calibration if a mapping changes).

**Measured on the PC** (`02 Software/tools/reverb_audition.cpp`, from `02 Software/tools`: `g++ -std=gnu++14 -O2 -I"../Drumboy-Pro-App-H723/Core/Library/Global" reverb_audition.cpp -o reverb_audition && ./reverb_audition OUTDIR`; it renders ROOM, SPRING and SPACE through the firmware's own mappings over a synthetic drum pattern at one tail loudness; `IR=1` also writes the click responses):

| | T60 | roughness | L/R correlation | cost on a PC vs ROOM |
|---|---|---|---|---|
| ROOM defaults, big | 0.86, 2.41 s | 11.9, 15.0 dB | -0.05 | 1.0x, 1.1x |
| SPRING defaults, long (size 75, decay 85) | 1.53, 3.96 s | (chirps by design) | 0.01, 0.02 | 8.0x, 8.9x |
| SPACE defaults, large (size 100, decay 85) | 2.83, 5.40 s | 7.5, 6.6 dB | -0.07, -0.06 | 9.6x, 9.3x |

`test_reverbtypes` (11,954 checks): the settings and the RVB block (every byte out of range refused), the mappings' ranges, memory sizes, the two section forms equal, the slews arrive, L/R correlation of the tail |r| < 0.35 (SPRING 0.025, SPACE -0.074), level against ROOM within 1.5 dB, T60 rises with DECAY, no click in a sweep or a jump of any setting (the sample-to-sample jump of a moving setting is at most 6.9 times the steady one's 4.5 against a threshold of 8.5), and stability at all 256 combinations of extremes plus a 40 s tail decay (peak 0.38).

**File:** an `RVB` block (29 bytes: marker, version 1, the type, then ROOM's, SPRING's and SPACE's eight bytes each: size, decay, damping, surround, X1 to X4) after the `APN` block of songs and after the `LPW` block of kits, in the autosave's CRC. The body's bytes 167 to 174 keep the ROOM's settings so older firmware reads the ROOM as it was; a file without the block (older firmware, a script) is the ROOM of its body and the other types' defaults; a block cut short or with a value out of range is ignored whole. A song or kit load starts from the defaults of all three types (`reverb_beginLoad`) and applies the block (`reverb_endLoad`).

**Size:** flash 895,868 bytes of the 917,504 limit (**21.6 KB, 2.4 %, left**; the first build was 25 KB bigger because the mappings were inlined in seven places: now `DSPNOINLINE`). RAM: one pool of 20,350 floats (81 KB, in the DTCM with the rest of the reverb) holds whichever engine runs (the room's combs, or the springs' two loops, or the space's lines): the DTCM has **13 KB free** (`.dtcm` 117,504 bytes of the 130,816 below the crash record; the pool is 28 KB bigger than the room's own 53 KB of buffers that it replaces). RAM_D1 is unchanged. The change of type clears 81 KB in the audio interrupt (about 20 to 40 microseconds of the block's 726).

**CPU on the unit: not measured.** Two estimates disagree by a factor of two, so the first test is the CPU bar: from the operations per sample (SPRING: 24 to 96 sections x 2 springs x 4 operations; SPACE: 8 cubic reads, 4 diffusers, the transform, 8 absorption filters) about 6 % of the processor for SPACE and 6 to 14 % for SPRING (more DRIP, more load); from the PC ratios above and the room's estimated 1.3 % about twice that. Sound quality first: if the bar says too much, room is found elsewhere (the springs interleaved already, the data cache is on, a specialised build for heavy use), not by thinning the algorithm.

**Done when** (on the unit): REVERB, then REVERB again: page 2 shows TYPE ROOM; turning it gives SPRING (TWANG, DRIP, CRACK, TONE named) and SPACE (DIFFUSE, DRIFT, SPEED; the fourth field blank); the sound changes with a short dip and no click; on page 1 SIZE, DECAY, DAMPING and SURROUND change that type's sound only and coming back to ROOM finds its old settings; a snare through SPRING comes back as a "boing" with a long drip, through SPACE as a wide, slowly moving tail; the SURROUND field at 0 makes both mono; a saved song and a saved kit bring the type and all three sets back; a song saved before V1.22 loads with the ROOM as it was; the CPU bar with SPRING at DRIP 100 and SPACE at DECAY 100 is below the point where the audio breaks up (note both numbers).

### 78. The manufacturer's V1.10 brought into our firmware (plan of 2026-12-06)

**Owner's decision (2026-12-06):** stay on our firmware and bring into it everything worth having from Randomwaves' V1.10 (source on github.com/Randomwaves/drumboy-pro, commits 324bf45 and c4b4dc2 of 2026-12-04), keeping all our features. Their synth layers are a separate project for later. A firmware choice at boot (bootloader) is wanted later, see the end of this item.

**What their V1.10 is:** a rewrite of the same base (audio in its own file, `ControllerAudio.cpp`, in the ITCM; a `common/` library shared with their Synthgirl Pro; page tables `MenuPages.h`; a hardware-free panel renderer with a PC preview), file format 2 (finer value tables; their firmware converts the SD card's songs and kits at its first start), synth layers, and fixes of sound faults that our firmware still has because we come from the same code. Their files and ours are not interchangeable; their update file `Drumboy_Pro_Fw_01_10.bin` has the same name as our old V1.10.

**Sound faults we share (checked in our code):**
- Master output: `softKneeClip` from 0.667 (-3.5 dBFS) on every sample, so every peak above -3.5 dBFS loses level and gains harmonics; LIMITER only scales that clip ([8](#8-limiter-setting-does-nothing)); MUTE cuts at once (a click). Theirs: a limiter with one block of look-ahead (0.7 ms), 80 ms release, ceiling -10 to 0 dB, then a hard clamp just under full scale as a safety net; MUTE fades over 5 ms.
- Filter 1 and 2: the coefficients jump at each change (`designAt`, from the encoder, the jog wheel of [68](#68-nanokontrol-studio-on-the-dub-mixer-v120-owners-request-2026-11-21) up to 8 steps a click, the LFO pass of [69](#69-lfos-on-the-filters-v121-owners-request-2026-11-22-start-with-more-destinations-for-lfos)): a sweep steps audibly (zipper), a TYPE or SLOPE change clicks. Theirs: a TPT state-variable filter (the same response as the RBJ biquad), cutoff glided in octaves (10 ms, at most 0.15 octave a block), Q glided, coefficients ramped inside the block, TYPE / SLOPE changes crossfaded, DRIVE glided.
- Line-in: the DC blocker's pole 0.995 is a high-pass at about 35 Hz, not the 5 Hz its comment and [64](#64-check-of-the-dub-reverb-and-the-line-in-2026-11-20) say (the input loses its bass); a fixed one-pole low-pass at about 7 kHz; MUTE and LI-VOL change in a step. Theirs: 0.99929 (5 Hz), MUTE fade, volume ramp (they keep the 7 kHz low-pass).
- Pitched samples: linear interpolation and no anti-aliasing, with PITCH up to +24 semitones (x 4): pitched-up samples alias and pitched-down ones lose treble. Theirs: 4-point Hermite up to x 1 and a band-limited windowed sinc (Kaiser, 6 zero crossings) above x 1 (their PITCH stops at x 2).
- Reverb: PREDELAY and DAMPING jump when turned. Theirs: a LOW CUT (high-pass on the reverb's input, glided), PREDELAY crossfaded between the old and the new tap (20 ms), DAMPING glided (30 ms).

**Sprints** (each one a release; the owner tests on the unit before the next starts):

1. **V1.23 "Clean sound"** (started 2026-12-06): Filter 1 and 2 click-free (glided cutoff and Q, ramped coefficients, crossfaded TYPE / SLOPE, glided DRIVE; the same response at rest, so the curve on the FILTER page stays exact); the master limiter and the MUTE fade; the line-in's high-pass at 5 Hz, MUTE fade and volume ramps; REVERB LOW CUT for ROOM, SPRING and SPACE, PREDELAY crossfade, DAMPING glide.
   **Done 2026-12-06, test build V1.23 (waiting for the owner's test on the unit):**
   - Filter 1 and 2 (`FilterGlide.h`, `test_filterglide`): the TPT filter has the FILTER page's curve at rest (largest difference 0.0002 against the exact response; the V1.22 float biquad was up to 7 % off its own curve at 25 Hz); a cutoff jump leaves 62 dB less click energy above 10 kHz than V1.22, a TYPE / SLOPE change 58 dB less; DRIVE glides. The TYPE change no longer dips to the dry signal.
   - Master (`MasterOut.h`, `test_masterout`): the look-ahead limiter replaces the soft clip. A sine at -0.9 dBFS now passes untouched (V1.22: 0.72 % distortion); a steady sine at +2.9 dB comes out at the ceiling with no measurable distortion (V1.22: 12.4 %); nothing leaves above the LIMITER ceiling; MUTE fades in 5 ms both ways. 0.7 ms more latency. Mixes that peaked between -3.5 and 0 dBFS now sound as mixed (a little louder than V1.22, which bent them).
   - Line-in: the high-pass at 5 Hz (pole 0.99929), MUTE fade, LI-VOL ramp.
   - Reverb (`ReverbInput.h`, `test_reverbinput`): LOW CUT on REVERB page 2 (the sixth field, for every type; OFF, 20 Hz to 1 kHz; a 12 dB high-pass on the reverb's input only, glided 20 ms, OFF <-> on faded 10 ms; saved in songs and kits in a new RVX block after the RVB block, so V1.22 still opens the files); PREDELAY and the ROOM's SURROUND crossfade between the old and the new delay (20 ms, S-curve; 107 dB less click than a jump of the read position; until V1.22 the reverb faded out and back over about a second, and a turn during any reverb fade was ignored); the ROOM's comb feedback (SIZE, DECAY) and DAMPING glide (30 ms).
   - **OUT TONE and IN TONE** (owner's decision 2026-12-06: "a setting for both"; `OutputTone.h`, `GlidePass.h`, `test_outputtone`): the master's fixed 12 dB low-pass at 8.5 kHz and the line-in's fixed one-pole (-3 dB at 8 kHz; the code's comment said 7 kHz) become the fifth and sixth fields of the I/O page: 8.5 (8) / 10 / 12 / 14 / 16 / 18 kHz / OFF. The first value is the old filter (tested on noise against the V1.22 code: differences of 6e-5 and 3e-7), so a unit sounds as before until they are changed. Settings of the unit, not of the song: bytes 24 and 25 of `System/Preset/System.rwp` (older files keep the old filters). A change glides (20 ms), OFF <-> on fades (10 ms); the master pair runs as a TPT section with the old biquad's response.
   - Flash: 903,356 bytes of 917,504 (13.8 KB left; V1.22 had 21.6 KB).
2. **V1.24 "Samples in high quality":** room in the flash first (13.8 KB left at V1.23; the LFO wave tables, 64 KB, can be computed at start-up with the same values, a host test compares them; the metronome clicks, 88 KB, are the other big block), then the sample read: Hermite up to x 1, band-limited above (up to x 4 and in stereo, so up to about 52 taps a sample: the CPU bar decides; if room is needed, the audio code goes into the ITCM as theirs does, never a cheaper read).
   **Done 2026-12-07, test build V1.24 (waiting for the owner's test on the unit):**
   - **Channel strip without clicks** (`ChannelStrip.h`, `test_channelstrip`, 218 checks; found when V1.23 was reviewed: the per-layer strip still had the biquads that Filter 1 and 2 lost in V1.23, redesigned at once at every change from the page, an LFO or the automation): FILTER (with its HIGH PASS), the EQ band and BASS MONO now use the glided TPT filters of `FilterGlide.h` (cutoff in octaves 10 ms, Q 15 ms, coefficients ramped through the block, TYPE / SLOPE crossfaded) and a state-variable EQ band (Simper's form, the same response as the RBJ bell and shelves; gain, frequency and Q glided, a TYPE change crossfaded). At rest each is closer to its exact design than the V1.23 biquads were (FILTER 0.008 dB against 0.18, EQ 0.002 against 0.03, BASS MONO 0.0002 against 0.014), so the chain page's pictures stay exact. The click peak above 10 kHz of a move, against V1.23: CUTOFF steps 105 dB less, TYPE / SLOPE 86 dB, FILTER and HIGH PASS on / off 96 dB, the EQ's gain, frequency, type or switch 51 dB, BASS MONO 88 dB. A block switched on or off fades (the strip keeps running until a fade-out has ended; a block switched on after the strip was fully off fades in); DRIVE, WIDTH and SPREAD are ramped through the block.
   - **Flash** (`LfoWave.h`, `test_lfowave`): SINE, TRI, SAW and SQR are worked out from their formulas, entry for entry the floats of the old tables (the test compares every row's fingerprint, with margins that keep the device's `sin()` and fast maths on the same floats); the SINE is filled into a RAM table at start-up (12.8 KB), RANDOM stays a table. 51 KB of flash back. The metronome clicks (88 KB) stay: a lossless packing would put a decoder in the audio path, and the room is not needed now (sprint 4 looks again).
   - **Pitched samples** (`SampleRead.h`, `test_sampleread`, 19 checks): a sample read at another PITCH (and PITCH 0 backwards, PING, PONG between frames) goes through a windowed sinc (Kaiser, beta 8) with 8 zero crossings each side, its cut-off at 0.95 of the lower Nyquist (the sample's, or the new one when it is read faster), up to x 4, the same weights for both channels of a stereo sample and normalised (a constant stays constant). PITCH 0 forward still copies the frames, and x 1 on a frame gives the frames themselves. The read position is a double (`BeatPlayData::counter` and `increment`): 30 s into a sample a float resolved an eighth of a frame (error 8e-4 on a 100 Hz sine), a double 4e-6. Measured against the V1.23 straight-line read: what would fold back below 15 kHz is 84 to 88 dB down (V1.23: 0 to -5 dB, i.e. full-level aliases), the pass band is flat within 0.026 dB up to 0.7 of the lower Nyquist, the top keeps its level (17.6 kHz at x 1: -0.7 dB, V1.23 -6.2; 12 kHz at x 1.5: -0.95, V1.23 -2.4), and pitched down there are no images (a 15 kHz partial read at x 0.5: its image -84 dB, V1.23 -11.7; the partial itself -0.02 dB, V1.23 -2.6). **Two changes from the plan, both for the sound (owner's rule):** 8 zero crossings, not the manufacturer's 6 (an alias landing at 15 kHz -83 dB instead of -59, the top -0.7 dB at 0.8 of the Nyquist instead of -1.4, for a third more taps), and the sinc below x 1 too, not their Hermite (Hermite leaves the image of a 15 kHz partial read at x 0.5 only 16 dB down and loses 1.6 dB of it). The kernel is a 9.3 KB table worked out at start-up; one pass per output sample works out each weight (integer-stepped distances, no bound checks) and applies it to both channels; taps beyond the sample's first or last frame hold that frame.
   - **CPU (estimated from the instruction count, not measured):** a pitched stereo layer costs about 250 cycles per output sample near x 1 (18 taps) and about 750 at x 4 (68 taps), so about 2 % of the audio block per pitched layer, up to 6.5 % at +24 (V1.23's straight line: about 0.2 %). Layers at PITCH 0 cost what they did. The worst case, ten stereo layers at +24 playing at once, would take about 65 % for the read alone: the CPU bar on the unit decides. If the room runs short, the plan is code in the ITCM and then precomputed octaves of each sample (read at most at x 2 with half the taps), not a shorter kernel.
   - Memory: flash 861,588 bytes of 917,504 (55.9 KB left; V1.23 had 13.8 KB); RAM_D1 42.5 KB free (the SINE table 12.8 KB, the kernel 9.3 KB); DTCM 6.2 KB free (unchanged).
   - **Added 2026-12-08: the SD card speed test**, step 1 of [79](#79-stems-each-layer-recorded-on-its-own-during-a-live-take-owners-idea-2026-12-08) (moved here from sprint 3 at the owner's request; a diagnostic that changes nothing else). The I/O page's seventh field, SD TEST; how it is built and what it measures is under 79. Flash 873,184 bytes with it (44.3 KB left); RAM_D1 unchanged apart from 288 bytes of results (the 32 KB piece buffer is in the D2 SRAM, unused until now).
3. **V1.25 "Groove":** SWING and SWING GRID (8ths or 16ths) for the whole song, applied at play time so the stored notes do not move (their `swingInterval` / `unswingInterval`; they tried swing per layer and removed it), closing [18](#18-swing--shuffle-lxr); LOOP START and LOOP END in bars (how they combine with the chain of [15](#15-song-mode-chain-the-banks) is a decision for the owner); a start from the middle sends Song Position Pointer and Continue to MIDI OUT; HUMANIZE per layer (a random delay of 0 to 25 ms, never early) and PROB per layer next to CHANCE per note; the shown tempo in slave mode steadied (1 s smoothing and a 0.075 BPM hysteresis; theirs flickered with a Roland T-8 at 2 PPQN). (The SD card speed test planned for this build went into V1.24.)
   **Done 2026-12-15, in the V1.25 test build (the owner: "move on with next sprint"; waiting for the test on the unit):** everything hardware-free is in `Groove.h` (`test_groove`, 3752 checks).
   - **GROOVE, the RHYTHM page's second page:** tap RHYTHM again on the RHYTHM page (and again to go back). Fields: SWING, SWING GRID, LOOP START, LOOP END, LAYER, HUMANIZE.
   - **SWING** 50 (straight) to 75 % with **SWING GRID** 8TH or 16TH, for the whole song, at play time: the stored notes do not move, so it can be turned while playing and every value comes back. Each pair of grid steps starts at a bar line; the off-beat moves late by (SWING - 50) / 50 of a step, and everything between follows in proportion, so the hits of a fill and a NUDGEd beat swing with it and never change order (their `swingInterval` / `unswingInterval`). A hit recorded on a swung off-beat is stored on the straight grid (rounded down, so the same pass does not play it again) and then quantized as before. Closes [18](#18-swing--shuffle-lxr).
   - **LOOP START and LOOP END** in bars (1 to BAR; LOOP END at the last bar follows BAR when it changes). Play loops over them; PLAY or RECORD from a position outside starts at LOOP START; the play line is dim outside the loop; a STOP or RESET armed on SONG stops at LOOP END, one armed on a BAR or MEASURE past it at LOOP END too. A hit rounded up to LOOP END is stored at LOOP START. **My choice, for the owner to confirm:** in song mode a pass of the loop counts as one loop of the bank (the chain moves on at LOOP END), and the trig conditions count passes of the loop.
   - **MIDI OUT start:** with the transport out on, a start anywhere but the song's start is moved to the nearest 16th and sends Song Position Pointer and Continue (until V1.24 a Start, so a slave began at its first bar while the Drumboy played from the middle); from the start, Start as before. RESET still sends Stop and position 0. The sync output's pulses come from the 24 PPQN clock timer, not the play position, so a LOOP START on a bar line keeps them in phase.
   - **HUMANIZE** per layer, 0 to 100 % of 25 ms: each hit the sequencer plays comes a random 0 to that much late (never early), after the layer's TIMING. It is shortened when needed so the note has started before the layer's next hit (a layer holds one note in waiting), so a fast fill stays in order. Pads and incoming MIDI notes are not delayed. The LAYER field picks the layer (it starts on the selected one; its name shows under the number). **Choices for the owner to confirm:** saved with the song (it is about the playing), not the kit, and it works with STYLE on or off.
   - **PROB per layer** was there already (INST page 1, eighth field, with STYLE on), next to CHANCE per note on the NOTE page; nothing to add.
   - **Tempo in slave mode:** the shown whole BPM is the measured tempo smoothed over about a second; it moves only once the smoothed value is 0.075 BPM past the half-way point (a jump of more than 1 BPM shows at once), so a source at 129.5 no longer flips TEMPO between 129 and 130 every beat. With the MIDI clock the sequencer follows the clock as before; the display, the delays and the LFO rates take the steadied BPM. **With SYNC IN the timers now run at the measured tempo with its fraction**, every pulse (V1.24 ran them at the whole BPM: a master at 129.5 drifted about half a beat a minute, a bit less while the display flipped). The timers' period takes effect at the next update (auto-reload preload, `main.cpp`), so changing it on each pulse is safe.
   - **File:** a GRV block of 18 bytes after the RVX block (`GRV`, version 1, SWING, GRID, LOOP START, LOOP END, ten HUMANIZE), part of the autosave checksum. V1.24 opens these songs (it stops reading before the block); a song without the block plays straight over the whole song. NEW resets it.
   - **Faults found and fixed on the way** (all in the sequencer's play loop, `interruptPlay`):
     1. A hit played only on its exact tick. When two hits of a layer fell on one tick (NUDGE), or an edit, a NUDGE or a SWING change put the layer's next hit just behind the play position, the layer stayed silent until the loop came round. Now a hit plays when its time has come and no more than 32 ticks ago (a tick late instead of never); a hit far behind (two NUDGEd beats that crossed) is passed over and the layer goes on. After its last hit a layer now waits for the loop (`Bank::playPassDone`) instead of pointing at its first beat as if it were still due.
     2. With a layer's FILL off, the play pointer could be put on a fill beat without a playable hit when PLAY started mid-song or a beat was added, and the layer was silent until the loop came round.
     3. The channel strip's ENV started again only for a note that faded out a sounding one: a note on a silent layer (most hits of a sparse part, and every hit after TIMING on one) played with the envelope where the last note left it, possibly almost closed. Every note starts it now.
     4. A note delayed by TIMING (and now HUMANIZE) was copied over a note still sounding, a click; it now fades that note (50 samples), as a note played at once always did.
     5. A pad or MIDI note recorded just before the loop's end and quantized to its start sounded twice: the pad, then the sequencer a few ms later at the start (a flam; the manufacturer's code does it too). The next pass now passes over it once.
   - **Memory:** flash 892,548 bytes of 917,504 (25.0 KB left; sprint 3 took 4.4 KB). RAM under 100 bytes more, DTCM unchanged. No audio code changed apart from where a delayed note starts (point 4).
4. **V1.26 "Metronome":** MODE (OFF, RECORD, ALWAYS), PRECOUNT 1, 2 or 4 bars (ours is on or off, one bar), ACCENT on the first beat, RATE, PITCH (Hermite), a REVERB send; the metronome view (count-in and one bar of clicks).
5. **V1.27 "Modulation":** LFO SHAPE (a phase warp of every wave; our pulse WIDTH of [74](#74-lfo-pulse-width-owners-request-2026-12-02-for-the-lfo-type-pulse-i-want-to-be-able-to-edit-the-length-o) stays), JITTER (a random offset per hit and per cycle), continuous LFOs on LEVEL and PITCH (today held from the hit), ENV on Filter 1 and 2 (an envelope follower that moves the cutoff up to 3 octaves: an auto-wah for the dub filter).
6. **V1.28 "Views":** the REVERB tail of each type (0 to 3 s, down to -60 dB), the EFFECT views by type, SYNC (four lanes of pulses: SYNC IN and OUT, MIDI IN and OUT), RHYTHM (one bar with the grid, the swing and the loop), the MIXER's transfer curve with the limiter, ABOUT (firmware, bootloader and hardware versions, the I/O settings). Views that belong to an earlier sprint are built there.
   **Built early, test build V1.25 (2026-12-14; the owner: "hay que hacer screens para el delay y los reverbs", then "vamos con los screens", heard in DUB mode):** the REVERB view and the DELAY view. The other EFFECT types, SYNC, RHYTHM, the MIXER curve and ABOUT stay in this sprint.
   - **REVERB view** (`FxView.h` the numbers, `FxScreens.h` the drawing, `test_fxview`): while the REVERB page is open the lane area shows the current type's tail as level over time down to -60 dB: the lows (250 Hz, cyan, filled) and the highs (4 kHz, magenta), PREDELAY as a yellow dotted line, and for SPRING a white tick at each round trip of the spring. The time scale is 3, 6 or 12 s, whichever fits the tail. The line above gives how long each band takes to fall 60 dB ("NO END" when DECAY holds it), PREDELAY, LOW CUT, WET and "+12 DB DUB" in DUB mode. The numbers come from the engines' own coefficients (ROOM's comb feedback and damping; the spring's loop, its allpass chain's group delay and loss filter; SPACE's per-line gains). The test runs the real engines on noise and measures each band's fall time through narrow band filters: every one is within 25 % of the picture, most within 16 %.
   - **DELAY view**, on EFFECT 1 or 2 with TYPE DELAY: the hit and each repeat as bars over the beats (lows cyan, highs magenta inside, a beat grid), up to 16 repeats or 16 beats, ending at the first repeat under -60 dB. The title names the time as a note and in ms at the song's tempo ("DELAY 1/2: AN 8TH, 250 MS AT 120 BPM"). The line below shows FEEDBACK (with BOOST), DAMPING, LEVEL (100 DUB when the desk sets it), WET, DRY (OFF in DUB) and PING-PONG. The test runs the firmware's delay loop on tone bursts: every repeat is within 0.5 dB of its bar.
   - **Live meters** on both views: IN (what enters the effect) and OUT (its wet return, with DUB's +12 dB). Peaks are in dBFS, measured in the audio interrupt (two compares per sample; the sound does not change), falling 24 dB/s with a 1.5 s hold, yellow above -6 and red at 0. They answer "the reverbs are hard to hear": they show whether the reverb gets signal and what comes back.
   - **Found while building it:** TIME 1/4 is a 16th note. The delay is 60/tempo x TIME seconds, with TIME a fraction of a beat, so 1/8 = a 32nd, 1/2 = an 8th, 1/1 = a quarter. The view says so in words; whether the names become note values is for sprint 7 ("delay times as note values").
   - **Numbers that were blank on the unit:** newlib-nano has no float printf, so every `%f` printed nothing. That hit the channel strip's Hz, Q, ms, dB and ratio values, the CHAIN page's summary lines, the chain views' DRIVE gain and TIME captions, and the LFO rate in kHz. All of them now go through `fixedText` (`FixedText.h`, `test_fixedtext`), which gives the same text as printf for 4,000 values at 0 to 3 decimals; the test also scans the firmware sources and fails on any float conversion. Linking printf's float support instead would cost about 9 KB of flash plus heap.
   - **Crash diagnostic:** a stall inside `HAL_Delay` now records the function that called it (crash report of 2026-12-14 below), and the stall address follows a `#` (the `@` was blank: the font has none).
   - **The jog wheel reworked (added to the V1.25 test build the same day; the owner: "el jog wheel no funciona bien con el filtro, revísalo").** The wheel had not been tried on the unit since V1.22. Three faults found in the code:
     1. The encoding was assumed, never read on the unit: 1..63 one click one way, 65..127 the other. If the Studio's wheel sends a running count (the KONTROL Editor's continuous mode, 0..127, stopping at the ends), the cutoff went the wrong way whenever the count stood above 64. Now `JogDecoder` (`MidiCc.h`, in the receive interrupt) works out the encoding from the messages: relative (two's complement or sign and magnitude, the size counting as the speed), offset (64 + n) or a count (the difference). Values only a count sends (0, 64, 16..48, 80..112) prove a count; a repeated value or a jump of 40 or more proves a relative wheel; three small steps the same way are taken as a count while nothing is known yet. A message moves nothing until the encoding is known (the second or third of a turn). The DUB desk's monitor shows what was found (`CC 86 = 1 REL`).
     2. A click was one step of the FREQ table (10 Hz apart to 1 kHz, 100 Hz apart to 10 kHz, 1 kHz above), up to 8 steps when fast: one click was an octave at 10 Hz, 1/50 of an octave at 990 Hz and 1/7 at 1 kHz (x 8: more than an octave). Now a click is 1/24 octave (x 2, 4, 8 when faster, as before): 24 slow clicks an octave anywhere, bottom to top in 33 fast clicks. The cutoff is kept in Hz between the table's steps (`Filter::fineHz`, cleared by every other change of FREQ through `filter_setFrequency`); the page shows and the song saves the nearest step (a song reloaded snaps to it). The LFO's centre and the FILTER page's curve marker use it too.
     3. With Filter 1 off the wheel only moved the number. Unchanged (switching the filter on by itself would surprise), but the monitor says `F1 OFF`.
     The speed thresholds are still the first guess (the wheel's clicks per turn are unknown): to tune on the unit. `test_midicc` 1188 checks (every encoding, switching between them, the even steps, the nearest step). Flash +2 KB (888,128 bytes in all, 29.4 KB left); RAM -1 KB (the per-controller up / down counters went).
   - Flash 886,116 bytes of 917,504 (31.4 KB left; the views take 12.9 KB, kept small by compiling their drawing code for size). RAM: under 100 bytes for the meters. The only audio code added reads levels.
7. **V1.29 "Effects":** each effect type next to theirs (anti-aliased OVERDRIVE, delay times as note values, finer rates, click-free changes); only what sounds better.
8. **V1.30 "Stems"** (brought forward 2026-12-16: built next, as V1.26; sprints 4 to 7 follow as V1.27 to V1.30): [79](#79-stems-each-layer-recorded-on-its-own-during-a-live-take-owners-idea-2026-12-08) steps 2 to 5: the recorder, the non-blocking card writer, the page, bar-aligned takes, and (if chosen) the per-layer filter copies. Needs the SD test's results and the owner's four decisions first.
   - **Built 2026-12-16 as the V1.26 test build** (status under 79). Flash 909,640 bytes of 917,504 (7.7 KB left) after cold main-loop code was compiled for size; RAM_D1 about 34 KB free. Package `Drumboy_Pro_Fw_01_26.bin`, 909,676 bytes, sha256 6555faf5…f9b3.
9. **V1.31 "Convolution":** [80](#80-convolution-reverb-impulse-response-files-owners-idea-2026-12-09), a fourth reverb TYPE, IR, that plays an impulse response file. Step 1 (the convolution engine with a host test, then a PROFILE build with a fixed 2 s response and a heavy song) decides the longest response and mono or true stereo; the owner's decisions under 80 come before the page.

**Tests on the unit, queued (2026-12-08):**
- **V1.23** (sprint 1): Filter 1 and 2 swept with the encoder, the jog wheel and an LFO without steps; TYPE and SLOPE changed while playing without clicks; DRIVE glides. LIMITER sets the ceiling, loud mixes stay clean, MUTE fades. Line-in: the bass is back, MUTE and LI-VOL without clicks. Reverb: LOW CUT, PREDELAY and SURROUND without the old fade-out, SIZE, DECAY and DAMPING glide. OUT TONE and IN TONE: the first value sounds as before, the others open the top. Old songs sound as before apart from these.
- **V1.24** (sprint 2): the channel strip's CUTOFF, TYPE, SLOPE, EQ and BASS MONO moved and switched while playing, no clicks; the five LFO types sound and look as before; pitched samples (a hat or cymbal at +12 and +24: no metallic tones; at -12 and -24: brighter, not gritty; a stereo sample; REVERSE, PING, PONG with START and END; a pitch LFO; RESOLUTION with PITCH). **The CPU bar:** a normal song, then several stereo layers at +24 at once (the figure decides whether the read needs the ITCM). **SD TEST** (I/O page, seventh field) once per card in use, with a song playing (master, not slaved to MIDI or sync: the main loop is held for the three minutes); a photo of the result screen or `System/SdTest.log` back to us.
- **V1.25** (test build of 2026-12-14, the views): the REVERB page with each TYPE (ROOM, SPRING, SPACE): the picture follows SIZE, DECAY, DAMPING, PREDELAY, LOW CUT and WET as they turn, and shows "+12 DB DUB" in DUB mode. The IN and OUT meters while playing, with the reverb set the way it sounded too low (a photo: the meters show whether it gets signal and what comes back). EFFECT 1 or 2 on DELAY: the repeats follow TIME, FEEDBACK, BOOST, DAMPING, the tempo, PING-PONG and DUB. The channel strip and CHAIN pages now show their numbers. The jog wheel on the dub filter (Filter 1 ACTIVE): the monitor's encoding after a turn, the right direction both ways, a slow turn fine and even, a flick across the range; if it misbehaves, a photo of the monitor while turning slowly each way. The CPU bar on these pages (a view redraws only when a setting changes; the meters every 40 ms). Any new CRASH 7: a photo (the address now follows `#`) and the last line of `System/Crash.log`.
- **V1.25 Groove** (added 2026-12-15 to the same test build): RHYTHM tapped twice opens GROOVE. SWING turned from 50 to 75 while a beat with 16ths plays, then GRID 8TH (only the 8th off-beats move); fills and NUDGEd beats swing along and keep their order; hits recorded on a swung off-beat land on the grid and play swung. LOOP START 2 and LOOP END 3 on a 4-bar song: PLAY from the top starts at bar 2, the line is dim outside, STOP on SONG stops at the end of bar 3, recording right before the loop end lands at LOOP START without a double hit; in song mode, when the chain moves on (at LOOP END) and whether that is wanted. With a MIDI slave (a DAW or the T-8) and transport out on: PLAY from bar 2 starts the slave at bar 2, PLAY from the top as before. HUMANIZE on a hat at 50 and 100 % (loose, never ahead; a fast fill stays in order; pads not delayed). TEMPO as a MIDI clock slave and on SYNC IN (the T-8 at 2 PPQN) with a source at a fractional tempo: steady, and on SYNC IN no drift against the master over a few minutes. A song saved with these settings loads them back; an older song plays straight. ENV on a layer with TIMING: every hit opens the envelope.
- **V1.26 Stems** (test build of 2026-12-16): I/O page, STEMS field: turning it changes WHAT; hold ADD and turn: RECORD STEMS?, ADD. The screen shows MAKING FILE x OF n (a few seconds each on a FAT32 card; no restart, the keys answer between files), then ARMED; PLAY: it starts on the first bar (not in a precount). Record two or three minutes in DUB mode with several layers, jogging the dub filter and with the reverb and the echo up; the CPU bar while recording (a photo) and whether any note came late or any click was heard. Stop with a turn of STEMS and ADD: it ends on the next bar, FINISHING, then SAVED. On a computer: `Stems/T001_...` holds one file per layer plus ECHO, FX2 (if on), REVERB and MIX, all the same length, 32-bit float; in Loopy Pro or a DAW, every file from bar 1 together sounds like MIX (with the master volume and the limiter only on MIX). Also: STOP the song during a take (it ends after the tail); a take started and stopped before PLAY (CANCELLED, nothing left on the card); power off during a take, then on: the screen says the last take was cut off and its files play up to the last few seconds; MIX ONLY on a long take. With PLAYED and more than about ten streams on the generic card: whether the screen warns and whether it ends with CARD FELL BEHIND. Any CRASH: a photo and the last line of `System/Crash.log`.
- **Results so far (owner, 2026-12-14, V1.24 on the unit):** the filters, the LIMITER and the reverbs work and sound good ("ha mejorado un poco quizás la calidad del audio"). CPU bar a little over 50 % (the worst block of each quarter second) with the DUB desk, LFOs on the filters' cutoff and a lot of pan movement. One watchdog restart on the DUB page (crash report of 2026-12-14 below). More results to come.
- **Owner, 2026-12-16:** no details of the crash (which key, which page). The reverbs sounded low in DUB mode with a lot of WET; whether the "!" lit is not known: to look at with the V1.25 REVERB view's IN and OUT meters.
- **SD TEST, first card (owner's photo, 2026-12-14):** `MID 00 SDU1 REV 1.0 2022/04 15.6 GB SDHC CLASS 6` (MID 00: a maker without a registered ID, a generic card), a song playing (audio peak 49.2 % before the test).

  | clock | write MB/s | longest | >20 ms | >100 ms | >250 ms | read MB/s | audio peak | dropouts | result |
  |---|---|---|---|---|---|---|---|---|---|
  | 3.75 MHz | 1.33 | 69 ms | 2048 | 0 | 0 | 1.62 | 49.6 % | 0 | OK |
  | 8 MHz | 2.38 | 138 ms | 143 | 2 | 0 | 3.37 | 49.6 % | 0 | OK |
  | 12 MHz | 2.98 | 53 ms | 117 | 0 | 0 | 4.78 | 49.6 % | 0 | OK |
  | 24 MHz | 4.10 | 58 ms | 97 | 0 | 0 | 8.24 | 49.7 % | 0 | OK |

  No driver error and no wrong word at any clock (64 MB written and read back at each), no dropout, the audio load unchanged by the card traffic. At 24 MHz the reads are 5.1 times faster than today's 3.75 MHz and the writes 3.1 times; the writes are limited by the card (class 6), the reads come closer to the bus (12 MB/s at 24 MHz). For the stems ([79](#79-stems-each-layer-recorded-on-its-own-during-a-live-take-owners-idea-2026-12-08)) this card gives about 4 MB/s: eleven stereo stems in float at most with no margin, the full set (4.0 MB/s in 24-bit, 5.3 in float) does not fit; the longest write (58 ms) is well inside a 1 s ring. A branded U3 / V30 card is to be tested next.
- **Owner, 2026-12-14:** "hay que hacer screens para el delay y los reverbs" (the views of sprint 6, asked for now) and "vuelven a sonar bajos, cuesta que se oigan" (the reverbs are hard to hear again). Checked in the code: from V1.21 to V1.24 the reverb's own gains did not change (the input is the mid signal (L+R)/2 as before, the combs' 0.015, WET, the +12 dB return in DUB mode of backlog 70). What changed around it: V1.23 replaced the master soft clip (which flattened the dry drum peaks above -3.5 dBFS and so left the tails relatively louder) by the look-ahead limiter, which lowers the whole mix for about 80 ms after each peak over the ceiling, the moment a reverb tail starts; and in CHAIN mode the return never had the +12 dB (a hit comes back at about -11 dB at WET 100 %). Asked: DUB or CHAIN, which type and WET, whether the "!" lights (the mix at the limiter).


**Later, separate projects:** the synth (the owner's own project); a firmware choice at boot. The boot choice is possible: the flash holds one application (our 875 KB of the 896 KB area), so choosing means the bootloader flashes the chosen file from the SD card (a list of the files in `System/Firmware`, an encoder to pick, about 10 to 20 s per switch), not an instant switch. It needs a new bootloader: their V2.00 source (same update file format, picks the highest version, an archive folder, a job file against interrupted writes) is a good base. Installing a bootloader is done once with an ST-Link on the main board's SWD header J3 (SWDIO, SWCLK); writing it from the application is possible but a power cut during those seconds leaves the unit dead until an ST-Link is used.

**Rules for all sprints:** the owner's sound rule (no cheaper DSP unless it sounds the same), every change hardware-free where possible with a host test, songs and kits from V1.22 load unchanged, flash and DTCM checked in each build.

### 79. Stems: each layer recorded on its own during a live take (owner's idea 2026-12-08)

**Owner's idea:** record a performance as stems, one file per layer plus the effects and the mix, all the same length and starting on the same sample, to load them together into Loopy Pro or any other sequencer and treat them separately, instead of recording only the stereo output.

**Today:** nothing records audio; the stereo output is the only way out. USB-C is power only (no USB audio), so the stems go to the SD card and reach the iPad or the computer with the card.

**What a stem holds (the routing decides).** The layers are mixed into shared modules (EQ, Filter 1 and 2, FX 1 and 2, the reverb; `Routing.h`), so a layer's stem cannot carry its share of those modules unless each module runs once per layer, which the reverb alone (6 to 14 % of the processor per instance) rules out. Proposal:
- **L01 to L10:** each layer as it enters the routing (sample, generator, channel strip, LEVEL, PAN, mutes and the DUB desk's throws): stereo, so it lands in Loopy as it was heard. A layer that never played in the take gives no file.
- **Returns:** the output of each module that reaches the master (in DUB mode the bus with the dub filter, the echo, Effect 2 and the reverb; in the serial chain the end of the chain), the line-in, the hiss bed; the metronome only if asked.
- **MIX:** the master output as heard (after OUT TONE, the limiter and the volume), as a reference and a safety copy.
- Where the layers go straight to the master and the modules are sends, layers + returns add up to the mix before the master stage. Where a layer passes through a module in series (the serial chain, the DUB bus through EQ and the dub filter), its stem is the sound before that module, and the processed sound is in the module's return. **Option:** EQ, Filter 1 and Filter 2 are linear while DRIVE is 0, so a copy of them per layer, with the very coefficients and glides of the shared ones, would give layer stems that include the dub filter's sweeps and still add up exactly to the bus (estimated 5 to 10 % of the processor for ten layers, only while recording; with DRIVE on it is close, not exact).

**Format:** WAV, 44.1 kHz. 32-bit float is the default proposal (owner's sound rule: a stem is taken before the limiter, so a loud layer can pass 0 dBFS, which float keeps and 24-bit would clip); 24-bit PCM as the lighter choice. Folder `Stems/T001_120BPM/` with `L03_SNARE.wav`, `REVERB.wav`, `MIX.wav`.

**The limit is the SD card's speed.** SDMMC2 runs at 3.75 MHz (kernel clock 240 MHz from PLL2, `ClockDiv` 32 in `sdmmc.c`, kept by `HAL_SD_ConfigWideBusOperation`), a 4-bit bus: at most 1.9 MB/s, in practice less. One stereo stem is 353 KB/s in float (265 KB/s in 24-bit); ten layers, four returns and the mix are 5.3 MB/s (4.0 MB/s). So:
- **Step 1, measure and speed up the card** (also faster sample loads): `ClockDiv` 5 gives 24 MHz, the default-speed limit (25 MHz), 12 MB/s on the bus; a write test on the unit (64 MB, MB/s and the longest stall, on the owner's cards) and the CRC error count decide the clock. The vendor's 32 looks conservative, but the board has to show it is clean at the higher clock (backlog 56 and 62: the driver already handles errors and bounds a transfer to 0.8 s).
- If the card cannot keep up: fewer stems per take (a choice of layers), or mono layers recorded mono before their pan (half the data, panned in Loopy).

**Memory.** A card pauses now and then for up to a few hundred milliseconds (wear levelling, its own housekeeping), so the audio interrupt writes into a ring buffer and the SD side empties it: about 1 s of the take, 4 to 5 MB, taken from the free part of the sample pool (14.4 MB of SDRAM; a drum kit uses far less). A take refuses to start, with a message, when too little is free. No internal RAM needed. Filling the ring costs well under 1 % of the processor (about 1000 values per 32-sample block).

**Writing without stalling the unit.** Pad and MIDI notes are triggered from the main loop ([44](#44-notes-triggered-outside-the-main-loop-draw-budget)), so a write that waits 40 ms would delay notes during the take. Proposal: before the take, each stem file is preallocated as one contiguous run of clusters for the take's longest length (a setting: 5, 10, 20 minutes; the free space is checked; a few seconds of ARMING); during the take a state machine writes raw sector runs (32 KB per stem in turn, multi-block DMA, cache cleaned before each DMA as `sd_diskio.c` does) and never waits: the main loop only starts a transfer and checks it on its next pass; at STOP each file is cut to its length and its WAV header written. A power cut during a take leaves the files at their preallocated length; the next start finds the take's marker file and cuts them to what was written.

**Start and stop in time:** armed, the take starts at the next bar (or with PLAY) and stops at the end of the bar in which REC is pressed again (or after a set number of bars), so the files loop exactly in Loopy Pro; the tempo is in the folder's name. Slaved to Loopy's MIDI clock the bars follow its tempo.

**Scheduled (2026-12-08):** step 1 in the V1.24 test build (moved forward from V1.25 the same day at the owner's request), steps 2 to 5 as sprint 8 (V1.30); the four decisions below are needed before sprint 8 starts.

**The SD speed test (step 1):** a SD TEST field (with a confirmation) that writes `System/SdTest.tmp`, 64 MB (refused with less than 80 MB free), at each card clock in turn, 3.75 MHz (today), 8, 12 and 24 MHz (`ClockDiv` 32, 15, 10, 5): written in 32 KB pieces, as the recorder would, the average MB/s, the longest single write and how many took over 20, 100 and 250 ms; read back: MB/s, and every byte compared with the pattern written (a counter), to catch silent corruption (backlog 56); the driver's errors (CRC, timeouts). A clock with any error ends the test there. Run with a song playing, so the CPU bar and the ears show whether the card traffic disturbs the audio. The results go on the screen and into `System/SdTest.log`, one line per clock with the card's identity (maker, name, size and speed class from its CID, CSD and status). The file is deleted at the end and the clock goes back to 3.75 MHz: the clock for normal use changes only after the results, as its own decision. The watchdog is fed throughout. About 1 to 4 minutes per card.

**Step 1 built (2026-12-08, V1.24 test build; waiting for the owner's results):** `SdTest.h` (the clocks, the pattern, the statistics, the card and log texts) and `SdTestScreens.h` (the screen), host test `test_sdtest` (9091 checks: the pattern finds a changed bit, another clock's data and a piece in the wrong place; the slow-write counts; the texts; eleven screens inside the lane area with no overlaps; the updates during the test drawn over the last values give the same picture as one drawn from nothing). On the unit:
- **Where:** the I/O page's seventh field, SD TEST (data START, RUNNING, DONE or FAILED). Its knob (the seventh) or UP / DOWN asks "START THE SD TEST?": ADD starts, CLEAR cancels. While the field is selected the lanes show the test's screen: before a test what it does, during it the table filling in and a progress bar, after it the results.
- **How:** `Controller::sdTest_run` holds the main loop for the test, as a long sample load does: the audio, the sequencer and its LEDs run on in their interrupts; the keys and MIDI input wait (so: as master, not slaved to MIDI clock or sync); the watchdog is fed after every piece (stage 20 in a crash record). It stops the sample preview, deletes a `System/SdTest.tmp` left by a test cut short, checks the free space (80 MB), reads the card's CID and capacity (kept by the driver) and its SD status (ACMD13, the 64-byte read the driver also makes at every start: speed class, UHS grade, video class), measures the audio load for one second with nothing on the card, then for each clock: the divider written into `SDMMC2->CLKCR` between transfers (`hsd2.Init.ClockDiv` stays 32, so a card initialised again after an error comes back at 3.75 MHz), the file created and written in 32 KB pieces through FatFs as files are written today (clusters allocated as it goes, the FAT written along the way; the directory entry is written after the first piece so a file left by a failed write is still deleted whole), each `f_write` timed alone with the cycle counter (the fill of the pattern and the screen are outside the timing; the close is added to the throughput), then read back in 32 KB pieces, each timed, every word compared. Four times a second it takes the audio load meter (the worst block, kept per clock, and the CPU bar keeps moving), counts I2S underruns (the dropouts) and redraws the row and the progress without clearing (no flicker). The first clock with any error (a write or read that failed or timed out, or a word that differs) ends it: the clock goes back to 3.75 MHz, a card the driver gave up on is initialised again as the main loop does, the file is deleted, one line per clock tested is appended to `System/SdTest.log` and the screen shows the outcome.
- **Memory:** the 32 KB piece is in the D2 SRAM (`.RAM_D2`, 32 KB, unused until now; the SDMMC2 DMA reaches it, cleaned and invalidated by the driver as any buffer). The file object is the sample preview's (`previewFile`), free while the test runs. 288 bytes of results in RAM_D1. Flash about 11.6 KB.
- **What comes back:** a photo of the screen or `System/SdTest.log`. The line, e.g. `V1.24 SANDISK SN64G REV 8.0 2021/03 63.9 GB SDXC CLASS 10 U3 V30 | MID 03 OEM SD | SONG PLAYING | 8 MHZ | WRITE 3.61 MB/S LONGEST 41 MS >20MS 4 >100MS 1 >250MS 0 | READ 3.90 MB/S LONGEST 9 MS | DRIVER ERRORS 0 BAD WORDS 0 | AUDIO PEAK 61.2% BEFORE 59.8% UNDERRUNS 0 | OK` (MB = 1,000,000 bytes; the 64 MB file is 64 MiB). The serial number is not logged.
- **Differences from the plan above:** the speed class comes from the SD status (the CSD has none); the card's maker is named for the common IDs (Panasonic, Toshiba, SanDisk, Samsung, ADATA, Phison, Lexar, Silicon Power, Kingston, Transcend, Sony; others as MID xx). Found on the way: `sd.freeSpace` and `sd.totalSpace` are 16-bit MiB and wrap on cards over 64 GiB (FAT32 allows it); the test works out its own free space. Not changed here.

**Steps:** (1) the SD speed test, then the clock; (2) `StemRecorder.h`, hardware-free: the ring, the block layout, WAV headers, bar-aligned start and stop, with a host test that writes WAV files and checks lengths, alignment and that layers + returns add up to the mix in a send patch; (3) the raw-sector writer, preallocation, cutting at STOP and recovery after a power cut; (4) the page: REC STEMS (OFF, ARM), WHAT (ALL, PLAYED LAYERS, MIX ONLY), FORMAT, LENGTH; while recording a status line `REC 01:23 15 STEMS BUF 12%` and a red LED; (5) the per-layer filter copies, if chosen.

**Decisions for the owner:** what a layer's stem holds (before the shared modules, or with EQ and the filters per layer); 32-bit float or 24-bit; mono layers in stereo with their pan or mono before it; start and stop on bars or free.

**Decided 2026-12-16** (the owner took every recommendation, then "vamos a por ello": the stems are built next, as V1.26, ahead of sprints 4 to 7 of [78](#78-the-manufacturers-v110-brought-into-our-firmware-plan-of-2026-12-06)):
1. A layer's stem has its own copy of EQ, Filter 1 and Filter 2 with the shared modules' settings and glides (the dub filter's sweeps included), so layers + returns add up to the mix (exactly with DRIVE 0). The copies run only while recording.
2. 32-bit float WAV.
3. Layers in stereo as heard (pan, width, autopan, stereo samples).
4. Start and stop on bars.

**The card clock, decided 2026-12-16** (the owner: "vamos con tu recomendación para la SD, diría que sí"): 24 MHz for normal use from V1.26 (`hsd2.Init.ClockDiv` 5, set in `sdmmc.c`'s user section; samples load up to five times faster). A transfer that fails or times out brings the card up again one clock lower (12, 8, then 3.75 MHz; `sd_diskio.c`, counted in `SdClockStepDowns`); a card put in again starts at 24 MHz. The SD TEST goes back to the clock in use after its run.

**Done when** (on the unit): a 5-minute take of ten layers in DUB mode, jogging the dub filter, has no audio drop, no late notes, files that line up in Loopy Pro and, in a send patch, layers + returns that add up to the mix.

**Status: built in V1.26 (test builds of 2026-12-16 and, with the STEMS page, 2026-12-17), not yet tested on the unit.** Hardware-free cores `StemSplit.h` (`test_stemsplit`: layers + returns add up to the mix in every patch, CHAIN and DUB) and `StemRecorder.h` / `StemScreens.h` (`test_stemrecorder`: rings, chunks, WAV headers, bar start and stop, the tail, the marker, the screens on a pixel buffer); the firmware side is `Controller/ControllerStems.cpp`.
- **The page (first form):** the I/O page's eighth field, STEMS, shows the take's state and time; turning it, or UP / DOWN on it, opens the STEMS page (below). While it is selected the lanes show the plan (the files, MB/s needed against what the card wrote in its SD TEST, the longest take), then the take (time, the rings' fill, the folder) and the outcome.
- **The STEMS page (2026-12-17, the owner: "sí" to the proposal):** the I/O key tapped again on the I/O page (as RHYTHM and GROOVE), "2" in the header; tapped once more, back. Five fields:
  - **REC:** OFF, or the take's state and time in red. Turned up: RECORD STEMS? (ADD confirms, CLEAR cancels); turned either way while a take is armed or running: STOP THE STEMS?.
  - **WHAT:** PLAYED (loaded layers and generator layers, the line-in if it is heard, the click if on, the returns of the effects that are on, the hiss if on, and the mix), ALL (17 streams), MIX ONLY, CUSTOM. CUSTOM starts from the set chosen before it.
  - **LENGTH:** 5, 10, 20, 30 or 60 minutes (default 60): the files' length, so a short take is made faster and needs less free space; still capped by the free space (64 MB kept free).
  - **STREAM:** one of the 17 streams (L01 to L10 with the layer's sound under the number, LINE IN, CLICK, FX 1 or ECHO, FX 2, REVERB, HISS, MIX); a frame marks it on the screen. **IN:** YES or NO, whether CUSTOM records it (turned on PLAYED, ALL or MIX ONLY, it switches to CUSTOM from that set). With CUSTOM and no take, a pad puts its layer in or out (the pad does not play there). A CUSTOM with no stream refuses to start with a message; the MIX can be left out.
  - WHAT, LENGTH and IN are fixed while the files are made, the take runs and the files are finished; STREAM moves.
  - **The screen:** title, the plan line (WHAT, files, the longest take, the format) and the card's need, then all 17 streams in two columns: the name (white when recorded, gray when not), a meter (green, yellow above -6 dBFS, red from 0, -60 to +6 dBFS, falling 6 dB per look, 4 per second) and the take's loudest in dB (red above 0: a stem is taken before the limiter, so float keeps it). The meters live while a take is armed or recorded (the copies run only then); the numbers stay after it. Below: the take's line and bar, the last take and the help.
  - **On every page:** during a take the monitor's MEM row (top right) shows `REC 01:23` in red, or ARMED, PREPARING, SAVING in yellow, with the rings' fill as its bar (green, yellow from 50 %, red from 80 %); MEM comes back when the take ends.
  - Not saved: WHAT, LENGTH and CUSTOM start as PLAYED, 60 and empty at power-on.
  - Built as the other full-area screens: `StemRecorder.h` (`stemStreamsFor` with the CUSTOM set, the meter's dB, fall and width, `stemRecText`) and `StemScreens.h`, `test_stemrecorder` (56,115 checks: CUSTOM, the page with every cursor position, names and levels; the meters and the cursor drawn over themselves give the same picture as one drawn new; only characters the font has). Firmware: `stem_pageStep`, `stem_padToggle`, `io_togglePage`, `lcd_drawIoPage2`, `stem_monitorRow` in `ControllerStems.cpp`; the meters are each stream's peak per block in the audio interrupt (`stem_meter`, a few hundred compares per block, only while armed or recording).
- **The take:** the files are made first, one per pass of the main loop (`f_expand`: full length, one unbroken run of clusters, so a chunk's sector is known without FatFs; up to 60 minutes or what the free space holds with 64 MB kept free, at least 5), then the take is ARMED and starts on the next bar with the song playing (not during a precount). STOP ends it on the next bar; the song stopping ends it after the tail (0.5 s under -80 dBFS, at most 10 s). Each file is then cut to the length recorded and gets its header (`Stems/T001_120BPM/L03_SNARE.WAV`, `ECHO.WAV` for FX 1 in DUB mode, `MIX.WAV`). Outcomes: SAVED, REACHED ITS LENGTH, CARD FELL BEHIND (a ring filled), CARD FAILED, CANCELLED (nothing recorded, nothing left on the card), CUT OFF BY A RESTART.
- **The audio side:** `stem_blockStart` before `routeBlock` (whether the block is recorded, the routing snapshot, what each module does to one source), the effects' inputs kept around `routeBlock`'s module lambda, then `stem_blockSplit` runs each recorded source through its own copies of EQ, F1 and F2 (the shared modules' coefficients and glides of the block, `glideFollow` for a start or a TYPE / SLOPE change) and the effects' dry shares to the master; FX1, FX2 and REVERB returns are what each gave beyond the dry share of its input. The MIX is what the output plays (after volume, OUT TONE and the limiter, one block late for its look-ahead). A copy at rest with a silent input is skipped. The copies run while ARMED too, so they have the real modules' history when the take starts.
- **The card:** the rings (up to 1 MB = 3 s per stream, in chunks of 32 to 256 KB) are at the top of the sample pool in the SDRAM; samples loaded during a take use the rest, the pool is not compacted until the take ends. The 1 ms SysTick (`stemPump`, weak in `stm32h7xx_it.c`) writes the next chunk by DMA straight to its sectors (`SD_RawWriteStart` / `SD_RawWritePoll` in `sd_diskio.c`, cache cleaned first) and never waits; the main loop's FatFs calls let a chunk in flight end first (`SdMainBusy`). `Stems/REC.TXT` (the take's folder, files and frames safely on the card) is rewritten every 4 s; at start-up a marker left behind finishes the files to that length. On FAT32 the FAT walk of `f_expand`, `f_truncate` and `f_unlink` on an hour's file takes seconds: while the stems' file work runs (`SdLongCall`) each sector read or written feeds the watchdog (stage 21, `WD_STAGE_STEMS`).
- **Cost:** about 8 KB of RAM_D1 (the copies' states and the work buffers; about 34 KB left), the rings in the SDRAM. Flash: the stems take 24.6 KB, the page about 5 KB more; to fit them the stems' file and screen code, cold main-loop functions (start-up, song and kit load and save, encoder steps, the LCD's start-up) and the largest view drawings (GLOBAL page data, SONG, LFO, PERFORM, NOTE and EUCLID views, redrawn at most every 80 ms at the LCD bus's pace) are compiled for size (`CTRL_COLD`, `STEMSMALL`, as FvSmall): none of them is on the audio path. 9.8 KB of flash left (907,728 of 917,504 bytes). A `const` table in a header is copied into every file that reads it: the page's field headers are local strings, because reading `kEncoderFuncDataLibrary` (4.8 KB) from `ControllerStems.cpp` overflowed the flash. Processor: nothing while no take is armed; while armed or recording, each sounding source with active EQ or filters runs its own copy, estimated up to 30 % more in DUB mode with ten sounding layers and both filters on (to be measured on the unit: the CPU bar while recording). The copies are the full-quality modules, nothing is thinned out.
- **Limits:** PLAYED and CUSTOM are decided when the files are made: a layer loaded or an effect turned on during the take is in the MIX only (use ALL to have everything). With DRIVE above 0 on a filter the layers' sum is close to the bus, not exact. The owner's card (generic SDHC class 6) wrote about 4 MB/s at 24 MHz: one stream is 0.35 MB/s, so up to about ten streams; more ends the take with CARD FELL BEHIND (the page warns in yellow or red against the SD TEST's figure). The SD TEST and a take exclude each other.

### 80. Convolution reverb: impulse response files (owner's idea 2026-12-09)

**Owner's idea:** "¿Crees que sería posible meter un reverb de convolución? Es decir, con unos archivos de impulse response." A reverb that plays the sound of a real space or device recorded as an impulse response (IR): a hall, a church, a plate, a spring tank, a classic unit, as a WAV file on the card. Queued the same day "después de los otros temas abiertos" (sprint 9, after the stems).

**Possible, with limits (analysis of 2026-12-09; nothing measured on the unit yet).**
- **Method:** the direct convolution is out (a 2 s IR is 88,200 multiplications per output sample and channel, about 30 times the whole processor). The standard way is a **non-uniform partitioned FFT convolution** (Gardner 1995; Garcia, AES 2002): the start of the IR in small pieces, so nothing is added to the unit's own block of 32 samples, the rest in pieces that grow as the IR goes on. A layout for 2.2 s: 16 pieces of 32 samples, 14 of 256, 14 of 2048 and 4 of 16384 (each size starts where the ones before give its larger FFT the time it needs). The FFTs of the two large sizes are spread over the blocks in slices, in an interrupt below the audio's priority, so no audio block carries a large FFT whole.
- **Processor (estimate):** about 1,400 floating-point operations per output sample for a 2 s IR, mono in and stereo out (a stereo IR's left and right), 62 million a second: **6 to 12 % of the processor** depending on how well the loops use the FPU's multiply-add and how much the SDRAM stalls them. **True stereo** (four responses: left to left, left to right, right to left, right to right) is about twice that. For comparison the SPACE reverb was estimated at about 6 %.
- **Memory:** float32 spectra of the IR and of the input history, about **1.1 MB per second of IR** (mono in, stereo out; 2.1 MB for true stereo). No internal RAM is that big: it comes from the **sample pool** in the SDRAM (14.4 MB; a 2 s IR with its buffers about 2.4 MB, 17 %; a drum kit usually uses far less than the whole pool), with a message when too little is free. The first level's arrays (about 13 KB, read every block) go in internal RAM.
- **SDRAM traffic:** about 35 to 50 MB/s while it plays, on the same bus as the samples' reads. The measurement shows whether ten pitched stereo layers and the IR together still leave room (the data cache helps the samples; the IR streams through).
- **The FFT:** the firmware has none and the repo has no CMSIS-DSP: our own real FFT in float32 (about 5 to 8 KB of flash), the twiddle tables computed at start (the 16384-point one in the SDRAM). Flash for the whole item about 10 to 15 KB; V1.24 has 44.3 KB left and sprints 3 to 8 take some, so the room is checked when sprint 9 starts (and found elsewhere if short, as sprint 2 found 51 KB).
- **The IR file:** a WAV, mono or stereo (four channels for true stereo, if chosen), 16, 24 or 32 bits, any sample rate (converted to 44.1 kHz with the band-limited reader of `SampleRead.h`), in a folder of its own on the card. Loading (read, convert, level, fade, the spectra) is estimated well under half a second, done in the main loop as a sample load is, with the watchdog fed; the reverb is silent during it. A file longer than the longest IR allowed is cut with a fade at its end, never refused.
- **Level:** each IR is scaled by its energy so that a hit sounds as loud through it as through ROOM at its defaults, as the other types are (`ReverbTypes.h`).

**How it would fit in:** a fourth TYPE, **IR**, on REVERB page 2, with the file list (the encoder chooses, the name shows, the file loads when chosen). PREDELAY and LOW CUT work as for every type (`ReverbInput.h`). On page 1 the four settings reshape the IR when it is prepared (the playing cost does not change): **SIZE** stretches or shrinks it (0.5 to 1.5 times its length, resampled: a smaller or larger room), **DECAY** a fade that shortens the tail (it cannot be longer than the file), **DAMPING** makes the highs die sooner along the tail (each piece's spectrum filtered a little more than the one before), **SURROUND** the width of the stereo output (mid and side). While a knob turns the old sound plays on; a short moment after the last turn the IR is prepared again and the new one comes in with a crossfade (the details, and whether the crossfade's double cost fits, are part of step 1). The song and the kit keep the IR's **file name** (as a sample's, in the `RVB` block with a new version; older firmware reads the ROOM); a missing file shows an alert and the reverb falls back to ROOM until it is found.

**Sound rule:** float32 throughout (no float16 spectra to save memory, no IR shortened behind the owner's back), the engine checked against the direct convolution, no latency beyond the unit's block. What a convolution cannot do is said plainly: the room stands still (no movement like SPACE's DRIFT), the tail cannot be longer than the file, no freeze.

**Scheduled (2026-12-09):** sprint 9 (V1.31), after the stems (sprint 8); step 1 is a measurement and changes nothing in the sound.

**Steps:**
1. `Convolver.h`, hardware-free: the real FFT, the partitioned convolution with its levels and the slices of the large FFTs, the IR's preparation (rate conversion, level, SIZE, DECAY, DAMPING, the spectra). Host test: against the direct convolution on noise and on clicks (the difference far below the 24-bit floor), an impulse in gives the IR out at sample 0 of the block, the slices never take more than their share of a block, a change of IR crossfades without a click. PC renders through it of a few free IRs (with a licence that allows it) and of the unit's own beats, for the owner to hear before the unit.
2. A PROFILE test build: a fixed 2 s IR computed at start (decaying noise; no file needed) as the reverb, with a heavy song: the CPU bar, the dropouts, the samples' voices with the SDRAM busy, the preparation time. It decides the longest IR and mono or true stereo.
3. TYPE IR: the file list and load, the four settings, the file block, the missing-file alert, a view of the IR (its envelope over time on the lanes, as sprint 6's reverb tail view); `docs/drumkit-specs.md` gets the IR file rules and `check_drumkit.py` checks them.

**Decisions for the owner (before step 3; step 2's figures first):** the longest IR (1, 2 or 3 s, or more with the cost written down) and that its memory comes from the sample pool; a stereo IR's two channels (mono in, stereo out) or true stereo (twice the cost); where the IR files live (one folder for all, or next to the kits); whether SIZE, DECAY and DAMPING reshape the IR as proposed or the IR plays only as recorded.

**Done when** (on the unit): a 2 s stereo IR loads in under half a second; a click through the reverb, recorded, gives back the file's IR; a heavy song plays with it without a dropout and within the agreed share of the processor; the IR's name is saved with the song and found again when it loads.

### Crash report 2026-12-14: `CRASH 7 S03 P18 @27D86` (V1.24 test build, photo from the owner)

- Decoded: a watchdog restart (the main loop did not finish a pass for 6 s), stage 3 (a full-area view being drawn, `lcd_updateLaneView`), page 0x18 (the DUB mixer, the MIXER key's second page). The gap before the address on the screen is the `@`, which the 7x9 font does not have (to fix: a letter the font has).
- In the V1.24 build (`9f052ec`, the elf checked against the package) 0x08027D86 is inside `HAL_GetTick`. Every path from `lcd_updateLaneView` on that page reads the tick once (the 80 ms redraw limit, `viewDrawnMs`, the MIDI controller's 3 s monitor); none waits on it. So the loop was not caught in a wait: it was still moving but got almost no processor time, which only interrupts above it can cause. A hang inside an interrupt would have stopped the SysTick capture too (then the screen shows `L` and the load, not an address). First suspect: the audio interrupt close to 100 % (V1.24's band-limited read of pitched samples, the CPU bar test of the list above, plus the reverb and the effects); an interrupt storm (an input firing continuously) is the other.
- (In the V1.22 and V1.23 builds the same address is in `HAL_DMA_Start_IT`, which the view never calls: so the unit was on V1.24, as asked.)
- The owner's CPU bar in a heavy DUB session the same day: a little over 50 %. If the restart came in that kind of session the audio was far from 100 %, and the interrupts the bar does not measure (the sequencer's timers, MIDI, the keys and LEDs) come first.
- Asked of the owner: the last line of `System/Crash.log` (it holds the version, the caller `bfar=` and the load as last shown `sp=`, in tenths of a percent), what was playing (pitched layers and how far, reverb type, effects), whether there were dropouts or crackles before, what the CPU bar showed, and whether it repeats.
- If the load confirms it: the read is made cheaper without changing its sound (the sound rule: the kernel tables and hot loops in faster memory, fewer SDRAM misses), and whether an overload should ever restart the unit is a decision for the owner.
- **Second restart the same evening: `CRASH 7 S18 P15 @27DAA`** (stage 18, the MIDI controller's handler; page 0x15, EUCLID). The owner: "ya sé qué es: pulsar una tecla varias veces seguidas". 0x08027DAA is the compare in `HAL_Delay`'s wait loop (`while ((HAL_GetTick() - start) < wait)`), and 0x08027D86 of the first restart is inside `HAL_GetTick`, which that same loop calls: **both restarts were caught in a `HAL_Delay` wait, so the audio-overload suspect above is dropped.** Neither stage's code reaches `HAL_Delay` (checked on the call graph of the V1.24 elf, rebuilt with `-g`, identical binary), and no interrupt handler does: the likely reading is a chain of waits in one pass of the main loop, started by the repeated key, that went past the watchdog's 6 s, the restart catching the loop just after the chain, a few milliseconds into stage 3 or 18 (the capture is taken every 50 ms). The waits a key can reach: the one-second result alerts of `file_saveAction`, `file_loadAction`, `file_clearAction`, `drumkit_loadAction`, `drumkit_saveAction`, `drumkit_clearAction` (`HAL_Delay(1000)`, not feeding the watchdog), the line-in power-up (`Dac::enableLineIn`, 150 to 450 ms), the I2C3 reset of `keyboard_read` (1 ms, and it leaves I2C3 reset without initialising it again). `Crash.log`'s `lr` will only say `HAL_Delay` (the loop's own call); `mmfar` (the stack address) gives the depth, which tells the callers apart.
- Asked of the owner: which key, on which page, how many presses and how fast; whether the screen froze for a few seconds before the restart while the sound went on.
- **Corrected on 2026-12-16 (next report):** both addresses were start-up's own `HAL_Delay(100)` in `Controller::initialize`, not the stall's; the reading above (a chain of waits started by the key) and dropping the audio suspect rested on them. The stages and pages were real.
- **Done in the V1.25 test build:** `HAL_Delay` (weak in the HAL) is replaced by a copy in `stm32h7xx_it.c` that notes its caller while it waits. A stall caught in it records that caller as the pc and the wait loop as `lr`, so the screen's address names the function that waited. Still to do once that name is known: the key's path without blocking waits (alerts timed by the main loop, or the watchdog fed while they show).

### Crash report 2026-12-16: `CRASH 7 S18 P0F #9EE86` (V1.25 Groove test build, photo from the owner)

- **The owner:** "I was playing a layer in the pads, recording a pattern, so I was kicking several times, and in one moment it crashed."
- **Decoded:** a watchdog restart in stage 18 (the MIDI controller's handler `midi_serviceCc` and the automation recorder's tick `auto_recordTick`), page 0x0F (instrument page 1, the pads).
- **The address was not the stall's.** In the V1.25 build (`de1d878`, its app.bin crc 3b6edb7e matches the package) 0x0809EE86 is the return from `HAL_Delay(100)` at the end of `Controller::initialize`, after `HAL_UART_Receive_IT`: a start-up wait.
- **Why: a fault of the stall detector, since it was built.** SysTick looked at the main loop's pass count from the first tick after a reset. After a watchdog restart the count left in RAM is stale and nonzero, so:
  - the first tick saw it change (against the detector's initial value) and cleared the record of the real stall;
  - start-up then lasts more than 4 s (logo, SD scan), which looked like a loop standing still, so the record filled with start-up's last wait;
  - `crash_report` read that record.
  
  So every `#` or `@` address of a `CRASH 7` was start-up's: `@27D86` and `@27DAA` of V1.24 were the same `HAL_Delay(100)` of that build, and the reading of the 2026-12-14 report is withdrawn. The stage, the page and the load (`sp=` in `System/Crash.log`, as last shown) were always right.
- **What the stages say so far:** three of the five watchdog restarts were in the MIDI controller's handler:
  - V1.21's stage 15, which held that handler then;
  - V1.24's `S18 P15`;
  - this one.
  
  The other two were V1.17's `S02 P0F L13` (screen) and V1.24's `S03 P18` (a view). Stage 18 itself has no wait or unbounded loop (read again today: the CC table, the throws, the jog wheel, the monitor, the recorder's tick and `auto_addEvent` are all bounded). So either something below it blocks, or an interrupt never ends while the loop happens to be there. That second case could not be seen: SysTick has the lowest priority, so a stuck interrupt stops it too.
- **Fixed in the test build of 2026-12-16 (still V1.25; `CrashRecord.h`, `stm32h7xx_it.c`, `test_crash` 48 checks):**
  - **The watch starts after start-up.** It is armed (`StallArmed`) in `watchdog_start`, once `crash_report` has read the last record and zeroed the pass count. The record of a stall now survives the restart.
  - **A second sampler in the audio interrupt** (DMA1 stream 2, the highest priority, every block), with time counted in processor cycles because the HAL's clock stops when SysTick is starved:
    - it interrupts anything, so it names an interrupt that never ends or keeps firing: the screen shows `I` before the address instead of `#`, and `cfsr=` in the log holds its exception number (16 + IRQ), the sampler (`cfsr` bits 16-23: 1 SysTick, 2 audio) and the share of its looks during the stall that found an interrupt (bits 24-31, percent);
    - it names an interrupt only when most of its looks during the stall found one: a short interrupt that happened to be running is not named when the main loop is stuck, and the main loop's place is not named when an interrupt keeps firing. The SysTick, which only ever sees the main loop, leaves the audio interrupt's record alone;
    - it notes the audio load while the loop stood still (`hfsr=`, tenths of a percent). At 99 % or more the screen says `LOV`, because then the audio starved the loop and the address is a bystander.
  - Both samplers write the record inside a short `cpsid` section.
  - The cost is a few dozen cycles per audio block. The sound does not change.
  - Not covered: a hang with interrupts off, or in an interrupt of the top preemption level (the SD card, the audio itself, the long-key timer TIM14, FMC, BDMA, I2C4), shows no address (`L` and the load, as before). That too narrows it down.
- **The owner's `System/Crash.log` (2026-12-16), the five watchdog restarts so far:**

  | Build | Stage, page | Loop passes | CPU bar as last shown | Stall address (start-up's) |
  |---|---|---|---|---|
  | V1.17 | S02 P0F | 219,303,059 | 13.7 % | - |
  | V1.21 | S15 P16 | 7,834,528 | 24.4 % | - |
  | V1.24 | S03 P18 | 313,699,115 | 46.5 % | 08027D86, sp 2404FED8 |
  | V1.24 | S18 P15 | 58,833,893 | 55.2 % | 08027DAA, sp 2404FED8 |
  | V1.25 | S18 P0F | 190,155,338 | 17.7 % | 0809EE86, sp 2404FED0 |

  - The stall's stack pointer was 0x130 bytes below the top of the stack in all three: start-up's depth, not the loop's. That confirms the fault above.
  - The loads were well under 100 %, so no overload by the bar's reading. The bar is the worst block of each quarter second, so a load that rose after the last reading would not show; the new `hfsr=` measures the stall itself.
- **The owner's answers (2026-12-16):** the nanoKONTROL was connected, MIDI out was on, and the screen froze for a few seconds while the sound went on.
  - The screen is drawn by the main loop and the sound by the audio interrupt. If the pattern itself kept playing (the sequencer is TIM15, preemption level 2), no interrupt of levels 0 to 2 was stuck, since one would have stopped TIM15 too.
  - That leaves the main loop itself, or level 3: the SysTick and the encoders' EXTI9_5.
  - Asked: did the pattern keep playing, or only what was already sounding? **The owner: the pattern kept playing, the screen frozen.**
  - So the sequencer's TIM15 ran: no interrupt of levels 0 to 2 was stuck or firing without end.
  - The main loop itself stopped, in thread mode, with interrupts on: the SysTick could see it, and the old detector did catch it, but start-up then overwrote it. The only level-3 alternative is a storm on the encoders' EXTI9_5, unlikely while playing pads.
  - Read again (2026-12-16): the code reachable from stage 18, about 80 functions in the elf's call graph (the CC handler, the throws and the automation recorder, the setters it calls, their LCD drawing, the reverb's `set`). No wait without a timeout was found there.
  - Across the firmware, the I2C calls time out in 1 to 100 ms. `Dac::setHeadphoneVolume` and `setLineoutVolume` step up to 255 register writes, each one waiting up to 200 ms on a failing bus, but they are not reachable from stage 18.
  - The next `CRASH 7` with the 2026-12-16 build gives the address.
- **Earlier questions to the owner:**
  - the last line of `System/Crash.log` from this restart (`sp=` = the CPU bar as last shown, `lr=` = loop passes since power-on);
  - whether a MIDI controller was connected and sending, and whether MIDI out was on;
  - whether the screen froze first while the sound went on;
  - the next `CRASH 7` photo: with this build its address is the real one.


### Crash report 2026-12-17: `CRASH 7 S17 P18 I2B1BE` (V1.26 test build, photo from the owner)

- **Decoded:** a watchdog restart; `I` = the audio interrupt's sampler found an interrupt running on most of its looks during the stall, at 0x0802B1BE: `HAL_I2C_EV_IRQHandler`, just after it read `ISR` and before `CR1`. It is the same function in both V1.26 test builds (no file linked before the HAL's I2C code changed between them). Stage 17 (sync in) and page 0x18 are only where the main loop happened to be.
- **Which bus:** I2C3, the keyboard's three MCP23017 and the codec. The audio interrupt (0.1) can only interrupt I2C3's handler (2.1), not I2C4's (0.3, the LEDs).
- **What it means:** an I2C3 event interrupt that fires again as soon as it returns. The sequencer's TIM15 (2.0) shares that preemption level and wins whenever both are pending, and the audio is above both: the sound and the pattern go on. The main loop, the SysTick and the encoders (level 3) never run: the screen freezes and the watchdog restarts the unit after 6 s. That is also what the owner saw on 2026-12-16 (pattern playing, screen frozen). The deduction in that report, "the sequencer ran, so no interrupt of levels 0 to 2 was stuck", was wrong for an interrupt of level 2 with a lower sub-priority. The earlier `S18` restarts while pressing keys or playing pads fit the same cause: more key reads, more chances.
- **The cause, in the vendored HAL (V1.11.6):** `HAL_I2C_EV_IRQHandler` calls `XferISR` and does nothing when it is NULL. No transfer running and an interrupt left enabled therefore means a flag nobody clears. A path that leaves one enabled:
  1. A bus error or a lost arbitration (noise on the keyboard's lines) arrives through the error interrupt during the keyboard's DMA read (`HAL_I2C_Mem_Read_DMA`, `keyboard_read`).
  2. `I2C_ITError` ends the transfer: `XferISR` NULL, state READY. It stops the DMA only when `PreviousState` says a transfer ran, but that field is NONE from the last good transfer. So the receive DMA stays armed and `RXDMAEN` stays on.
  3. When that DMA completes (the bytes of the disturbed transfer, or the codec's next read, which `RXDMAEN` hands to it), `I2C_DMAMasterReceiveCplt` enables the STOP interrupt. `XferISR` is NULL by then.
  4. The next STOP sets STOPF and the interrupt fires for ever.
- **Also found:** the keyboard parsed the bytes of a failed read (phantom keys). After a failed read it never read that keypad again, and the MCP23017 holds its INT line low until it is read while the key interrupt waits for an edge, so the keypad went deaf. A read that lost its end kept `keyboard_read` waiting for good. `keyboard_resetI2C` (the RCC reset when a read could not start) left I2C3 without its settings: the keys and the codec stopped for good.
- **Fixed in the V1.26 test build of 2026-12-17 (backlog 81).**

### 81. The keyboard's I2C bus: no interrupt storm, recovery after a bus error (crash report 2026-12-17)

- **The guard** (`stm32h7xx_it.c`, `i2cStrayEvent`, on I2C3 and I2C4): an event interrupt with no transfer of the HAL's running turns the bus's interrupt enables off and returns. The storm can no longer happen, whatever path leaves an interrupt on. Polling transfers (the codec, the LEDs) use none.
- **The DMA the HAL leaves armed** (`HAL_I2C_ErrorCallback` in `main.cpp`): after any I2C error, `RXDMAEN` / `TXDMAEN` are cleared and a DMA still running is aborted with no callbacks. Its end can no longer reach the I2C.
- **The keyboard** (`keyboard_read`):
  - a failed read is not parsed and the keypad is read again (its INT line is cleared by the read);
  - every third failure in a row resets the bus, and after twelve the next key interrupt tries again;
  - a read still running after 20 ms (two bytes take about 0.5 ms), or a bus that stays busy before one, resets the bus and reads again.
- **The reset** (`keyboard_resetI2C`, cold code):
  - both DMA streams stopped, `HAL_I2C_DeInit`, RCC reset;
  - a bus clear: up to nine clocks on SCL (PA8) while a device holds SDA (PC9) low, then a STOP, about 100 kHz, timed by the cycle counter;
  - `HAL_I2C_Init` with the analog filter as at start-up;
  - counted in `keyI2cResets`. The MCP23017s and the codec keep their settings.
- **Cost:** flash about 2.1 KB (the HAL's DeInit and abort code), 8 bytes of RAM, nothing on the audio path. Flash left: about 7.7 KB.
- **On the unit:** the restarts while playing pads or pressing keys quickly should be gone. If the bus really gets disturbed, a key may need one more press (the read is retried). Asked of the owner: the last line of `System/Crash.log` of the 2026-12-17 restart (`cfsr` low byte 0x58 = I2C3's event interrupt, `hfsr` = the audio load during the stall).

### 82. Effects and reverb quality (owner's request 2026-12-18: "review the whole chain and improve the effects' quality where you can; the reverb modes don't sound very convincing")

**Status: in the V1.26 test build (2026-12-18), not yet heard on the unit.** Sound quality first: every change below is a better algorithm, nothing was thinned. No file format changes (the `RVB` block, the effect fields and the `CHN` block are as they were).

**What was measured before (the three reverb types at their defaults and set big, `02 Software/tools/reverb_audition.cpp` with `IR=1`, spectrograms and echo density in Python):**
- **ROOM** (the Freeverb of item 77): a grainy start (normalized echo density 0.73 where a dense tail is above 0.9), a rough tail (roughness 11.9 and 15.0 dB, an even noise tail about 5.6: each of the 8 combs rings at its own pitch), and a right channel that was the left one delayed (no real width).
- **SPRING**: the chirps fell from above 10 kHz (the sections had a < 0, so the highs came back last and reached far above what a tank's transducer gives) and the echoes came back exactly periodically (a machine, not a spring).
- **SPACE**: good (roughness 7.5 dB), but its drift (at most 8 samples) could not be heard.

**What changed:**
- **ROOM** is now an 8-line feedback delay network (the SPACE's engine, `SpaceReverb.h` generalized to an `FdnLayout`) with short prime lines (421 to 1399 samples, `kRoomLayout`), four short input diffusers and a slight drift (3.5 samples at 0.7 Hz, so no line rings), plus **early reflections** (`RoomReverb.h`: 6 taps per side at different times, 2 to 45 ms scaled by SIZE, through a one-pole lowpass of 9 to 4 kHz set by DAMPING, added at 0.35). `roomFromSet` keeps the old knobs' meaning: the old comb feedback (0.70 + 0.15 size + 0.13 decay) becomes the reverb time the old combs gave, and the old damping the highs' share, so **old songs keep their decay times** (T60 0.86 s and 2.35 s against the old 0.86 and 2.41) **and level** (`reverbOutScale` 0.445, measured against the old ROOM). SURROUND is now the tail's width for ROOM too (0 to 100 %, as for the other two types); the ROOM's default is 70 % (`kInitialReverbSurroundRoom` 14). A song saved with the old default 5 opens at 25 % width.
- **SPRING**: stretched dispersion sections `A(z) = (a + z^-K) / (1 + a z^-K)`, K = 5, a = 0.35 to 0.75 (TWANG): their group delay peaks at fC = fs / 2K = 4.41 kHz, so the chirps **rise** toward about 4 kHz as a real tank's do (Valimaki, Parker and Abel, JAES 2010; Parker, EURASIP 2011). A 4th-order Butterworth lowpass at fC in the loop and on the input keeps what lies above out. A slow random walk of the loop delays (±1.5 samples, 3 Hz, per spring) makes each echo a little different. DRIP is now 20 to 80 sections (until V1.26 24 to 96, so no more processor time), TONE 2.5 to 6 kHz (until V1.26 to 8 kHz; the tank gives little above 4.4 kHz). Level x0.189 (was 0.160).
- **SPACE**: longer input diffusers (149 to 397 samples, more smear before the tail) and DRIFT up to 24 samples (until V1.26 8): the slow chorus in the tail can now be heard. Roughness 6.7 and 6.1 dB.
- **CHORUS** (`EffectDsp.h`): a sine sweep instead of the triangle (the pitch no longer jumps from sharp to flat at each end; same range and period), a cubic read between four samples instead of a linear one (at 10 kHz the linear read lost up to 2.4 dB as the point moved, a flutter of the top end; the cubic one 0.75 dB), and **stereo**: the first voice on the left, the second on the right. Their sum is the old mono wet, so in mono it sounds as before.
- **FLANGER**: the same cubic read (the triangle sweep stays: a flanger's classic even sweep).
- **OVERDRIVE** and **DISTORTION**: first-order antiderivative anti-aliasing (Parker, Zavalishin and Le Bihan, DAFx 2016) of their curves: the output is the mean of the curve between the last input and this one, so the harmonics above 22 kHz no longer fold back as tones that are not in the music. A 3.9 kHz sine driven hard: what folds back drops from -12.2 to -22.8 dB (OVERDRIVE) and from -13.4 to -19.7 dB (DISTORTION). Half a sample of delay, so a dry/wet mix does not comb-filter (an oversampler's filters would delay the wet by several samples).
- Left as they are (reviewed): the PHASER, the COMPRESSOR/EXPANDER, the DELAY (whole-sample taps, damping in the loop) and the BITCRUSHER (its aliasing is the effect).

**Measured after:** ROOM echo density above 0.9 from 30 ms, roughness 9.6 and 9.1 dB, L/R correlation about 0.3 at 70 % width; SPRING T60 1.36 and 3.51 s; SPACE echo density above 0.9 from 80 ms. `test_reverbtypes` (15,728 checks: memory of each type within the pool, levels against the old ROOM, the new ROOM's T60 within 20 % of the old one, clicks, stability at all extremes), `test_fxview` (the views' curves follow the new engines) and the new `test_effectdsp` (44 checks: the cubic read against the sine and the linear read, the sine sweep's range, period and smoothness, the anti-aliasing equal to the exact mean in double precision, what folds back, finite for huge, infinite and NaN inputs).

**Cost:** the pool grows to 20,650 floats (the SPACE's longer diffusers; the DTCM has 5.5 KB free). Flash: text 900,360 + data 5,968 (about 11 KB left). Processor, estimated from the M7 code (the ROOM's process is about 480 instructions, unrolled, no loops; the FPU's latencies decide how many cycles): **about 4 to 7 % for ROOM** (the old Freeverb about 1.3 %; on the PC the new ROOM costs 10 times the old, but the PC runs the old combs four at a time, the M7 cannot), SPACE the same order, SPRING at most what it was (fewer sections); the DISTORTION's `atanf` and `logf` about 200 cycles per sample (1.5 %) where the table took about 20. **To check on the unit: the CPU bar with each reverb type** (the owner saw above 50 % with DUB, filters with LFOs and a lot of pan).

**Done when** (on the unit): a snare through ROOM sounds like a room (a short burst of reflections, then a smooth tail without a pitch, wide on headphones); SPRING gives the rising "boing" with a drip that is never quite the same twice; SPACE with DRIFT up moves slowly; CHORUS is wide on headphones and the same in mono; a hard OVERDRIVE/DISTORTION on a hi-hat has no whistle or "digital" haze; an old song's ROOM keeps its length and level; the CPU bar with each type (note the numbers).

### 83. The channel strip reworked (owner's request 2026-12-18: "now let's review the effects chain per layer in each instrument, thoroughly, improving them hard")

**Status: in the V1.26 test build (2026-12-18), not yet heard on the unit.** Sound quality first: every block got a better algorithm, none was thinned; the two places where a faster formula stands in for an exact one are within 0.0008 dB (below).

**What was measured before (V1.25, the strip on the PC):**
- **DRIVE**: 2x oversampling with a FIR halfband that cut 3.7 dB at 20 kHz; what folded back of a 4.9 kHz sine was only 38 to 63 dB down at the nominal level, 25 dB at full AMOUNT 11 dB over it. Normalized to full scale: switching it on made a layer 15 dB louder (AMOUNT 30: +15 dB peak, +17 dB RMS; AMOUNT 100: +17 and +25 dB).
- **COMP**: the detector ran per sample but the gain was worked out once per block of 32 samples, a hard knee and a straight line between blocks: a tone came out with a buzz 45 to 64 dB down at the block rate (1.38 kHz and its multiples).
- **SPREAD**: the two sides were two different all-pass chains, so their mono sum lost up to 23 dB at some frequencies (a mono PA heard holes).
- **The faders**: LEVEL and MASTER were applied to the note before the strip, so turning a layer down drove it less and compressed it less.
- A FILTER or EQ switched on while another block of the strip ran took its setting at once (a click).
- **ENV** shaped only the level over time (attack, decay); nothing for the hit's own transient.

**What changed (`ChannelStrip.h`, `DspMath.h`, `ChainView.h`, `ChainScreens.h`):**
- **The level trim**: each note carries its faders (`BeatPlayData::faderMultiplier`: LEVEL with its LFO, times MASTER); the strip works on the layer as at LEVEL 75 and MASTER 75 and gives the level back after the COMP (`chTrimFor`, 1/32 to 32; a tail keeps the last note's trim; the sidechain hears its layer at the nominal faders too). The faders now change only the level, never the sound of the chain.
- **DRIVE**: 4x oversampling in two polyphase IIR halfband stages (Laurent de Soras' hiir structure; stage 1 flat to 20 kHz within 0.0001 dB and 104 dB down from 24.1 kHz, stage 2 96 dB): a 4.9 kHz sine folds back 110 dB down at any AMOUNT at the nominal level, 46 dB at full AMOUNT 11 dB over it. The curve keeps a hit at the nominal peak (kChRef, the peak of a full-scale sample at the nominal faders) at its peak, whatever the AMOUNT; it lifts quiet parts (up to 11 dB at AMOUNT 100, the plot shows how much). New: **CHARACTER** (the curve's working point moves: even harmonics, H2 -9 dB at 100; a 5 Hz DC blocker that plays only when CHARACTER is above 0, faded over 50 ms, so at 0 the lows are untouched), **TONE** (a tilt around 1 kHz, +-6 dB), **MIX** (parallel drive; the dry part goes through the same filters, in step to the sample). Switched on or off it crossfades in 10 ms. A jump of AMOUNT (a paste, the automation) glides through the block without swelling (the output gain follows the input gain exactly; in a line of its own it would have swelled 36 dB halfway). Delay 5 samples (V1.25: 7). The halfbands are all-passes, not linear phase: the top octave is delayed slightly more than the lows, flat in level.
- **ENV**: **PUNCH** and **SUSTAIN**, a transient shaper that follows the sound's own level, whatever it is: a peak follower (0.15 ms up, 15 ms hold, 50 ms down) against a slow-rising one (15 ms) for the start and a slow-falling one (500 ms) for the body, in the log domain. PUNCH +100: +15 dB in the first 2 ms of a hit, +4 at 15 ms, 0 from 40 ms; -100 softens the start by 15 dB. SUSTAIN +100: +5 dB at 100 ms, +12 at 300 ms; -100: -14 dB at 300 ms. A steady tone keeps its level (0.00 dB) and gains no distortion (-71 dB). 50 is neutral and costs nothing.
- **EQ**: a **LOW SHELF** at 100 Hz and a **HIGH SHELF** at 8 kHz (+-18 dB, Q 0.71, the RBJ response within 0.1 dB), glided like the band.
- **COMP**: worked out per sample in the log domain (Giannoulis, Massberg and Reiss, JAES 2012): a soft **KNEE** (0 to 24 dB), a smooth detector on the gain reduction (attack while it grows, release while it shrinks), **MIX** (parallel compression), **SC FILTER** (a 12 dB high-pass of 20 to 500 Hz on what the detector hears, so a kick's lows do not pump the whole layer). The buzz is 99 to 114 dB down. Switched on or off it fades in 10 ms. The page has a second COMP page (COMP 2: KNEE, SIDECHAIN, SC FILTER).
- **SPREAD**: mid and side: the side is the layer through ten second-order all-passes (200 Hz to 12.8 kHz) and a 150 Hz high-pass, 0.8 of the layer at 100, added to the left and taken from the right. **The mono sum is the layer exactly**; in stereo each side is louder by up to 2.1 dB at SPREAD 100 (the side's power); L/R correlation 0.22 (V1.25: 0.21).
- A FILTER or EQ switched on while another block runs now fades in as from a dry pass.
- `fastLog2` / `fastExp2` (`DspMath.h`, endpoint-exact polynomials, 1.2e-4 and 3.4e-6 relative: 0.0008 dB and 0.00003 dB) in the COMP and the shaper: they sound the same as `log2f` / `exp2f`.
- **File**: a **CHX block** (104 bytes: `CHX`, version 1, 10 bytes per layer: PUNCH, SUSTAIN, CHARACTER, TONE, MIX, LOW SHELF, HIGH SHELF, KNEE, MIX, SC FILTER) after the GRV block of a song and after the RVX block of a kit (`docs/drumkit-specs.md`), part of the autosave checksum. V1.25 opens these files (it stops before the block); a file without it loads the new settings neutral.

**Old songs**: a layer with DRIVE on is about 15 dB quieter than in V1.25 (the level is now held: raise its LEVEL); the COMP gets a soft knee of 6 dB (-0.5 dB at the threshold) and no longer hears the faders (a layer away from LEVEL 75 compresses as at 75); SPREAD is mono-safe and a little louder in stereo.

**Cost**: flash text 907,600 + data 5,968 (3.9 KB left of 896 KB; was 11 KB): the page, the plot's curves, the parameter texts and the file blocks are compiled for size (`CHSMALL` in `ChannelStrip.h`, `CTRL_COLD` on the chain page), the audio path stays `-Ofast`. DTCM: `chDsp` 16,236 bytes (+3,484), 2 KB left under the crash record. Processor: on the PC the strip with every block on costs 2 times V1.25's, DRIVE 2.9 times (four times the samples through 104 dB filters), COMP 1.6 times; on the M7 the DRIVE is about 250 cycles a sample a channel, **about 2 % of the processor per layer with DRIVE on** (estimated). **To check on the unit: the CPU bar** with DRIVE and COMP on several layers.

**Tests**: `test_channelstrip` 309 checks (the drive's flat response, its kept peak, the fold-back 112 dB down on a hard 7 kHz sine, the glide of a jump of AMOUNT, PUNCH and SUSTAIN on a hit and on a steady tone, CHARACTER without DC, TONE, MIX, the shelves against RBJ, KNEE, MIX and SC FILTER, the trim making two faders 18 dB apart sound the same to 1e-5, DRIVE and COMP on and off without a click, the CHX block), `test_chainview` 80,968 (the pages, the plots, every text in the font), `test_dspmath` (the fast log2 and exp2).

**Done when** (on the unit): DRIVE on a snare adds grit without a jump in level, and a hard drive on a hi-hat has no whistle; CHARACTER warms, TONE darkens or brightens, MIX blends; PUNCH makes a kick hit harder and SUSTAIN lengthens a tom's ring, at any LEVEL; the shelves; COMP with KNEE and MIX on a loop sounds smooth, SC FILTER keeps the kick from pumping; SPREAD is wide on headphones and full in mono; turning LEVEL no longer changes the drive or the compression; an old song opens (DRIVE layers quieter); the CPU bar (note the numbers).

### 84. Stems: a take ended in a stall even from 40 % CPU (owner's report 2026-12-18: "it always gets the CPU crash even if it starts at 40 before rec")

**Status: in the V1.26 test build (2026-12-19), not yet tried on the unit.** The sound of the stems is unchanged (below); the take now costs about half the processor time, and a take that still runs out of time ends saved instead of stalling.

**Why** (`CRASH 7 ... LOV`: the audio interrupt took the whole processor, the main loop starved for 4 s). A take runs each source's own copy of the EQ, FILTER 1 and FILTER 2 (backlog 79) in the audio interrupt, for up to twelve sources (the line-in, the metronome, ten layers), while ARMED, REC and TAIL. Timed on the Cortex-M7 model (llvm-mca, the firmware's own compiled loops):
- the EQ copy ran each channel sample by sample through the module's code: a chain of dependent multiply-adds (6 cycles each on the M7), about 170 cycles a sample a channel for the six bands, 10.9k cycles a source a block;
- the filter copies ran `glideRunWith` a channel at a time, the ramped coefficients worked out again in every copy: at least 78 cycles a sample a channel (two sections, a moving cutoff), about 10k a source for both filters;
- the split itself (clearing sixteen buffers, scanning them for silence, copying a module's output on) about 6k a source;
- and the EQ's anti-denormal offset (1e-18 added to every output) kept a copy's states from ever coming to rest: a 30 Hz low shelf settles at a DC of about 5e-14, above the rest threshold (1e-15), so every copy of every source that had sounded once ran in every block, silent or not.

About 29.5k cycles a source: eleven sounding sources took about 81 % of the 399k cycles of a block, on top of the 40 % the song itself took.

**What changed** (`StemCopy.h` new, `StemSplit.h`, `ControllerStems.cpp`, `StemRecorder.h`, `LoadMeter.h`, `DspMath.h`):
- **The EQ copy** (`stemEqBandPair`): band by band over the block (each band's four states and five coefficients in registers), both channels in one loop, the feedback term last so only one multiply-add per sample waits for the one before: 29 cycles a band for both channels of a sample (was 2 x 170 / 6 = 57), 5.6k a source a block with all six bands on. The same biquads in the same order; for a linear filter band-major and sample-major give the same output.
- **The filter copies** (`GlideTable`, `glideCopyPair`): the block's ramped coefficients, DRIVE and crossfade weights are worked out once per filter and block (`glideTableMake`, after `glideBlock`) and read by every copy; both channels in one loop: 104 cycles a sample for both channels with two sections (53 one section, 29 the one-pole), about 3.6k a filter a source with the wet/dry mix.
- **The split** (`StemSplit.h`): nothing is done for a node the source does not reach (no clearing, no scan); a module's output going to a single empty node is handed over, not copied; a panned source is written into its nodes, not added; an effect's dry share of 1 costs nothing and of 0 stops the walk. The module walk (`splitRun`, `splitPassOn`) is one piece of code for every caller (`DSPONECOPY`: not inlined, not cloned), which also keeps the flash in hand.
- **The copies come to rest**: no anti-denormal offset in the copies (the processor flushes denormals, `main.cpp`, FZ), so a silent source's copies stop running once their states fall under -300 dB (a 30 Hz low shelf within 2.2 s of the last hit). The main modules keep their offset (they are not changed).
- **The safety stop** (`stemCpuFull`, `StemRecorder.h`): a take whose audio blocks take more than 95 % of their time for 64 blocks in a row (46 ms) ends, its files saved up to there, with the new result **STOPPED - THE PROCESSOR WAS FULL** (red, on the STEMS page), instead of stalling. `LoadMeter` keeps the last block's cycles for it.

About 14k cycles a source with the EQ and both filters on (was about 29.5k): ten sounding layers take about 36 % of the processor (was about 73 %). The estimate is from the M7 model; **to check on the unit: the CPU bar before and during a take** (note both numbers).

**Sound**: the copies compute the same filters with the same coefficients; what differs from the modules is the rounding of the last bits (the order of the additions) and the left-out offset (1e-18, -360 dB). `test_stemcopy` (31 checks): the EQ copy against the module's own `processEqBiquadRight` and a double-precision reference (the copy's error at most the module's own, times 1.5), the filters' table copy against `glideRun` within 1e-5 through every type and slope, an LFO on the cutoff, a moving Q, DRIVE and type and slope changes (the crossfade); the copy at rest. `test_stemsplit` (89 checks): the sources and the returns still add up to the master bus.

**Found on the way (a future quality item, not changed)**: the module's own float EQ (direct form I, as the main EQ runs it) is about 65 dB away from a double-precision reference at a 30 Hz low shelf (5e-4 of a full-scale signal): the low bands' coefficients are close to 1 and float rounds them. Inaudible under most material, but a structure with less rounding at low frequencies (a state-variable or a TPT biquad, or the low bands in double) would be cleaner. The stems' copies follow the module, so both would change together.

**Cost**: flash text 907,112 + data 5,968 (4.3 KB left; was 3.9: the old kernels were larger). RAM_D1 +2.7 KB (the two filters' coefficient tables), about 31 KB free. About 1 KB more of the stack in the audio interrupt (the copies' block buffers).

**Done when** (on the unit): a take of a busy song (every layer through the EQ and both filters, an LFO on a cutoff) records to its end without a crash; the CPU bar during the take (note it); the stems still add up to the MIX in a DAW; and, pushed beyond the processor, a take ends with STOPPED - THE PROCESSOR WAS FULL and its files open.
