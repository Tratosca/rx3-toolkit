<!-- SPDX-License-Identifier: MPL-2.0 -->
# Dual Waveform

A CDJ-style performance screen: both decks' zoomed waveforms **side by side**
(deck 1 left, deck 2 right), each centred on its own playhead, with the
usual deck readouts around them.

```
┌──────────────────────┬──────────────────────┐
│ [1]          128.00  │ [2]          126.50  │  ← deck, BPM
│ +2.35%          BPM  │ -1.10%          BPM  │  ← tempo
│ ~~~~~~~~~▌~~~~~~~~~~ │ ~~~~~~~~~▌~~~~~~~~~~ │  ← waveform, native height
│ ■□□□   BAR     32.3  │ □□□■   BAR      5.1  │  ← beat in bar, bar.beat
│ 01:23.4    -03:23.9  │ 00:12.1    -04:48.9  │  ← elapsed, remaining
└──────────────────────┴──────────────────────┘
```

## What is turned on, and what to press

Enable **Dual Waveform** in the app's Modules screen (it pulls in the
performance core). Its card offers two settings, with a live preview drawn by
the module's own renderer:

| Setting | Choices | Default |
| --- | --- | --- |
| Design | **Modern** (anti-aliased type, slim beat segments, progress bar that turns red in the last 30 s) or **Classic** (pixel type, beat boxes) | Modern |
| Large time display | Remaining time or elapsed time | Remaining |

Install the mod; the zoomed-waveform area changes as soon as the player
restarts. The settings are stored in `RX3_RUNTIME/settings.cfg`; a changed
setting restarts the player once when the drive is inserted. On the deck,
**UTILITY > RX3 TOOLKIT** has an ON/OFF row for Dual Waveform; OFF keeps the
stock layout from the next start. The command-line build uses the defaults.

## How it works

- The player draws both zoomed waveforms into one 892×444 RGB565 window
  (`ui_PLAYMODE_Set`), deck 1 in the upper 222 rows, deck 2 in the lower.
  After each native redraw the module copies the centre 446 columns of each
  strip and recomposes the window: waveforms at native height in the middle,
  info bands above and below, a divider between the decks. Colours, cue marks
  and the beat grid are the player's own pixels.
- The recomposition runs only when the native code unlocked that window in the
  same call, so an early-returning frame never reads back its own composite.
- The readouts come from native getters (called, never hooked): BPM, tempo
  rate, position and length, and the track's beat grid (beat in bar 1–4 and
  bar count from the first downbeat). Missing or implausible values show `--`.
- Text: the Modern design uses glyphs pre-rendered from Barlow Semi Condensed
  (SIL Open Font License 1.1, `OFL.txt`) by `scripts/gen_dual_waveform_glyphs.py`;
  Classic uses a built-in 5×7 bitmap font. No native text service is used.
- BPM shows one truncated decimal, as the player does (130.05 → 130.0).
- The settings previews are rendered by `scripts/render_dual_waveform_previews.py`.

Firmware addresses (FW 1.20, rbp SHA-1 3513d34b...) are each
paired with an eight-byte guard; `scripts/check_addresses.py` verifies all of
them. If a hook guard does not match, the stock layout stays; if a getter guard
does not match, the bands show `--`.

## Limits

- Each half shows half of the native time window around the playhead, so the
  waveform reads as more zoomed in than stock.
- Tempo is shown as the native rate in 0.01 % steps; bar counting assumes the
  rekordbox beat grid's 4/4 numbering.
- Validated on an RX3 with FW 1.20: the side-by-side layout and the Classic
  info bands. The Modern design and the two settings are host-tested
  (layout, beat lookup, formatting, clipping) and pending their first hardware
  run. FW 1.19 is offered, because the Toolkit builds one image for both
  versions, but it is not verified: the addresses were found on 1.20. If they
  differ on 1.19, the guards refuse the hooks and the stock layout stays.
  `scripts/check_addresses.py` against a 1.19 rbp settles it.
