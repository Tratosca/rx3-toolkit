<!-- SPDX-License-Identifier: MPL-2.0 -->
# Now playing

[Français](../fr/now-playing.md) | [All guides](../README.md)

**For you if** you stream your sets or feed a VJ screen. You want the track title and BPM in your overlay or set list while the RX3 plays standalone, with no rekordbox and no PRO DJ LINK. You need to be comfortable opening a terminal: the module sends the data, it does not draw an overlay or write a set list.

## Set it up

1. Turn on **Now playing** in **Modules > Now playing** and install the mod.
2. Connect the RX3's rear **USB-B** port to the computer with a direct USB cable.
3. Download this project's source code (on GitHub, **Code > Download ZIP**), install Python 3, open a terminal in that folder and run:

   ```sh
   python3 scripts/now_playing.py
   ```

4. Allow incoming **UDP port 50123** in the computer's firewall.

Each line the terminal prints is the state of both decks, every time something changes on a deck and every two seconds anyway:

```text
{"type": "now-playing", "reason": "change", "decks": [
  {"deck": 1, "loaded": true, "onAir": true, "title": "PANIC", "bpm": 146.0, ...},
  {"deck": 2, "loaded": false, ...}]}
```

`onAir` tells you which channel is up on the mixer, so your overlay can show the track the crowd actually hears.

## Send it to your stream

Run `python3 scripts/now_playing.py --telemetry` to include beat positions, phrase maps and analysis status. A receiver can use the session, deck and load IDs to discard updates for a previous track. The default output still contains only deck state.

Pipe the output into the tool that builds your overlay or your set list. `--changes-only` drops the repeats:

```sh
python3 scripts/now_playing.py --changes-only | your-overlay-tool
```

## Limits

- Beat position and phrase maps depend on the track analysis on the drive. A track change clears the previous map. For stereo sound on the same cable, add [Master TCP](master-tcp.md).
- The data is not protected. Anything on the USB link can read it, or send fake data to your listener: use a direct cable, not a shared network.
