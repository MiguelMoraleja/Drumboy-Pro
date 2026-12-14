# nanoKONTROL Studio on the DUB mixer (V1.20)

The Drumboy reads MIDI **control changes** (CC) and uses them on the DUB desk. It uses the Studio's **own numbers, as they were read from the unit**, so the Korg Kontrol Editor is not needed. The MIDI channel does not matter: a control change on any channel counts. It works on every page, with the DUB mixer ON or OFF, as long as **MIDI IN** is on (any mode). To switch it off, switch MIDI IN off or take the controller off the line.

## Connection

The Studio talks USB or Bluetooth and the Drumboy has only a MIDI DIN input, so it needs a bridge:

- **Loopy Pro on the iPad** (the plan): Studio to the iPad over USB, Loopy Pro to the Scarlett's MIDI out, the Scarlett's MIDI out to the Drumboy's MIDI IN. In Loopy, route the Studio's MIDI to the Scarlett's MIDI output and make sure Loopy itself does not act on those controls.
- **A USB host to DIN box**: the Studio plugged into a small converter that goes to the DIN. It works without the iPad.

## The controls (the Studio's own CC numbers)

| Studio control | CC |
|---|---|
| Fader 1 to 8 | 2, 3, 4, 5, 6, 8, 9, 12 |
| Knob 1 to 8 | 13 to 20 |
| M button 1 to 8 (Mute) | 21 to 28 |
| TRACK ◀ | 60 |
| TRACK ▶ | 61 |

A button counts as pressed when it sends a value of 64 or more (it sends 127 when pressed). Everything else on the Studio (SELECT, the transport and the rest) is ignored by the Drumboy. Other controllers that send these numbers (CC 2 to 6, 8, 9, 12 to 21 to 28, 60, 61) on any channel would act too.

## What the controls do

The Studio has eight strips and the desk has thirteen columns: the ten layers, the ECHO return, the VERB return and LINE IN (fader = line-in volume, knob = its echo send, M = mute). TRACK ◀ and ▶ slide the eight strips along the thirteen columns, one at a time (layers 1 to 8, then 2 to 9, up to layers 6 to 10 with ECHO, VERB and LINE IN). On the DUB desk a cyan bar above the plates marks the eight columns the controller is on (it appears with the first message).

| Control | A layer column | ECHO column | VERB column |
|---|---|---|---|
| Fader | LEVEL | echo WET | reverb WET |
| Knob | ECHO send | echo FEEDBACK | reverb DECAY |
| M button | mute (a press toggles) | nothing | nothing |

(The ECHO column needs Effect 1 set to DELAY, which switching the DUB mixer on does for you.)

## Take-over

A fader does not match the screen after the strips slid, after a song was loaded, or when the Drumboy starts. So a fader takes over only when it **reaches the value on the screen** (or crosses it): move it towards the value and it takes hold; the level never jumps. If you then change the value another way (the encoder, a loaded song, undo), the fader lets go again until it reaches the new value. The same goes for the knobs.

## S, R and the jog wheel (V1.21)

All numbers below were read from the unit.

| Control | CC | Does |
|---|---|---|
| S button 1 to 8 | 29 30 31 33 34 35 36 37 (32 is skipped) | **echo throw** on the strip: its echo send opens fully while the button is held |
| R button 1 to 8 | 38 to 45 | **reverb throw** on the strip: its reverb send opens fully while held |
| Jog wheel (the large disc) | 86 | **the cutoff of Filter 1, the dub filter** (V1.22; in V1.21 it stepped the echo TIME) |
| SELECT 1 to 8 | 46 to 53 | not used |

- The throws open the send smoothly (about 8 ms to open, 54 ms to close), also on a short tap. They need the DUB mixer ON (the sends only exist in DUB mode). They follow the strips when TRACK slides them. They do not work on the ECHO, VERB and LINE IN columns.
- **The jog wheel and the dub filter (V1.22, reworked in V1.25).** The wheel sets the cutoff of Filter 1, the filter the DUB desk's FILT bus runs through. **Since V1.25 a click moves it by an even amount of pitch everywhere:** half a semitone (1/24 octave) when turned slowly, 2, 4 or 8 times that when turned faster (below 60, 30 and 15 ms between clicks), so an octave is 24 slow clicks anywhere in the range and a flick goes from the bottom to the top in about 33 fast clicks; a pause of a quarter of a second starts again at the slow step. Until V1.24 a click was one step of the FREQ table (10 Hz steps up to 1 kHz, 100 Hz up to 10 kHz, then 1 kHz): a whole octave per click at the very bottom, almost nothing just under 1 kHz, then a jump just above it. The cutoff now sits between the table's steps; the FILTER 1 page shows the nearest step, and the song saves that step.
- The sound follows only when Filter 1 is ACTIVE: switch it on, and set its TYPE, SLOPE and RESONANCE, on the FILTER 1 page (a high-pass is the classic dub sweep). The wheel moves the number either way, and the monitor says `F1 OFF` while it is off. With an LFO on the cutoff (V1.21) the wheel moves the middle of the sweep. The echo TIME is set on the EFFECT 1 page.
- **The wheel's encoding is found by itself (V1.25).** The Studio's wheel can send a relative value (1 one way, 127 or 65 the other, larger for a faster turn) or a running count from 0 to 127 (the KORG KONTROL Editor's continuous mode). V1.22 to V1.24 only understood the relative kind; with a count the wheel went the wrong way over half of its travel. Now the firmware tells them apart from the first two or three messages and works with both. The count stops at its ends (0 and 127), so in that mode the wheel stops moving the filter there: setting the wheel to the relative mode in the editor avoids it. The monitor shows what was found: `CC 86 = 1 REL` (relative), `ABS` (a count), `OFS` (64 plus or minus the step), `???` (not known yet).
- There is no X-Y pad on this unit (the large disc is the jog wheel), so there is no controller for the echo's feedback past 100 % yet; the code for it (`ccFeedbackFromPad`, `Delay::boost`) is kept for a later mapping.
- **The monitor:** the bottom-left corner of the DUB desk shows the last controller message of any number for 3 seconds, for example `CC 86 = 1 REL` (for the wheel also its encoding and `F1 OFF` when Filter 1 is off).

## Later

MIDI learn (move a control, pick a function) so no numbers are needed.
