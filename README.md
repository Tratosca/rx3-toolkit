<!-- SPDX-License-Identifier: MPL-2.0 -->
<h1 align="center">XDJ-RX3 Toolkit</h1>

<p align="center">
  <b>More ways to play your XDJ-RX3, straight from your rekordbox USB drive.</b><br>
  Stems, mixing in key, sample pads and longer Beat Jumps. No firmware flashing.
</p>

<p align="center">
  <a href="../../releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/Tratosca/rx3-toolkit?style=flat-square&color=ff5c00"></a>
  <a href="LICENSE"><img alt="MPL-2.0 license" src="https://img.shields.io/badge/license-MPL--2.0-blue?style=flat-square"></a>
  <img alt="RX3 firmware 1.19 and 1.20" src="https://img.shields.io/badge/XDJ--RX3%20firmware-1.19%20%7C%201.20-black?style=flat-square">
  <img alt="macOS, Windows and Linux" src="https://img.shields.io/badge/macOS%20%7C%20Windows%20%7C%20Linux-lightgrey?style=flat-square">
</p>

<p align="center"><b>English</b> | <a href="README.fr.md">Français</a></p>

<p align="center"><a href="https://buymeacoffee.com/tratosca"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" height="48" alt="Buy me a coffee"></a></p>

<p align="center"><img src="docs/images/deck-stems.png" width="800" alt="The RX3 screen with the STEMS panel open: on deck 1 VOCAL is cut while INST and DRUMS keep playing. Deck 2 plays a track without stems (NO STEMS)."></p>

<p align="center">
  <a href="#stems">Stems</a> |
  <a href="#mixing-in-key">Mixing in key</a> |
  <a href="#samples">Samples</a> |
  <a href="#beat-jump">Beat Jump</a> |
  <a href="#browse">BROWSE</a> |
  <a href="#prepare-your-usb-drive">Prepare</a> |
  <a href="#on-the-rx3">On the RX3</a> |
  <a href="#back-to-stock">Back to stock</a> |
  <a href="#faq">FAQ</a>
</p>

Features the XDJ-RX3 never had, running on the player itself, with no laptop in the booth. Stems, key shift, samples, better Beat Jump, a third column in BROWSE, EQ cut in BEAT FX like on real DJMs, and more.

The desktop app prepares your rekordbox USB drive: stems, samples, your logo and the mods you choose. Plug the drive into the RX3 and the mods run in the player's memory. Your music is not changed. On the touchscreen, KEY and STEMS take the places of ZOOM and GRID, and SAMPLES takes STATUS. Everything else on the player works as usual.

## Stems

The RX3 finally gets stems. Every prepared track has **VOCAL**, **DRUMS** and **INST** (everything else, bass included). Your computer does the separation before the set.

- Tap **STEMS** on the touchscreen. Tap a part to cut it, tap again to bring it back. Hold and drag a part to ride its level.
- In **SLIP LOOP** pad mode, pad **5** is INST (red), **6** VOCAL (green), **7** DRUMS (blue). Pad 8 keeps its loop.
- For an echo out, set **STEM PADS** to **CUT 1-3 + ECHO 5-7** in the app or in **MENU (UTILITY)**. Pads **5** to **7** then cut a part with a one-beat echo that fades out in time.
- The Blue, RGB or 3Band waveform follows the parts you have on.
- A track without stems shows **NO STEMS** and keeps its normal pads. Prepared and ordinary tracks can share the drive.
- If a track's stems cannot be loaded, the panel shows **STEMS ERR** and the track plays normally ([why](#faq)).

[Stems guide](docs/guides/en/stems.md)

## Mixing in key

The RX3 shows each track's key. Now it can change it, and find the shift that fits.

<p align="center"><img src="docs/images/deck-key.png" width="640" alt="The KEY panel on both decks: deck 1 in 1A, deck 2 in 4A with KEY SYNC -2 offered next to its key."></p>

- **Key Shift**: tap **KEY**, then **-1** / **+1** to move a deck by semitones, up to 12 either way. Tap the key in the middle to go back to the original key.
- **Key Sync**: on the deck that is not MASTER, a **KEY SYNC** button offers the smallest shift that puts it in key with the MASTER deck. 
- **Enhanced Key Match**: on top of the RX3's green matches (Traffic Light), BROWSE can mark other shifts that might work (experimental). For example, Energy Boost moves on the Camelot wheel: +2 yellow, +7 orange, +4 red.
- **Heard key** *(optional)*: with MASTER TEMPO off, the deck shows the key you actually hear as you move the TEMPO fader. A "~" means you sit between two keys.

