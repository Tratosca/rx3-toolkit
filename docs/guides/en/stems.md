<!-- SPDX-License-Identifier: MPL-2.0 -->
# Stems

[Français](../fr/stems.md) | [All guides](../README.md)

**For you if** you want to drop the vocal for an acapella moment, kill the drums for a breakdown or ride the instrumental under a vocal, straight from the RX3, with no laptop in the booth.

Every prepared track has three parts: **VOCAL**, **DRUMS** and **INST** (everything else, bass included). Your computer separates them before the set; the RX3 only plays them.

## Before the set: prepare the playlist

<p align="center"><img src="../../images/guides/en/app-stems-prepare.png" width="720" alt="The Stems screen of the app: Open from USB drive, the Friday Night Fever playlist selected, and the Prepare stems button at the top right."></p>

1. Export your playlist from rekordbox to the USB drive, close rekordbox, and select the drive at the bottom of the app's sidebar.
2. Open **Stems**, click **Open from USB drive** (or **Open Rekordbox Library XML export**) and choose the **Playlist**.
3. The first time only, click **Install stem preparation tools**. It is a one-time download of about 1.5 GB and needs internet once.
4. Click **Prepare stems**. The app shows an estimated preparation time. Keep the computer plugged in and awake until the playlist is done.

Each track gets one stem file in `RX3_STEMS` on the drive, with its waveforms in Blue, RGB and 3Band. Tracks already prepared are kept; running **Prepare stems** again only adds what is missing, so you can add tracks to the playlist and run it again.

> [!TIP]
> Start with a short playlist on a spare drive, and try it at home before your first gig with stems.

## Check the result

<p align="center"><img src="../../images/guides/en/app-stems-preview.png" width="640" alt="The Preview card: a track's waveform with Original, INST, VOCAL and DRUMS buttons and a play button."></p>

In **Preview**, pick a track, press play, and switch **INST**, **VOCAL** and **DRUMS** on and off. Click the waveform to jump to the chorus or the drop. Listen for vocal left in the instrumental or a late kick: separation is good, not perfect, and some tracks split better than others.

Then make sure the **Stems** module is on in **Modules** (it is by default) and install the mod from **Install the mod**.

## On the RX3

<p align="center"><img src="../../images/deck-stems.png" width="720" alt="The RX3 screen with STEMS open: on deck 1 VOCAL is cut while INST and DRUMS play; deck 2 plays a track without stems and shows NO STEMS."></p>

| To | Do |
| --- | --- |
| Open the stems | Tap **STEMS** on the touchscreen (where GRID used to be). |
| Cut or bring back a part | Tap **INST**, **VOCAL** or **DRUMS**. A dark button is cut. |
| Ride a part's level | Hold the button for a moment, then slide left or right. |
| Use the pads | In **SLIP LOOP** pad mode: pad **5** INST (red), **6** VOCAL (green), **7** DRUMS (blue). Pad 8 keeps its loop. |
| Echo a part out | Hold **MENU (UTILITY)** and set **STEM PADS** to **1-3 + ECHO OUT**, then replug the drive. Pads **1** to **3** cut and bring back INST, VOCAL and DRUMS; pads **5** to **7** cut the same part with its last beat repeating four times, quieter each time. Pads 4 and 8 keep their loops. |
| Close the panel | Tap **STEMS** again, or press a pad mode button. Your cuts stay as they are. |

- The waveform follows the parts you have on: cut the drums and their peaks leave the waveform.
- Loading a new track brings all three parts back at full level.
- A track without stems shows **NO STEMS** and plays normally. Prepared and ordinary tracks can live on the same drive.

## When something is off

| You see | What it means |
| --- | --- |
| **NO STEMS** | The track was not prepared, or it is not the file that was prepared. Prepare it in the app. |
| **STEMS ERR** | The stems could not be loaded; the track itself plays normally. Both decks share the memory for stems, so a long track on the other deck can push the second one out. A damaged stem file is refused too: prepare the track again. |
| The app refuses a track | It is too long for the RX3: about 25 minutes with drums, about 31 minutes with the vocal only. Use a shorter edit. |

Stems prepared with an older version of the app do not need to start over: the next **Prepare stems** run brings them up to VOCAL, DRUMS and INST.

The **Also generate OverCue compatible stems** box is for DJs who also play modded CDJ-3000s with OverCue. It is experimental and needs more space on the drive; leave it off otherwise.
