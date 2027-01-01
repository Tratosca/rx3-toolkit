/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_TEMPO_SNAP_H
#define RX3_TEMPO_SNAP_H
/* The fader position that makes rbp play a whole BPM.
 *
 * playengine::Tempo::setSliderPosition turns a position (-1..1) into a tempo
 * in 0.01 % units: trunc(position * range * 100 / step) * step, with range and
 * step from its table. One step is at most 0.05 %, so a whole BPM is reached
 * to within a few hundredths, never exactly. */
struct tempo_range { int percent, step; double inverse_step; };

/* No libm in the hook. Values stay far inside the int range. */
static double tempo_floor(double x) { double i = (double)(int)x; return i > x ? i - 1.0 : i; }
static double tempo_ceil(double x) { double i = (double)(int)x; return i < x ? i + 1.0 : i; }

/* `bpm_x100`: the track's own BPM in hundredths. Returns `position` unchanged
   when the track has no BPM or no whole BPM fits in the range. */
static float tempo_snap_position(unsigned int bpm_x100, const struct tempo_range *range,
                                 float position)
{
    if (!bpm_x100 || bpm_x100 >= 0xffffu || !(position >= -1.0f && position <= 1.0f))
        return position;
    double bpm = bpm_x100 / 100.0, percent = range->percent, step = range->step;
    double low = bpm * (1.0 - percent / 100.0), high = bpm * (1.0 + percent / 100.0);
    double target = tempo_floor(bpm * (1.0 + position * percent / 100.0) + 0.5);
    if (target > high) target = tempo_floor(high);
    if (target < low) target = tempo_ceil(low);
    if (target > high) return position;

    /* The first step at or above the whole BPM, so a display that truncates
       reads 129.0 and not 128.9. rbp's own product can come out about
       0.002 BPM low, hence the margin. Tempo 0 is exact and needs none. */
    double units = (target / bpm - 1.0) * 10000.0;
    double margin = units > -1e-6 && units < 1e-6 ? -1e-6 : 0.003 / bpm * 10000.0;
    double steps = tempo_ceil((units + margin) / step);
    double full = percent * 100.0, last = tempo_floor(full / step);
    if (steps > last) steps = last;
    if (steps < -last) steps = -last;

    /* rbp truncates towards zero: aim a quarter step past the wanted one. */
    double aim = steps > 0.0 ? 0.25 : steps < 0.0 ? -0.25 : 0.0;
    double snapped = (steps + aim) * step / full;
    return (float)(snapped > 1.0 ? 1.0 : snapped < -1.0 ? -1.0 : snapped);
}
#endif