You set the Key Sync range (1 to 12 semitones) and mode, and the Energy Boost rules, in the app or on the RX3 in UTILITY.

[Mixing in key guide](docs/guides/en/harmonic-mixing.md)

## Samples

The pads play your own sounds, loaded from the drive.

<p align="center"><img src="docs/images/deck-samples.png" width="640" alt="The SAMPLES tab open: a blue bar sets the bank volume, shown as VOL 70."></p>

- Up to eight of your own sounds on the performance pads, eight seconds each.
- Each pad has its own mode (once, while held, loop or **Play/stop**, where a second press stops it early), level and colour.
- Tap **SAMPLES** (where STATUS usually sits) to put the pads on samples. Drag the bar for the bank volume, tap **VOL** to go back to the bank's default level. Tap SAMPLES again, or press a pad mode button, to get your pads back.
- If **SHIFT stops every pad** is ticked in the bank, SHIFT alone stops every pad. Up to four sounds play at once across both decks.
- You build the bank in the app, try it in **Play pads**, then save it to the drive.

[Samples guide](docs/guides/en/samples.md)

## Beat Jump

Beat Jump reaches 32 beats instead of 8, and answers every press without waiting.

- **32-beat Beat Jump**: in BEAT JUMP pad mode, pad **7** jumps 32 beats back and pad **8** 32 beats forward, instead of 8, to mix by 8-bar phrases.
- **Immediate Beat Jump**: repeated presses jump at once instead of waiting for the next quantized step.
- **Other "under the hood shenanigans" for better Beat Jumps** with much more reactivity than stock, as in Serato.

## BROWSE

The track list gets a third column, colours for Energy Boost moves and a search that ignores accents.

<p align="center"><img src="docs/images/deck-browse.png" width="640" alt="BROWSE TRACK list with the third column on KEY. Against the MASTER deck in 1A, the icon before each artist is green for a compatible key, yellow for a +2 Energy Boost move and red for +4."></p>

