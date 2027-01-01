<!-- SPDX-License-Identifier: MPL-2.0 -->
# Tempo Snap

The TEMPO fader lands on whole BPM values. A 128 BPM track goes 128, 129, 130
as the fader moves, and each value holds over about 1 BPM of travel.

Off by default. Choose it in the Toolkit, and turn it on or off in UTILITY.

The fader behaves as without the mod when:

- the range is WIDE, whose 0.5 % steps are too coarse for a whole BPM;
- the track has no BPM;
- SYNC drives the tempo.

Loading a track, or turning the mod on, does not change the tempo: the snap
starts with the next fader move. At the ends of the range the deck stays on the
last whole BPM that fits.

## How it works

The hook sits on `PlayEngine::setTempoSlider` and replaces the fader position
with the one `Tempo::setSliderPosition` rounds to the wanted tempo step. That
function works in steps of 0.02 % (±6) or 0.05 % (±10, ±16), so the real tempo
is the first step at or above the whole BPM, less than 0.1 BPM away up to
about 190 BPM.

The method comes from TEMPO BPM SNAP, a mod for the
XDJ-RX2 by floracerflipit (github.com/floracerflipit/xdj-rx2-mod).

## Not demonstrated yet

It has not run on an RX3. To check on hardware: that the deck shows x.0 at each
stop, that a fader resting halfway between two values does not flicker between
them, and that SYNC, MASTER TEMPO and pitch bend behave as before.
