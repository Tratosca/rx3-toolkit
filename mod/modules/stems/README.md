<!-- SPDX-License-Identifier: MPL-2.0 -->
# Stem controls

The STEMS tab offers INST and VOCAL for a track prepared with the vocal, and INST, VOCAL and DRUMS for a track prepared with the vocal and drums. INST is never a file: it is rebuilt from the original mix minus the prepared stems, so it carries the bass. In Slip Loop mode, pad 5 is INST (red), pad 6 VOCAL (green) and pad 7 DRUMS (blue); pad 8 keeps its native loop.

The STEM PADS option in UTILITY > RX3 TOOLKIT (read at the next replug) offers a second layout, 1-3 + ECHO OUT: pad 1 is INST, pad 2 VOCAL and pad 3 DRUMS, and pads 5 to 7 echo the same parts out. Pads 4 and 8 keep their native loops, and a part the track does not have leaves both of its pads native.

The Toolkit exports one self-describing `.rx3stem` package per track, with
all prepared PCM roles, an internal manifest and optional embedded waveforms.
See [the package format](../../../REFERENCES.md#doc-stem-package).

Preparation always makes VOCAL + DRUMS + INST (two stored PCM roles, seven
waveform combinations). Every preset selects a vocal-and-drums Demucs model,
including on CPU: Quality prefers htdemucs_ft with four shifts, Normal uses
htdemucs with two shifts, and Very fast uses htdemucs with one shift. Custom
models must provide vocals and drums. A package prepared earlier with the
vocal only gets its drums on the next run, keeping its vocal. Manual import
still accepts a vocal alone, or a vocal and drums.

A private audio-separator worker keeps one model loaded for the preparation
job. Cache hits do not start it. Failures discard the worker; cancellation
and job completion close it. Installed model asset hashes are part of the
PCM cache identity; waveform versions are independent, so an update can
rebuild waveforms from verified PCM without separating again.

Verified manual imports from the same source, with the same roles, keep their
PCM, import hashes, checks and processing identity when reused. An older
waveform can be rebuilt as RX3WAV3 from that PCM without running separation.
A failed waveform calculation leaves the existing package untouched.


Touch controls follow the same order and omit unavailable roles. The package is loaded and validated as a unit; corrupt packages are rejected rather than partly activated.

In the echo layout, an echo pad cuts its stem and repeats the last beat it played four times, at 71, 35, 18 and 9 percent, then stops. The beat comes from the player's BPM at the moment of the press, and because exactly one beat repeats, the echo stays on the grid wherever the press lands. The pad above brings the stem back and ends the echo within the usual 256-frame fade. A stem held low by its slider echoes at that level. A track with no BPM is muted without an echo, and below 60 BPM the beat is halved. The echo runs in the deck stream, ahead of the channel fader and EQ, so closing the fader closes the echo too. The touch controls have no echo.

The echo is addressed by track position, like the stems themselves, because the deck's stream re-reads frames and steps back. VOCAL and DRUMS repeat from the resident package. INST is the original mix without them, so the last second of each deck's mix is kept, 0.7 MB across both decks, on every track with stems whether or not a pad is pressed. The default layout skips that capture. A stopped deck holds its echo until it plays again, and a jump keeps the echo in time. Native tests cover its levels, timing, read order, block sizes and track changes. On an RX3 at firmware 1.20, all three stems stayed on the beat by ear, with the tempo fader off centre and with Master Tempo. Stopping the deck or jumping during an echo, two decks at once and Key Shift have not been run there. While the STEMS tab is open, each press logs the BPM it read.

The Toolkit no longer separates bass. Legacy `.rx3stem`, `.rx3drums` and `.rx3bass` files, and packages holding bass, remain readable: their bass plays, and its waveform is drawn, at the INST level. It has no pad or control of its own.
Legacy optional files can reduce the available set when invalid.

The source port uses the time-stretch playback stream and fades between selections over 256 valid audio frames. It has not been tested on an RX3. Native tests cover the mix, concurrent selection changes and file rejection. They do not establish audio continuity under device load.

Waveform adaptation is included with Stems. The Toolkit can skip waveform calculation, or calculate/recalculate it later per track without repeating separation. Audio-only packages use container version 3 and require the updated loader; they keep the original player display, including the overview. Available prepared waveforms follow the active stems. This still needs device validation.

Enabled by default. Prepare tracks in the app's Stems preparation tab. See [Troubleshooting](../../../REFERENCES.md#doc-troubleshooting--a-prepared-track-has-no-stem-controls) if a prepared track has no controls.

The limits live in `rx3_stems_limits.h`; the computer reads the same values in `app/stems/limits.py`, and a test compiles the header to compare them. A track is loaded from 0.1 s to 31 min 42 s. The loader keeps a whole package resident (PCM, waveforms, index and manifest) and caps what both decks hold together at 512 MiB, so a package with drums is refused past about 24 min 54 s. It rechecks the available-memory estimate before each allocation, preserving 300 MiB for the player. The sum includes earlier roles in the pending set as well as the other deck. Mismatched optional lengths are rejected; only a contiguous valid prefix beginning with vocals is published for legacy files. Packages are all-or-nothing. Not yet run on hardware.

The computer refuses a track the loader would certainly reject, before separating or importing it, and says what to do. Above 256 MiB, half the shared ceiling, it warns instead: the deck refuses such a package only while the other deck holds more than the rest of the 512 MiB. The free memory at load time is not known on the computer, and no promise is made about it. Not yet run on hardware.

With RX3WAV3 and the conservative manifest allowance, duration thresholds are:

| Prepared roles | Above 256 MiB (shared-memory risk) | Maximum duration |
| --- | --- | --- |
| VOCAL | about 24 min 58 s | 31 min 42 s |
| VOCAL + DRUMS | about 12 min 27 s | 24 min 54 s |

The application calculates these thresholds from package sizes, not from
these rounded durations. RX3WAV3 keeps the six-byte waveform column stride.

Each available stem has one combined button/volume control. Tap to mute (0%) or enable (100%). Hold for 350 ms and move horizontally to adjust the volume relative to its initial value, without a jump on contact or a toggle on release. Intermediate levels keep their slider visible; at 100% it hides two seconds after release, and at 0% the button is off. Drums are blue, vocals green, instrumental red, with bass included in instrumental. A new track resets the levels. Gain changes use the existing 256-frame transition. This control has been exercised in the ARM emulator, not on hardware.
