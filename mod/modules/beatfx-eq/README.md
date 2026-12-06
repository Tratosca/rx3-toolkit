<!-- SPDX-License-Identifier: MPL-2.0 -->
# FX FREQUENCY

The FX FREQUENCY buttons of Pioneer's DJM-900NXS2, DJM-A9 and DJM-V10, on the
three top COLOR FX buttons:

| Button | Band |
| --- | --- |
| SPACE | LOW |
| DUB ECHO | MID |
| SWEEP | HIGH |

- Lit: the band goes through BEAT FX. Dark: the band stays dry, around the effect.
- Each button toggles on its own; any combination works. All three are lit at start-up.
- All three lit is the stock BEAT FX, sample for sample.
- Most effects receive only the lit bands: a band turned dark leaves the effect,
  and its tail rings on.
- HELIX and ROLL receive everything and their output is split instead: a band
  turned dark is cut, tail included, and ROLL records all bands. SLIP ROLL
  records only the lit bands.
- SPACE, DUB ECHO and SWEEP no longer select their own COLOR FX. NOISE, CRUSH
  and FILTER keep theirs.

The crossover and the per-effect choice are Pioneer's own, read from the
XDJ-AZ 1.30 mixer DSP: Butterworth pairs at 284 Hz and 3150 Hz, each run twice
(fourth order, 24 dB/octave), HIGH split first and its low side split into LOW
and MID. The 284 Hz pair is also, to the bit, the RX3's isolator. On the AZ,
HELIX, ROLL, TRIPLET ROLL and MOBIUS split the effect output and every other
effect its input; the RX3 has HELIX and ROLL. SLIP ROLL, PITCH and VINYL BRAKE
have no XDJ-AZ counterpart and keep the input split. Pioneer does not publish
what its DJM mixers do. Band changes ramp over 3.3 ms, the isolator's own
smoothing time (the AZ ramps over 3.0 ms).

While a band is dark, the dry part passes through the crossover even when
BEAT FX is off: flat in level, with the crossover's phase.

The module is optional and disabled by default. Its runtime switch is
`RX3_BEATFX_EQ=1`; the shared core owns the key, LED and BEAT FX hooks.

Checked in the emulator (firmware 1.19, ECHO on MASTER, LEVEL/DEPTH at
maximum, a 60 Hz + 1 kHz + 10 kHz test track): each dark band comes back to its
dry level while the other two keep the echo, and all three lit match the stock
effect. **Real RX3 validation is pending**: effect tails, Roll, other effects,
CPU load.
