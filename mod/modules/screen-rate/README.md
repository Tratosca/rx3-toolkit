<!-- SPDX-License-Identifier: MPL-2.0 -->
# Screen frame rate

Measures how many images per second the touchscreen really shows. It changes nothing on the deck: it only writes down what the player already does.

Tick it together with the troubleshooting report. Play a track on each deck, waveforms scrolling, for a minute or two. Every 10 seconds while the screen moves, `RX3_RUNTIME/mod.txt` on the USB drive gets a line like this one:

```text
screen rate: 59.8 fps over 598 frames; interval ms <14:0 14-20:590 20-28:3 28-37:5 37-54:0 54+:0; draw ms avg 9.1 max 15.3, over 16: 2
```

| Part | What it means |
| --- | --- |
| `fps` | Images per second while the screen was moving. Pauses with nothing to redraw are left out. |
| `interval ms` | How many images came after each gap. `14-20` is one screen refresh, the smooth case. `28-37` is two refreshes: that image was late. |
| `draw ms` | Time the player spent drawing an image before showing it. Past 16 ms, it cannot keep up with 60 images per second. |

The player itself waits 16 ms between two images, so about 60 images per second is the most it ever shows.

Not demonstrated yet: no measurement on a deck so far.