- **Third BROWSE column** *(optional)* shows BPM, Camelot key, artist, duration or rating. With Rating selected, BPM and key stay visible as you scroll between pages.
- **Tap a column heading to sort alphabetically**, tap again to reverse.
- With **Enhanced Key Match**, the colours compare each track with the MASTER deck (see [Mixing in key](#mixing-in-key)).
- **Accent-insensitive search** *(optional)*: "NINO" finds "NIÑO".

[BROWSE guide](docs/guides/en/browse.md)

## Screen and extras

Smaller additions to the RX3. All optional, all off until you pick them:

| | |
| --- | --- |
| **Logo** | Your image on the RX3 main screen ([guide](docs/guides/en/logo.md)). |
| **SEARCH One-bar Beat Jump** | Press SEARCH left or right to jump back or forward four beats. Holding SEARCH no longer scrubs the track. |
| **Light theme** | The RX3 starts in LIGHT. **SHIFT + SHORTCUT** switches between DARK and LIGHT. |
| **Asshole mode** | Tap the eye before a deck's title to hide or show it. Don't be that DJ, please. |
| **FX FREQUENCY** | Chooses which bands the BEAT FX processes ([guide](docs/guides/en/fx-frequency.md)). The SPACE, DUB ECHO and SWEEP COLOR FX buttons become LOW, MID and HIGH. |
| **Now playing** | Sends deck status, beat position and available rekordbox phrases to a computer on USB-B ([guide](docs/guides/en/now-playing.md)). |
| **Master TCP** | Sends the stereo mix over the same cable to one receiver. Requires firmware 1.20 with Samples off ([guide](docs/guides/en/master-tcp.md)). |
| **TOUCH CUE** | With NEEDLE LOCK on, touch the waveform of a playing deck to hear that point in your headphones, while the deck keeps playing for the room ([guide](docs/guides/en/touch-cue.md)). |


## The RX3 TOOLKIT menu

<p align="center"><img src="docs/images/deck-menu.png" width="640" alt="UTILITY scrolled to its end: each mod ON, with the Energy Boost rules, the Key Sync range and mode, and the third column set to KEY."></p>

Hold **MENU (UTILITY)** and scroll to the end. **RX3 TOOLKIT** shows the version, then every mod on the drive, **ON** or **OFF**, with its settings.

- Press the rotary selector on a line to change it. Key Sync range and mode, and the Energy Boost rules, apply at once.
- Turning a mod ON or OFF, or changing the third BROWSE column or the stem pads, reads **AFTER REPLUG** until you plug the drive in again, which [stops the music](#on-the-rx3).
- Your choices are saved on the drive.

## What you need

- An XDJ-RX3 on firmware **1.19 or 1.20**. Other versions are not supported.
- A Mac, Windows or Linux computer (on Linux, install `libwebkit2gtk`). Stem preparation also needs Python 3.10 to 3.13 from [python.org](https://www.python.org/downloads/) (3.12 at most on Intel Macs). Plan an internet connection for the first download and about 1.5 GB of space.
- A rekordbox USB drive (FAT32 or exFAT) with room for the stems. Start with a spare drive and a short playlist.

## Before a gig

- **Plugging in the mod drive stops the music**: do it before you play, never mid-set.
- Try your drive at home first, and keep a stock rekordbox drive in your bag.
- **The mod can crash**, including mid-set ([what happens then](#faq)).
- An unofficial mod may affect your warranty ([FAQ](#faq)). You are responsible for the rights to the music you prepare and play.
  
## Prepare your USB drive

### 1. Check the firmware

Without the drive, switch the RX3 on, hold **MENU (UTILITY)** and scroll to the version. Anything other than **1.19** or **1.20**: stop here and update ([AlphaTheta's firmware page](https://support.alphatheta.com/en-US/articles/5097637194137?product=4416587179673)).

### 2. Export and pick the drive

Export a playlist from rekordbox to the USB drive and close rekordbox. Download the app from [Releases](../../releases), open it and pick **the drive itself**, not its `PIONEER` or `Contents` folder. The app's **Tutorial** walks you through the same steps, in English or French.

### 3. Prepare stems *(optional)*

<p align="center"><img src="docs/images/app-stems.png" width="640" alt="The Stems preview in the app: a track's waveform with Original, INST, VOCAL and DRUMS buttons."></p>

1. Open **Stems** and choose a playlist (from the drive or a rekordbox Library XML).
2. The first time, click **Install stem preparation tools** (a one-time download).
3. Click **Prepare stems** and keep the computer awake until the playlist is done.
4. Listen to a few tracks in the preview: switch between Original, INST, VOCAL and DRUMS and check the timing.

Each track gets one file in `RX3_STEMS` on the drive.

### 4. Choose your mods

In **Modules**, switch on what you want. Some mods are on by default, and any mod they depend on is switched on automatically.

- **Samples**: build a bank, add sounds, set each pad's excerpt, level, colour and mode, try it in **Play pads**, then click **Save to USB drive**.
- **Logo**: choose an image and frame it in the preview.
- **Troubleshooting report**: leave it off for sets. Turn it on if you need a report for an issue.

### 5. Install the mod

Open **Install the mod** and check the recap: drive, mods, logo, and whether stems and samples are already on the drive. Installing does not prepare stems or save samples for you.

The first time, read and accept the terms so the app can get the encryption key it needs ([what it downloads](#faq)). Then install, and eject the drive properly.

```text
USB drive/
├── autoexec.bin    the mod; renaming or deleting this file will disable the mod
├── Contents/       your music
├── PIONEER/        your rekordbox library
├── RX3_RUNTIME/    samples and settings
└── RX3_STEMS/      one file per prepared track
```

## On the RX3

> [!CAUTION]
> **Plugging in the mod drive does a quick restart of the player. The music stops and both decks are emptied.**
> Never plug it in during a set, or while anything is playing through the RX3. Plug it in before you play.

1. Switch the RX3 on **without** the drive and wait until it is ready.
2. Plug the drive in and keep it in while the player restarts to load the mod. A short line at the top then confirms it, for example `RX3 TOOLKIT ON 1.1.1 - MODS: 8`.
3. Load a track and check normal playback, then try one feature at a time, on both decks.

## Back to stock

1. Stop playback.
2. Power off the RX3.
3. Remove the mod drive.
4. Power on.

Unplugging the drive while the RX3 is on does not stop the mod: power it off.

## FAQ

<details>
<summary><b>Does this void my warranty?</b></summary>

It can. The mod writes nothing to the RX3, and a restart without the drive gives you the stock player. But it is unofficial: Pioneer DJ and AlphaTheta do not have to support a player that has run it. You use it on your own equipment, at your own risk. [Legal position](LEGAL.md#warranty-and-risk).

</details>

<details>
<summary><b>Is this custom firmware?</b></summary>

No. The drive starts a mod that runs in memory. Nothing is written to the RX3. A restart without the drive gives you the stock player.

</details>

<details>
<summary><b>How do I plug the drive in without loading the mod?</b></summary>

Hold **SHIFT** on either deck while you plug the drive in, and keep it held until the RX3 sees the drive. The player stays stock for this insertion. This does not stop a mod that is already running: for that, see [Back to stock](#back-to-stock).

</details>

<details>
<summary><b>What happens if the player crashes?</b></summary>

With the mod drive in, the player restarts by itself within a few seconds, with empty decks. Load your tracks again, then switch the suspect mod OFF in the [RX3 TOOLKIT menu](#the-rx3-toolkit-menu). A second crash within ten minutes restarts it without the mods. A third leaves it stopped: power off, remove the drive and power on.

</details>

<details>
<summary><b>Why does STEMS show STEMS ERR?</b></summary>

The stems of that track could not be loaded. The track itself plays normally. Both decks share the memory for stems, so with a long track already loaded on the other deck, the second track's stems can be refused. A damaged stem file, or one that no longer matches its track, is refused too: prepare the track again in the app. [Stem limits](mod/modules/stems/README.md).

</details>

<details>
<summary><b>I prepared stems with an older version. Do I start again?</b></summary>

No. The next **Prepare stems** run brings older stem files up to VOCAL, DRUMS and INST and keeps their VOCAL part when the track has not changed. The app keeps a backup of the v0.5.2 files it replaces.

</details>

<details>
<summary><b>Why does the app download Pioneer's source package?</b></summary>

The mod needs an encryption key that is in that published package. The first time, after you accept the terms, the app downloads it (about 250 MB) and checks it against known fingerprints. It keeps only the encryption key on your computer and deletes the rest. It sends nothing anywhere else. You can delete this encryption key under **Installation options**.

</details>

<details>
<summary><b>I installed again and a mod is still OFF. Why?</b></summary>

A mod you switch OFF in the RX3 TOOLKIT menu stays off on that drive, even after a new install, until you switch it back ON there.

</details>

<details>
<summary><b>How do I use the drive for ordinary rekordbox sets again?</b></summary>

In the app, use **Remove modules from this USB drive**. Your music, stems and samples stay on it.

</details>

<details>
<summary><b>Why are stems prepared on the computer?</b></summary>

Separation models are far too heavy for the RX3. Your computer prepares the files once. The player only loads and mixes them. The tools stay on your computer, in `RX3 Stem Studio` in your account's application data.

</details>

<details>
<summary><b>What if I update the RX3 firmware?</b></summary>

Check the supported versions in [What you need](#what-you-need) first. Start once without the mod drive, then install the mod again with the app.

</details>

<details>
<summary><b>Does anything leave the RX3 or my computer?</b></summary>

Two optional mods use the rear USB-B connection. Now playing sends deck information. Master TCP sends stereo audio when a paired receiver connects. Use a direct cable. Stem preparation runs on your computer.

</details>

## More

| | |
| --- | --- |
| [User guides](docs/guides/README.md) | Each feature step by step, in English and French |
| [Module reference](mod/modules) | Technical details and limits of each module |
| [Roadmap](https://github.com/users/Tratosca/projects/1) | What is coming next |
| [Changelog](CHANGELOG.md) | What changed in each release |
| [Contributing](CONTRIBUTING.md) | Building, testing and adding modules |
| [Legal position](LEGAL.md) | Software, sources, keys and distribution |

Found a problem? Open an [issue](../../issues) with your firmware version, app version, the mods you chose and what you pressed. Turn on **Troubleshooting report** and attach `RX3_RUNTIME/session.txt` from the drive. Never attach your encryption key, firmware files or music.

## License

[Mozilla Public License 2.0](LICENSE). Third-party software is listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Encryption keys, manufacturer software and music are not included.

Pioneer DJ, AlphaTheta, rekordbox and XDJ-RX3 are trademarks of their respective owners, used here to identify compatible products. Thanks to everyone who documented the RX3, tested early versions and shared ideas.
