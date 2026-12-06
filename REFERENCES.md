<!-- SPDX-License-Identifier: MPL-2.0 -->
# XDJ-RX3 Toolkit — engineering reference

This is the maintained entry point for the project's technical contracts, verified observations and detailed records. The [README](README.md) is the DJ guide; [CONTRIBUTING.md](CONTRIBUTING.md) gives the contributor workflow. This reference describes the **development tree**, not necessarily the [latest published release](https://github.com/Tratosca/rx3-toolkit/releases).

## Table of contents

The current overview comes first. The engineering findings from `docs/` follow, including dated and superseded investigations. The hardware acceptance booklet and its operational assets are maintained separately under `docs/acceptance/0.6.0/`.

### Start here

- [How to read this reference](#how-to-read-this-reference)
- [Names on the RX3](#names-on-the-rx3)
- [Evidence and current limits](#evidence-and-current-limits)
- [Detailed documents](#detailed-documents)
- [Cross-cutting contracts](#cross-cutting-contracts)

### Engineering

- [1. The machine](#1-the-machine)
- [2. How a mod runs without flashing anything](#2-how-a-mod-runs-without-flashing-anything)
- [3. Changing a binary you did not write](#3-changing-a-binary-you-did-not-write)
- [4. The display](#4-the-display)
- [5. Front-panel input](#5-front-panel-input)
- [6. Stems](#6-stems)
- [7. Key shift](#7-key-shift)
- [8. Faster decoder polling](#8-faster-decoder-polling)
- [9. Building and running](#9-building-and-running)
- [Appendix A: front-panel codes](#appendix-a-front-panel-codes)
- [Appendix B: FX FREQUENCY](#doc-beatfx-eq)

### Complete documents from `docs/`

#### Player, USB and acceptance

- [RX3 0.6.0 hardware acceptance booklet](docs/acceptance/0.6.0/ACCEPTANCE.md)
- [If the RX3 or prepared drive misbehaves](#doc-troubleshooting)
- [Published source package and first-use key](#doc-extract-initramfs)

#### Touchscreen, pads and BROWSE

- [KEY, STEMS and SAMPLES touchscreen positions](#doc-performance-tab-matrix)
- [Deck-title eye controls](#doc-title-visibility)
- [BROWSE scrolling](#doc-browse-scroll-performance)
- [KEY SYNC follow-up](#doc-key-sync-follow-up)
- [Key Shift, Key Sync and MASTER](#doc-transposition)

#### Stems, audio and waveforms

- [Current .rx3stem package](#doc-stem-package)
- [Migration from v0.5.2 stems](#doc-stems-migration)
- [Blue, RGB and 3Band waveforms](#doc-waveform-formats)
- [Sample banks stored on the computer](#doc-samples-local-projects)

#### Runtime, build and project history

- [Shared runtime services and ownership](#doc-runtime-framework)
- [USB reinsertion and RX3 restart](#doc-runtime-reinsertion-plan)
- [Recovering a released module](#doc-recovering-a-module)
- [macOS app signing and distribution](#doc-macos-distribution)
- [Desktop application restructuring decision](#doc-adr-0001-restructure-in-place)
- [Live settings, Utility rows and fault containment decision](#doc-adr-0002-live-settings-and-fault-containment)

## How to read this reference

| Need | Start here |
| --- | --- |
| What runs on the RX3, and how to return to stock | [Machine](#1-the-machine), [USB runtime](#2-how-a-mod-runs-without-flashing-anything), [troubleshooting](#doc-troubleshooting) |
| Module layout, lifecycle and shared services | [Modules](#modules), [orchestrator](#the-orchestrator), [runtime framework](#doc-runtime-framework), [reinsertion contract](#doc-runtime-reinsertion-plan) |
| Screen, pads and input | [Display](#4-the-display), [front-panel input](#5-front-panel-input), [panel codes](#appendix-a-front-panel-codes) |
| Stems, waveforms and pitch | [Stems](#6-stems), [Key Shift](#7-key-shift), [stem package](#doc-stem-package), [transposition](#doc-transposition) |
| Build and validate | [Building and running](#9-building-and-running), [acceptance campaign](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-readme) |
| What is established and what still needs a device test | [Evidence and current limits](#evidence-and-current-limits) |

**Evidence levels.** A source inspection establishes what a particular checked binary or source revision contains. A host test validates that tested code path. Emulator output shows behavior in that emulator. Only a recorded physical RX3 run establishes device behavior, and it does not automatically cover audio, a second deck or a full set. Dated investigations below retain their own scope and hashes. Treat any older result as historical when current code or newer device evidence differs.

## Names on the RX3

Start with what the DJ can point to. **The touchscreen** is the central display. **Deck 1 and Deck 2** are the two player sides. Each deck has eight physical **performance pads** below its controls; the buttons beside or above the screen and the on-screen touch areas are different inputs.

| What the DJ sees or presses | Meaning in this reference | Code term, when needed |
| --- | --- | --- |
| **ZOOM** and **GRID** on the touchscreen | Native touch areas in the upper strip of the performance screen. When selected, **KEY** or **STEMS** uses this same strip. | tab strip, panel selection |
| **STATUS** and **BEAT FX** on the touchscreen | Native destinations in the lower touch row. The optional **SAMPLES** view occupies the STATUS side; BEAT FX remains available. | panel, row, render target |
| **KEY**, **STEMS**, **SAMPLES** on the touchscreen | Toolkit views for pitch, prepared stems and sample bank controls. A *panel* in source code means one of these touch views and its controls, not a separate physical board inside the RX3. | `rx3_pad_row`, `services->panels`, panel registry |
| **HOT CUE**, **BEAT LOOP**, **SLIP LOOP**, **BEAT JUMP** and pads **1–8** | Physical performance modes and pads. The selected mode decides what a pad press does. | pad input, mode selector |
| **BROWSE**, rotary selector, **LOAD 1 / LOAD 2**, **MENU (UTILITY)**, **SHIFT**, **SHORTCUT** | Physical controls used by navigation, loading and mod shortcuts. | input events, key codes |

The **panel registry** is simply the code that knows which of the KEY, STEMS and SAMPLES touchscreen views are available and opens the selected one. It is not a DJ-facing control. When a section discusses touch geometry, read it against the named screen areas above; when it discusses a physical pad, the mode and deck must be stated.

## Evidence and current limits

As of 29 September 2026, the development tree supports firmware 1.19 and 1.20 by manifest and guarded binary checks. The v0.5.2 material tracked in this repository predates these development changes. The current source includes Stems, Key Shift and Key Sync, Samples, Browse extensions, display modules and the shared runtime services. These are implementation facts, **not a claim that the combined selection passed physical acceptance**. The [module manifests](mod/modules), [README](README.md) and [0.6.0 acceptance matrix](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-readme) define the selectable set and test plan.

| Area | Latest recorded boundary | Detailed record |
| --- | --- | --- |
| RX3 startup and display | The 29 September physical trials found missing or unresponsive title-eye controls, faulty return from KEY/STEMS, delayed tabs and slow BROWSE. Candidate fixes need another physical run. | [Title visibility](#doc-title-visibility); session reports in the owner's private lab notes |
| Emulator | Interactive rendering and navigation were exercised, but an exception and BROWSE latency kept the candidate from release acceptance. | [BROWSE investigation](#doc-browse-scroll-performance) |
| Audio and stems | Package structure and several host paths are tested; mixing, transitions, resource headroom and both decks still require the full hardware campaign. | [Stem package](#doc-stem-package), [waveform formats](#doc-waveform-formats), [acceptance cases](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-cas-de-test) |
| OverCue interoperability | Static inspection, host prototypes and a bounded physical RX3 conversion benchmark have different proof levels. The benchmark did not play audio or establish CDJ-3000 interoperability. | Static analysis, prototype and benchmark records are in the owner's private lab notes |

## Detailed documents

The sections below are the stable overview. Exact procedures, binary layouts, measurements and dated evidence follow in full later in this file; the links here lead to those integrated sections.

| Topic | Documents and their role |
| --- | --- |
| Operating and recovery | [Troubleshooting](#doc-troubleshooting) (symptoms and recovery), [root filesystem and key source](#doc-extract-initramfs) (manual procedure), [macOS distribution](#doc-macos-distribution) (packaging), [module recovery](#doc-recovering-a-module) (provenance and address gates) |
| Runtime contracts | [Shared framework](#doc-runtime-framework) (service ownership and API versions), [reinsertion](#doc-runtime-reinsertion-plan) (restart decision), [performance tabs](#doc-performance-tab-matrix) (visible panels), [ADR 0001](#doc-adr-0001-restructure-in-place) (desktop restructuring decision), [ADR 0002](#doc-adr-0002-live-settings-and-fault-containment) (live settings and fault containment) |
| Audio data and preparation | [Stem package](#doc-stem-package) (binary contract), [migration](#doc-stems-migration) (v0.5.2 files), [waveform formats](#doc-waveform-formats) (Blue/RGB/3Band), [transposition](#doc-transposition) (harmonic rules), [local sample projects](#doc-samples-local-projects) (host storage) |
| Audio investigations | [FX FREQUENCY](#doc-beatfx-eq) |
| Display and interaction | [Key Sync follow-up](#doc-key-sync-follow-up), [title visibility](#doc-title-visibility), [BROWSE scrolling](#doc-browse-scroll-performance). |
| Validation and incidents | [0.6.0 acceptance campaign](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-readme) and its cases; dated session reports are in the owner's private lab notes |

The [changelog](CHANGELOG.md) is chronological history, not an authority for the current state. Local evidence and vendor binaries live outside Git under `local/`; the private `local/INDEX.md` describes that workspace when present. Do not copy private keys, firmware or commercial audio into public documentation.

## Cross-cutting contracts

### Runtime, restart and ownership

- A module declares its files, dependencies and load order in its manifest. The internal core provides shared hooks and services; a feature owns its state and registers through a public service contract. The current service inventory, API versions and remaining legacy coupling are maintained in [runtime-framework.md](#doc-runtime-framework).
- Reinsert an unchanged image without restarting `rbp` only when the running PID, executable mapping, loaded core and startup resources still match. Changed modules, core or startup resources require a guarded restart. Unknown process state or patch words stop the operation before writes. Host coverage does not yet establish this behavior on a physical RX3; see the [reinsertion plan](#doc-runtime-reinsertion-plan).
- A successful build or readiness marker proves installation reached that point. A renderer response, an audible output and sustained playback are separate checks. The [acceptance campaign](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-readme) records them separately.

### DJ controls and deck state

- On the RX3 touchscreen, **KEY** replaces the **ZOOM/GRID** strip when Key Shift is selected; **STEMS** uses that strip when Stems is selected. If both are selected, each gets a touch area in the strip. **SAMPLES** appears in the lower **STATUS** area when its module is selected. **BEAT FX** remains available. The code's *panel registry* opens these views; Key Sync and Key Match add no separate touch view. The [eight combinations](#doc-performance-tab-matrix) specify the exact layout and touch behavior. Emulator coverage is recorded there; physical acceptance is pending.
- Key Shift is a manual deck control. Key Sync requires Key Shift and Key Match, uses an explicit local MASTER and refuses unknown or stale reference data. A device identifier is a source, not a deck number. The [transposition contract](#doc-transposition) gives the native observations, fallback rules and test limits.
- Hiding a title is per deck and should leave the underlying track metadata unchanged. The second physical trial displayed both eye icons, but touch did not toggle them. The corrected touch path and the remaining device cases are in [title-visibility.md](#doc-title-visibility).

### Stem and waveform data

- Current preparation writes one `RX3_STEMS/<track>.rx3stem` package, framed as `RX3PKG2`, with verified PCM, waveforms and a manifest. The original track remains necessary for the full mix and residual instruments. The 512 MiB package limit participates in the shared two-deck memory budget. Readers retain older package support; the [package contract](#doc-stem-package) is authoritative for bytes and rejection rules.
- New packages carry Blue, RGB and 3Band waveforms for audible stem combinations on a 150 Hz grid. When an older package lacks the selected format, the mod keeps the native waveform while stems audio remains usable. The [format contract](#doc-waveform-formats) and [migration guide](#doc-stems-migration) describe regeneration without repeating separation when source checks pass.
- The in-memory waveform benchmark and the OverCue conversion measurements are bounded experiments on named inputs. They are recorded in the owner's private lab notes, not general speed or playback guarantees.

### Release and document maintenance

- [macOS distribution](#doc-macos-distribution) describes signing, notarization and platform-specific validation. A locally built `.app`, self-test or submitted notarization request is not a published release. Windows and Linux need their own packaged-app checks.
- Preserve an integrated section when it holds an executable procedure, an exact binary format, a dated measurement or evidence that cannot be inferred from current source. Update the summary and table of contents when its conclusion changes. Keep superseded trials dated and labelled; do not silently convert an emulator or source finding into a hardware claim.

---

## 1. The machine

The player is an embedded ARM appliance. Nothing exotic, just a bit old.

| | |
| --- | --- |
| **SoC** | Freescale/NXP i.MX 6Quad |
| **CPU** | ARMv7-A, 32-bit little-endian, with NEON |
| **ABI** | ARM EABI5, soft-float with FPU registers (`softfp`) |
| **Bootloader** | U-Boot 2009.08 |
| **Kernel** | Linux 3.0.101 |
| **Userland** | BusyBox, glibc 2.13, SysV init |
| **Graphics** | DirectFB drawing straight to a framebuffer device |
| **Application** | a single large C++ binary, dynamically linked and not stripped |

Everything you see on the screen (browser, waveforms, effects, settings) is that one process. It is not stripped, which is the single fact that makes any of this work: symbol names survive, so the binary can be read rather than guessed at.

### Storage layout

Internal flash is partitioned into fixed regions:

| Partition | Size | Holds |
| --- | ---: | --- |
| boot | 3 MiB | the bootloader |
| env | 1 MiB | bootloader environment |
| kernel A / B | 10 MiB each | two kernel slots |
| rootfs | 30 MiB | compressed read-only system image |
| settings | 10 MiB | writable settings |
| pdj | 8 MiB | the application archive |
| core | 30 MiB | writable data |
| gui | 40 MiB | display resources |
| quickboot | 102 MiB | fast-start data |

At runtime the effective root is a 60 MiB `tmpfs` assembled from the system and application images. Because more than one filesystem can be mounted at `/`, the *last* matching entry in the mount table is the live one: anything inspecting mounts has to read it that way or it will report the wrong filesystem.

---

## 2. How a mod runs without flashing anything

The player has a maintenance path: on boot it looks for a specific encrypted image on a USB volume and, if present, runs a script from inside it. That is the entire mechanism. We write to the stick, never to the player.

The consequence worth internalising: **power off, remove stick, power on, and the player is stock again.** There is nothing to uninstall because nothing was installed. It also means a mistake cannot brick anything, **as long as it does not write to the system persistent partitions**, which this project will focus on not doing. The worst case is a player that fails to start the modified application and falls back, or a crash during a gig.

### The autoexec image

The image is an ISO 9660 filesystem carrying a startup script and the runtime it launches, encrypted sector by sector so the player will accept it.

| | |
| --- | --- |
| Cipher | AES-256-CBC |
| Unit | independent 512-byte sectors |
| Initialisation vector | the sector index as a 32-bit little-endian integer, then 12 zero bytes |
| Key input | the first line of a key file you supply |
| Effective key | the first 31 bytes of that line, followed by one zero byte |

That 31-byte quirk is not a design choice, it is a bug preserved for compatibility: the original code copies the key with a bounded string copy that reserves a byte for a terminator. Using the first 32 bytes directly produces a different key and an image the player rejects.

Two practical consequences. Rock Ridge extensions must be enabled or the startup script loses its executable bit. And the image size must stay a multiple of 512 bytes, because the encryption unit is a sector.

The key is yours to supply. It is not in this repository and never will be.

### The hook

Features are implemented as a shared library injected into the application with `LD_PRELOAD`. It is compiled as an ARMv7 shared object, linked `-nostdlib`; libc and pthread symbols resolve against the host process at load time.

One build flag is load-bearing and worth knowing about before it bites you. At `-O2`, Clang rewrites `memcmp(a, b, n) == 0` into a call to `bcmp`, which this player's libc does not export. The hook then fails to load with an undefined symbol, silently, and every run falls back to stock behaviour with nothing in any log to say why. The rewrite happens after the front end, so no warning fires. `-fno-builtin-memcmp -fno-builtin-bcmp` prevents it, and a test pins the resulting symbol set so it cannot come back.

### Modules

Each feature is one directory under `mod/modules/`, described by a `manifest.json` that lists the firmware versions it is built against. The desktop application, the command line and the release packager all read the same manifests rather than keeping their own lists.

| Field | Meaning |
| --- | --- |
| `id` | stable identifier |
| `firmwares` | the firmware versions this module is built against, as a list |
| `runtime_directory` | one directory name written into the image |
| `namespace` | shell prefix for every lifecycle callback, so modules cannot collide |
| `default` | selected unless the user says otherwise |
| `selectable` | `false` for internal services, which cannot be picked directly |
| `order` | load order; dependencies must sort earlier |
| `requires` / `conflicts` | module relationships |
| `files` | what to copy into the image, and what must be executable |
| `build_files` | headers this module owns at compile time |
| `arm_hook` | the ARM source and target this module compiles, if any |

The build resolves dependencies, rejects cycles and conflicts, and writes the resolved load order into the image. Asking for one feature therefore pulls in the internal core it depends on, without the caller having to know. `make new-module ID=<id>` writes a directory that already satisfies the whole of the above, described in [CONTRIBUTING.md](CONTRIBUTING.md#adding-a-module).

### The orchestrator

Insertion runs entirely through the manufacturer's own path. Nothing in this project installs a hook into the boot sequence:

```text
player powered on
USB insertion
  the vendor's udev rule fires
  the vendor's decrypt script runs
    decrypts the image with the key and mounts it
    runs the startup script inside, as root
```

From there, one shared orchestrator does the work for every module: discovery, validation, guarded writes, restarting the application, rollback and logging. A module contributes exactly two things: an adapter and its payload. Adding or removing a module requires no change to the orchestrator. That is what the manifest indirection is for.

**Before it modifies anything, it verifies all of the following, and refuses the entire run if any one fails:**

1. the effective root mount really is a RAM filesystem;
2. the application's directory is not a separate mount;
3. the application's checksum is one it explicitly supports;
4. every location it intends to change currently holds either its stock value or the value it would write;
5. the application is stopped before its backing file is touched;
6. every write is read back and compared;
7. the replacement process survives eight seconds, otherwise the original bytes and preload state are restored and the application is started again.

Point 5 is not a nicety. Writing an executable's backing file while its pages are mapped can kill the process with `SIGBUS`, and the failure looks nothing like a patching bug.

Point 7 is what makes the whole approach safe to experiment with: the worst realistic outcome is a few seconds of stock interface, not a device that needs recovering.

Re-inserting a drive into an already-patched session is cheap by design. The orchestrator restarts the application only for a location still holding its stock value, or a module whose runtime part is not already live. Everything else is recognised as done and skipped, so the interface neither freezes nor rescans.

The performance core still writes its diagnostic log to a path chosen for compatibility with existing tooling, reachable only with the diagnostic shell module enabled.

---

## 3. Changing a binary you did not write

Some features cannot be done from a preloaded library and need the application's own machine code changed. The rule for all of them is the same, and it is the most important idea in this codebase:

> Read the location first. If it does not hold exactly the bytes we expect, **stop**. Never write, never guess, never "try anyway".

A binary that does not match is a different binary. It might be a firmware revision we have not studied, or a corrupted copy. Either way the safe response is to refuse, and every patch path (on the device, offline, and under emulation) implements that same guard and reads the value back after writing.

Each patch is stated twice: once for the device and once for the offline tool. A test fails the build if the two ever disagree, because two copies of a constant that drift apart is how you end up writing the right bytes to the wrong place.

### A worked example: longer beat jumps

The jump feature moves playback by a number of beats. Extending its maximum touches five separate things, which is typical. A user-visible number is rarely stored in one place:

| | What changes |
| --- | --- |
| A | the jump distances themselves |
| B | the guard that decides whether a jump is allowed (jumps pads will be off when what's left is shorter in the jump direction) |
| C | the threshold that lights the corresponding indicator |
| D | which images the pads display |
| E | a branch that made repeated presses wait for the beat grid |

The interesting part is A. The new value cannot be encoded as an immediate by the floating-point instruction at that site, so the patch loads the constant through a general register, moves it into the FPU, and converts the negative-path magnitude calculation to single precision. Every jump distance involved is exactly representable in single precision, which is what makes that conversion safe rather than merely convenient.

D is a compromise worth admitting: the shipped display resources contain no image with an arrow for 32 beats jump, so the patch reuses a non-directional image from another page. The jog display is untouched. It is driven by a separate controller with its own glyph set, which has nothing suitable.

---

## 4. The display

This section records the original firmware investigation and rendering approach. For current panel ownership, touch behavior and module boundaries, use the [runtime framework](#doc-runtime-framework), [performance tab matrix](#doc-performance-tab-matrix). Historical geometry or refresh experiments below are not a substitute for a fresh device check.

### Extending the image table

The application draws from a table of several thousand fixed-size image records. Every draw call resolves an image by index through one lookup function, and that function rejects any index at or past the table's declared count. To show our own artwork we need entries that do not exist.

The obvious approach, hooking the lookup function, was tried and rejected. That function runs continuously from the rendering path, so patching it while the process is live opens a window where the code is half-written. The result crashed shortly after activation. (The fallback worked correctly and restored the stock application, which is the only reason that experiment was cheap.)

What works instead touches nothing hot:

1. Before the application starts, one guarded instruction is rewritten so the declared table size is larger.
2. At startup the hook allocates a second, larger table.
3. Every original record is copied across, with its pixel offsets adjusted so it still points at the original artwork.
4. Our own records occupy the new entries past the end.
5. Only when the whole table is ready is the global pointer swapped, in one atomic write.

The original artwork and indices are never modified. A model of the relocation verifies every copied record as well as the new ones.

**The mistake this replaced is instructive.** An earlier attempt reused a block of indices that looked unused. They were not: they were the colour swatches for the source selector, and the display literally read "Aqua", "Blue", "Default". Because drawing surfaces are decoded and cached, overwriting the pixels late could never be made deterministic. Two apparently unrelated bugs turned out to be one collision: leaks into the source screen, and colour names appearing in performance mode.

### The bitmap font

The player's fonts are flat arrays of fixed-size cells, one per glyph, in codepoint order. No header, no offset table, no metrics.

| | Main Latin font |
| --- | --- |
| Row stride | 7 bytes |
| Cell size | 14 x 27 pixels |
| Bytes per cell | 189 |
| Glyphs | 422, covering Latin, Greek and Cyrillic |
| Index | codepoint - 32, so index 0 is the space character |

Pixels are 4 bits each, two per byte, leftmost pixel in the high nibble. The value is coverage from 0 to 15, plain anti-aliasing with no palette. That is where the sixteen grey levels visible throughout the interface come from.

```python
STRIDE, HEIGHT, WIDTH = 7, 27, 14
CELL = STRIDE * HEIGHT

def coverage(data, codepoint):
    """Return HEIGHT rows of WIDTH coverage values, each 0..15."""
    base = (codepoint - 0x20) * CELL
    rows = []
    for row in range(HEIGHT):
        line = []
        for x in range(WIDTH):
            index = base + row * STRIDE + x // 2
            byte = data[index] if index < len(data) else 0
            line.append(byte >> 4 if x % 2 == 0 else byte & 0x0F)
        rows.append(line)
    return rows
```

The file is 42 bytes shorter than 422 cells would be: the final glyph's trailing blank rows are simply not stored, so a reader must zero-fill the tail. A sibling font uses the same scheme with a different stride, which tells you this is a house format with one fixed size per file rather than a one-off.

**What the file does not contain is advance widths.** Glyphs sit left-aligned in their cell with the remainder blank, so proportional spacing has to come from somewhere else, in this case a metrics function reached through a table populated at runtime. Since that table is filled in dynamically, its contents cannot be recovered by reading the binary; you would have to observe it running. Deriving the advance from the ink extent plus a fixed side bearing is a usable approximation, but visibly tight on pairs like `Y -` and `+1`.

### Matching the typeface

The face is Helvetica Neue LT W1G. That is identified rather than guessed, from two independent artefacts that agree: the desktop library software declares that family in its own interface graphics, and "W1G" is the vendor's World 1 Glyph set (Latin, Greek and Cyrillic), which is exactly the repertoire of the font file. The face is licensed and not redistributable, so our label builder approximates it with a system cut instead of bundling it.

The approximation is fitted, not eyeballed. Fourteen captions in the shipped artwork segment cleanly into individual letters along blank columns, giving ground truth for nineteen capitals. Cap height is a consistent 16 pixels with round letters overshooting to 17, itself confirmation that these are real font renderings rather than hand-drawn artwork. Sweeping weight against size over that ground truth and scoring mean per-pixel error picks Regular at 22 points, clearly ahead of the neighbours.

An earlier fit chose Light at 24. It had been scored on whole-word bounding boxes, which is a weak signal: weight and size trade off against each other and still match a box. Per-glyph pixel error does not have that failure mode.

### Reusing the host's typeface at run time, and why it does not work

Nothing in the drawing code sets a font. A control wears whichever face the model it was cloned from was drawn in, so the theory was that picking the right model *is* the typography, and there were two candidates:

- **A pad label**, captured on its way into the text renderer before a live panel replaces that same draw, upgraded once to one carrying a fill since that is a real button rather than a caption.
- **A header glyph**, twice the size, as a fallback.

The first of those does not exist. The pad subtree issues no text draw at all: twelve subtrees draw text and `0x17`/`0x18` are not among them, because those stock labels are images. So the capture never fires, the fallback is what every control was lettered in, and it is twice the size the row wants. Two measurements settled it, the second being that four different donor glyphs all rendered at 19 pixels: nothing about a clone selects a face.

The row is therefore lettered from artwork of our own, one image per character, composed at draw time -- see the pad row's own section below. A cloned text model is still what a filled rectangle is cut from, because it carries the renderer and window attachment; it just no longer pretends to carry a typeface.

The row itself is painted from the pane backdrop, which opens once per pass over the row rather than once per intercepted call. Draws elsewhere in that subtree are the stock furniture the panel stands in for and are dropped; draws *outside* it belong to the vendor and reach the renderer untouched. Keying that test on the deck's window instead of the widget subtree is what used to swallow unrelated labels elsewhere on screen.

### The palette question, and the way round it

The stock colours are known, measured off the shipped artwork: a two-pixel frame, a selected fill with black glyphs, an inactive state with grey glyphs. What was never established is the encoding the *glyph's* colour field wants.

The text renderer decodes that field three different ways, choosing by the pixel format of the window it is drawing into, which it reads from the window rather than from the glyph. One branch takes the low byte alone, one the whole word, one unpacks a packed 24-bit value into 5/6/5. Measured against the real layers: one interpretation painted magenta lettering on green, another painted green, and sweeping all 256 low-byte values moved the green channel alone without ever lifting red or blue off zero.

The question is now avoided rather than answered, and that is the better outcome. Lettering is artwork, so the ink colour is a property of the image and no field has to be encoded to set it. What the row still writes is a *fill*, and the background field of a text draw does land: `0xff9000` was written into it and rendered for as long as the stems strip existed. So a control is a filled rectangle in a known colour with artwork drawn over it, and the colour comes out of the artwork file rather than out of a constant, so the fill and the ink it sits behind are one measurement.

The pressed state the touch layer tracks now has something to paint itself with, which it did not before: the artwork carries a set of glyphs per ground, and a press selects one.

### The pad row

The strip where KEY and STEMS draw their controls is one region, y 521..560 on screen and y 21..59 in the pad window's own coordinates, spanning x 19..613 within each deck's half. Deck one is widget subtree `0x17` and deck two `0x18`, and each is its own 640 wide window: a box is placed in the coordinates of the window it is drawn into, while a touch arrives in screen coordinates. Getting those two confused is the standing trap here.

A feature does not draw the row. It declares what its controls are -- a button, a toggle, a stepper, a slider -- with a weight each, and the core solves the row into rectangles, paints them and hit-tests them from that one set. The solver is `rx3_pad_layout.h`, deliberately free of player types, globals and libc so that it compiles on a computer and can be run against the preview's copy of it. Everything else about a control is a callback: what it says, whether it is lit, what it does.

There are two ways a touch can reach the row and only one is used. The player's six Beat FX touch objects report press and release for a rectangle each, which is convenient and caps the row at three controls per deck, because there are six of them and two decks. The other is the coordinate solver, which reports every event of a gesture once a press has been claimed. The row uses the second, so it can carry as many controls as it likes, track a drag, and tell a release inside a control from one that slid off it first. The six objects are parked off screen while a custom panel is up and handed back untouched on the way out, which is what keeps a native action from firing in the gaps between controls -- the one place the row declines a touch and lets it through.

Repainting is a request, not a paint. Anything may set `performance_refresh_pending`; the renderer's own thread drains it and holds a one second window at 100 ms intervals, because a single repaint loses a race the player starts on its own. Painting from the input path instead is a stall, and the row does not do it.

Lettering is artwork. `build_labels.py` renders one image per character on each ground, and the deck composes a string from that atlas at draw time. Whole captions were tried and cannot spell what the row says: the KEY centre carries a key and a move, `*3A +2`, which is twenty-four tonalities times twenty-five transpositions. The cells are colour-keyed on the pixels the ink never touched, so an anti-aliased edge -- a blend of ink and the ground it was drawn on -- survives, and a letter whose ink overflows its advance is not erased by the letter after it.

### On-screen messages

`EMERGENCY LOOP` is not special. It is one entry in a table of on-screen notices the player raises for itself, alongside `PC FULL`, `OVERCURRENT`, `DATABASE UNFOUND`, `QUANTIZE LIMITED` and dozens more. The mechanism is `ui::CautionManager`, and the binary is not stripped, so all of it is readable.

The entry point has a text parameter:

    ui::Caution::set(bool show, uif::UiObject::Channel deck, unsigned short const *text) const

That signature is misleading on firmware 1.19. Decompiled `ui::Caution::set` at `0x0032b374` forwards the text only to `BrowseUiIf::SetCautionID_StatusforBrowseMode` for its special status caution. The native status and Browse painters (`0x00195084`, `0x00194640`) select text by ID through `NS_GetString`, not from that argument. On this renderer, the initial `uif::MsgManager::refMainMsgManager` route reaches a `__cxa_throw` in `0x0000fba8`. Calling `set` is unsafe here. `ui::Caution::getText` at `0x002bb794` can read the object's stored pointer at `+0x1c`, but changing that pointer would not make the ID-based painter use it.

The player builds 72 `ui::Caution` objects in one static initialiser, each 32 bytes, and keeps a pointer to each in a table. A caution carries a service code as its first field, encoded as the code reads: `A008` is `0xa008`, `B051` is `0xb051`. Its placement is fixed at construction, in four shapes -- `CautionOnTop`, `CautionOnInfo`, `CautionOnBrowse`, and the plain base -- and the info-bar ones carry a life in milliseconds, 500 to 3000. The `B003` object associated with `EMERGENCY LOOP` is constructed as a base caution with info placement in `ui::CautionObj::_GLOBAL__sub_I_unsetCautions` at `0x00018e6c`.

**Twenty of the seventy-two are constructed and then never referenced anywhere else in the binary**, so the player never raises them. Counting the literal pools alone is not enough to establish that: four more are reached through `movw`/`movt` pairs, and `B046` and `B059` look unused until those are counted too. An earlier implementation borrowed `B051`, an info-bar notice with a three second life and no other reader.

The earlier B051 borrowing was deliberate. Constructing a caution means modelling a C++ object with bitfields and multiple inheritance, and a wrong field is a frozen player. That is not hypothetical here: a build predating this repository had caution workers of its own, and the only record of them is the line that disabled them, in `tools/rx3_runtime/patch_r38_ui.py`, kept in the tag `snapshot/before-cleanup` -- "invoking that path froze rbp". The cause was never written down. The current boot notice uses the renderer-owned native top strip instead of this caution path.

### The player's language

One byte, `gUtilityLanguageNo`, and it counts from one. The Utility row that renders the setting reads it and subtracts one before indexing, which is the off-by-one to respect: a table that counts from zero and a byte that counts from one differ by exactly one language.

Eighteen, in this order:

| 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| ENGLISH | FRANCAIS | DEUTSCH | ITALIANO | NEDERLANDS | ESPANOL |

| 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|
| Russian | Korean | Chinese simplified | Chinese traditional | Japanese | PORTUGUES |

| 13 | 14 | 15 | 16 | 17 | 18 |
|---|---|---|---|---|---|
| SVENSKA | CESTINA | MAGYAR | DANSK | Greek | TURKCE |

The names are the player's own, read from the choices array the Utility row points at. Two arrays in the binary begin with a pointer to `ENGLISH`; the second is a coincidence in unrelated data, and the strings after it are noise. The one to read is the array the row itself uses.

Note what the shipped font covers. The main face is Latin, Greek and Cyrillic; Korean, Japanese and both Chinese sets come from a separate font. The player renders its own notices in all eighteen, so this path should reach both faces, but a message in a CJK language has not been seen on a deck.

The mod's own notices live in `mod/modules/core/rx3_messages.h`, one line per language in this order, written as UTF-16 literals so they stay readable. A language left out falls back to English, which is what the selection does with a short table.

### Two sizes of one face

One more thing that costs an afternoon if you miss it: **there are two sizes of the same face in play.** The font file is a condensed cut, roughly half the width and slightly taller, used for live text like track titles. The captions beside the effect controls are pre-rendered artwork in the normal width. A label meant to sit in that row must match the artwork, not the font file.

---

## 5. Front-panel input

Every physical control reports a 16-bit code. The complete list was recovered **statically**: one function maps each code to a human-readable name for diagnostics, so decompiling it and resolving the string pointers yields the whole table without pressing a single button.

The decompiler folds some branches into range comparisons rather than equalities, so six codes were re-read from their guard conditions rather than inferred. As an independent check, the extraction reproduced the two pad codes that had already been established much earlier by a completely different route.

This replaced a far worse plan. Mapping the panel by capturing traffic on the internal bus needs one press per control, a person standing at the machine, and a synchronisation window that is easy to miss. Two attempts failed on exactly that. Reading the table is one offline pass with no hardware involved.

Bus capture keeps one use: it alone tells you *which bit of which frame* carries a control. But you do not need that to *inject* input. The handlers take an input object whose layout is known: a 16-bit code, a channel selecting which deck, and a press/release flag. Synthesising one is enough.

The complete code table lives in [Appendix A](#appendix-a-front-panel-codes).

---

## 6. Stems

The computer separates the selected parts before a set. The RX3 reads a prepared package and mixes its PCM with the original track; it does not run a separator. The current preparation path emits VOCAL and DRUMS when available, with INST reconstructed from the original mix. The supported package and role rules are in [stem-package.md](#doc-stem-package); older `RX3STM1` sidecars remain a reader compatibility path, not the format to produce for new tracks.

### Playback and controls

The runtime loads and verifies a package before publishing its roles to the deck. A malformed package is refused as a unit. Each deck keeps its own selection; both decks share a memory budget. On the default Slip Loop layout, pads 5, 6 and 7 address INST, VOCAL and DRUMS, while pad 8 remains native. The STEM PADS option (1-3 + ECHO OUT) moves the roles to pads 1, 2 and 3 and lets pads 5, 6 and 7 echo the same roles out; pads 4 and 8 remain native. The STEMS touch panel can toggle or adjust the available roles. The [module guide](mod/modules/stems/README.md) records user behavior; the [panel contract](#doc-runtime-framework--panels-buttons-and-sliders-api-version-3) records ownership and gesture rules. Integrated playback, transitions and the complete two-deck memory budget still need physical acceptance.

### Package and waveforms

`RX3PKG2` frames 44.1 kHz stereo PCM, embedded waveforms and a manifest. The source track remains necessary for the full mix. The package has a 512 MiB size cap and verifies its entries before use. The current detailed waveform member uses `RX3WAV3` for Blue, RGB and PWV7/3Band at 150 columns per second for each audible selection. A missing or incompatible waveform falls back to native display; it does not invalidate valid audio. Exact layouts, old version handling and rejection conditions belong to [stem-package.md](#doc-stem-package) and [waveform-formats.md](#doc-waveform-formats).

### Preparation, reuse and proof

The host preparation path checks source identity and processing provenance before reusing PCM or completing a package. A successful preparation publishes a verified package atomically, preserving a prior valid package on failure. [Migration](#doc-stems-migration) covers compatible v0.5.2 material. Imported stems need explicit alignment and listening checks; a matching file name or source hash alone does not certify audio quality.


---

## 7. Key shift

The engine measurements below describe the earlier implementation and their named test signals. Current deck metadata, Key Sync rules and unresolved hardware cases are in [transposition.md](#doc-transposition) and [the Key Shift module guide](mod/modules/keyshift/README.md).

The player has no key shift, and that absence is real rather than hidden: a reachability census over all 17,745 functions in the binary found no dormant subsystem waiting to be switched on. So this is built rather than unlocked.

### Two engines, picked by direction

The firmware *does* contain a complete granular pitch shifter, the `Pitch` beat effect. It is excellent in one direction and poor in the other. Our own shifter is the mirror image. So each direction gets whichever engine wins it.

Share of output energy still on the intended note, measured on a 440 Hz tone:

| Semitones | -12 | -7 | -5 | +5 | +7 | +12 |
| --- | --- | --- | --- | --- | --- | --- |
| The firmware's shifter | - | 99.9% | 99.9% | 52.7% | **15.8%** | 84.6% |
| Ours | 43.6% | 69.4% | 99.7% | 99.0% | **97.3%** | 93.8% |

The asymmetry is structural, not a bug in either. Raising pitch has to *repeat* material, 0.414 s of source per second of output at +6 semitones, and that is where grain splices become audible. Lowering pitch skips material instead, which is far more forgiving. Both engines are driven at the exact equal-tempered ratio, and the result lands within ±0.7 cents across the range.

### Where the pitch stage sits, and where it must not

It hooks the deck's playback blocks, 64 to 512 frames at a time, and both of them, because the second replaces the first while Master Tempo is on. Hooking only the first made the shift *vanish* under Master Tempo rather than sound wrong, which is a much harder bug to read.

It deliberately does **not** sit on the buffer read that stems use. That read is random-access, shared with the analysis scan, and measured on hardware only 13.6% of its calls continue where the previous one stopped: two thirds re-read an overlapping position and a fifth move backwards. A shifter carrying a sequential grain cursor cannot live there, and the audible result was a stutter.

Stem mixing is indifferent to that access pattern because it is addressed by absolute frame position, which is exactly why the two features hook different places. This is the clearest example in the codebase of *where* a hook goes being determined by measurement rather than convenience.

### Driving the firmware's engine

Two parameters matter, and one of them cost a long debugging session:

- **Depth**, fixed at the exact unity point of the effect's percentage curve, where its shift speed equals the requested percentage and the mix is fully wet. The constructor leaves it at zero, which is total bypass: the effect runs and never moves a sample. That is why key shift first appeared completely dead.
- **Percentage**, carrying the semitone. The usable range covers exactly -12 to +12. Percentages are integers here, so each semitone takes the closest one; the worst case is -9 semitones, 13 cents flat.

The engine also sizes its working buffers from a frame count set at initialisation, so that field has to cover the largest block the hook can pass, not the audio device's block size.

### Our shifter

Self-contained: no libc, no libm, no allocation. Two read heads walk a history ring at the pitch ratio, half a grain apart, each windowed and cubically interpolated. Every design value in it was measured, and three findings are worth repeating because each one looks like a detail and is not:

- **Splices are aligned by correlation.** Without it, crossfading segments whose phases disagree forces a phase slew, and a phase slew *is* a frequency error. The whole shift came out at 97.9% of what was asked, 36 cents flat at -12.
- **Grain size depends on direction**, 512 frames up against 2048 down. Against an impulse train of eight hits at +7 semitones, a 2048-frame grain returns sixteen, every hit doubled, where 512 returns nine.
- **The crossfade stays amplitude-complementary.** The power-complementary alternative removes about a decibel of pumping on sustained noise and costs four spurious onsets, which is the worse trade.

Two artefacts remain, both inherent to time-domain shifting: roughly 2 dB of level ripple above the input's own on broadband material, and occasional transient doubling when raising pitch. Removing them needs a phase vocoder, and cost is not the obstacle: the current stage measures 4 µs against a 1451 µs block budget, with correlation bursts at 314 µs.

### Measuring both

Off the device, with both harnesses printing the same columns so the two can be read side by side. The first runs the firmware's real ARM code under emulation; the second compiles our shifter for the host. Neither is in this repository. Both are kept with the emulator, which is not published, along with the rest of the scripts that model the player rather than build for it.

```sh
emulate_pitch.py <application> --quality
measure_shifter.py
```

---

## 8. Faster decoder polling

Not a patch at all. After startup, a module sends two commands to the application's own debug console on a loopback UDP port, changing the decoder thread's sleep interval from 1 ms to 0.1 ms per deck.

The setting is volatile, alters neither flash nor the executable, and disappears on power off. It costs CPU and guarantees no particular reduction in end-to-end latency. It reduces one specific source of it. Failure is logged and does not stop the runtime.

---

## 9. Building and running

Nothing here is installable through a package manager. There is no packaging metadata and no console script; every entry point is invoked as a path.

### Make targets

| Target | Effect |
| --- | --- |
| `make help` | print the target list (the default) |
| `make hook` | cross-compile the ARM hook and assert the resulting binary |
| `make overcue-audio` | build the optional native audio helper for experimental OverCue export |
| `make autoexec KEY=<path>` | build the runtime image; `KEY` is required and must exist |
| `make app` | run the desktop application from source |
| `make new-module ID=<id> CATEGORY=<category> [NAME=<name>] [CORE=1]` | scaffold a module with a manifest, shell contract and README |
| `make test` | run the unit tests |
| `make preflight` | inspect every publishable file |
| `make clean` | remove the build directory and nothing else |

`PYTHON` defaults to `python3`, `BUILD_DIR` to `build`, `FIRMWARE` to `1.19`, `CC` to `clang` unless the environment sets it. `FIRMWARE` is the version an operator reads in the deck's menu, and it selects which modules go on the drive: each module's manifest lists the versions it is built against. `MODULES` empty means "the manifest defaults".

### The desktop application

The current application uses one webview window. Its navigation covers USB, Tutorial, Modules, Samples, Logo, Stems, Install the mod and Settings; some are sections within the same screen rather than separate windows. The UI contract is the checked source below, not a screen count from an older release.

| File | Contents |
| --- | --- |
| `app/ui/shell.py` | window and `--self-test` entry point |
| `app/ui/bridge.py` | methods exposed to the webview |
| `app/ui/web/index.html` | interface markup |
| `app/ui/web/app.css` | layout and appearance |
| `app/ui/web/app.js`, `components.js` | navigation, shared components and jobs |
| `app/ui/web/samples.js`, `logo.js`, `stems.js` | feature screens |
| `app/ui/web/i18n.js`, `app/localization/en.json`, `fr.json` | translation plumbing and visible copy |

**No screen holds engine logic.** They call `bridge.Bridge`, which calls `app/services/`, which drives `app/runtime/` and `app/stems/`. That is why the command line and the packager produce identical results without duplicating anything, and why a test can hold the whole surface with no window.

Two rules are easy to break and the result is invisible to whoever broke it.

**Arguments cross the bridge positionally.** The window packs what JavaScript passed into a list and calls the method with it, so a method taking `**kwargs` can never be reached with any of them set: it silently runs at its defaults. Anything richer than a scalar is one dict parameter, reduced to the keys it knows before a service sees it.

Appearance values and contrast rules belong in `app/ui/web/app.css`; `app/ui/web/design-audit/verify_ui.py` holds the measured checks. Re-run them after a visual change rather than assuming an older measurement still holds.

Progress is polled through `job_status()`, not pushed. The bridge and services define job ownership and cancellation; consult their current code before changing concurrent work.

```sh
make app                          # or: python3 app/ui/shell.py
```

### Command-line tools

Build a runtime with specific modules:

```sh
python3 -m app.runtime.cli build --firmware 1.19 \
  --patch beatjump-32bars --patch stems \
  --key /path/to/keyfile --output build
```

`--patch` repeats; omitting it selects every module whose manifest sets `default`. `--prebuilt-hook` accepts an already-compiled hook instead of invoking the compiler.

Build and inspect a runtime image:

```sh
python3 app/firmware/firmware_image.py autoexec \
  build/runtime build/autoexec.bin --key /path/to/keyfile
python3 app/firmware/firmware_image.py verify-autoexec \
  build/autoexec.bin --key /path/to/keyfile
```

The Stems screen and import paths use the shared services in `app/stems/`. A script can call `write_stem` in `app/stems/stem.py`; use the package API for complete `.rx3stem` publication.

### Environment variables

| Variable | Read by | Effect |
| --- | --- | --- |
| `RX3_SEPARATOR` | Stems preparation | path to a separator binary, instead of searching |
| `RX3_FFMPEG` | Stems preparation | path to FFmpeg; used as given, a missing filter is reported rather than worked around |
| `RX3_STEM_STUDIO_HOME` | Stems preparation | overrides the managed runtime and model cache location |
| `RX3_PREBUILT_HOOK` | packaging | path to the compiled hook; required when packaging, with no fallback |
| `RX3_KEY` | `make autoexec` and the application | path of the key file, outside the repository; `KEY=` on the make command line wins |
| `RX3_KEYSHIFT`, `RX3_STEMWAVE`, `RX3_THEME`, `RX3_LOGO`, `RX3_SEARCH_LATIN`, `RX3_SAMPLES_DIR`, `RX3_SAMPLES_CONFIG`, `RX3_LOG_FILE` | the hook, exported by each module's `module.sh` | switches that feature on, or names its directory or file; the names are typed by hand on both sides, so a rename touches both |
| `RX3_TAB_DELAY_MS`, `RX3_RENDER_PROBE` | the hook, when set by hand | diagnostics: delays the tab draw, or logs what the renderer is asked to paint |
| `RX3_STEMS_DIR` | on-device stems module | overrides the stem directory |
| `DECODER_SLEEP_NS` | on-device decoder module | overrides the polling interval |
| `CC` | build | compiler for the ARM hook |

### Prerequisites

| Component | Version | Notes |
| --- | --- | --- |
| Python | 3.12 in CI | no floor is declared or enforced |
| `cryptography`, `pycdlib` | pinned | `pycdlib` is imported lazily, with an external fallback |
| Clang and LLD | any recent | needed to compile the hook |
| FFmpeg | any complete build | must carry the `aformat`, `apad`, `aresample`, `astats`, `atrim` and `volume` filters |

Stem separation additionally needs a host Python between 3.10 and 3.13 to seed its own environment; that range is enforced in code. The separator and FFmpeg run as subprocesses, so no separation dependency is linked into the release archive. Which accelerator an environment was built for is recorded beside it, because a CPU-only build cannot be accelerated after the fact.

Cross-compilation flags:

```text
--target=arm-linux-gnueabi -march=armv7-a -marm -mfloat-abi=softfp -mfpu=neon
-fPIC -fno-stack-protector -fno-builtin-memcmp -fno-builtin-bcmp
-O2 -Wall -Wextra -Werror
-fuse-ld=lld -shared -nostdlib -Wl,--hash-style=sysv -Wl,--build-id=none
```

### Supported binaries

Five application checksums are accepted. Two are established here: firmware 1.19 stock and firmware 1.20 stock, each hashed from the player binary in that update. The other three were registered before this record was kept and their builds are not identified. An unlisted checksum aborts before anything is modified. This is the same refuse-rather-than-guess rule as every patch site.

### On the root password

The runtime does not need one. During filesystem analysis, on 10 August 2026, the stock password hash was found to use a legacy algorithm with no adaptive work factor that considers only the first eight characters, and it fell in about three minutes. Neither the hash nor the plaintext is published. Only the optional remote-shell module, disabled by default, uses the stock account at all.

The finding has not been reported to the manufacturer, and no report is planned. It is recorded here so that the state of it is not left to inference: what is written above is the whole of what this project has done with it.

### Build directory policy

`build/` is ignored by Git and generated by Make, Cargo, preview tools and packaging checks. `make clean` removes it. The working `build/librx3_core.so` and optional `build/overcue-audio/release/rx3-overcue-audio` can be rebuilt with `make hook` and `make overcue-audio`; neither is source or hardware evidence. Dated engineering findings belong in this reference; the acceptance plan and session records belong under `docs/acceptance/`. Keep private binaries and raw captures in `local/`.

---

## Appendix A: front-panel codes

Recovered statically as described in [section 5](#5-front-panel-input). Codes are 16-bit values carried in the input object; the channel selects the deck.

### Pad mode selectors

| Code | Control |
| --- | --- |
| `0x4113` | Hot Cue |
| `0x4114` | Beat Loop |
| `0x4115` | Slip Loop |
| `0x4116` | Beat Jump |

### Performance pads

Pads 1 to 8 occupy consecutive codes from `0x4117` to `0x411e`. These are physical input codes, independent of which current module owns a pad in a selected mode. The current Stems mapping is described in [section 6](#playback-and-controls).

### Browse controls

These travel a different path from the pads: a table pumped by the interface cycle rather than the deck's own handlers, which is why they respond even when the deck is not started.

| Index | Control |
| --- | --- |
| 4 | Source |
| 5 | Browse |
| 6 | Tag List |
| 7 | Playlist |
| 8 | Search |
| 10 | Menu / Utility (a long press, held up to three seconds) |
| 11 | Rotary encoder push |
| 12, 13 | Load, deck 1 and deck 2 |
| 17 | Back |

Menu is worth calling out: the handler measures how long the key is held, so tapping it is a *different gesture*, not a faster one.

### COLOR FX buttons

Names from `PcControlKeyData::keyCode2Text` and `allinone_debug::button`; `EupRxDataCheck::checkOtherData` sends each press through `IKeyManager::sendKey` twice, for channels 1 and 2. The EUP bit is the frame's logical byte 90 (firmware offset `0x59` after the 32-bit swap). LED IDs are those `Mixer::checkLedStat` blinks for the selected type.

| Code | Button | EUP bit | LED ID | `EnSoundColorFxType` |
| --- | --- | --- | --- | --- |
| `0x50a1` | SPACE | `0x08` | 46 | 5 |
| `0x50a2` | DUB ECHO | `0x40` | 43 | 4 |
| `0x50a3` | SWEEP | `0x20` | 42 | 3 |
| `0x50a4` | NOISE | `0x80` | 44 | 2 |
| `0x50a5` | CRUSH | not traced | 45, by elimination | 6 |
| `0x50a6` | FILTER | `0x10` | 41 | 1 |

`0x50a7` is the COLOR knob (an analogue value, not a button).

<a id="doc-beatfx-eq"></a>
## Appendix B: FX FREQUENCY

Static evidence on rbp 1.19 (SHA-256 `60bcbd8876116bf09f0d8f747f95d7c7d3081ebd39d6fe14d56005a22f7f3b09`), ELF symbols and ARM disassembly; no hardware run yet. The module is `beatfx-eq`; the core owns every hook below.

**Effect path.** `MixerChannel::updateFilter` and `MasterOutChannel::update` call, on the bus BEAT FX is assigned to, `BeatEffectManager::copyMusicData(const Float2 *, int)` (`0x0008af50`, Roll and Slip Roll record ahead) and then `BeatEffectManager::operateBeatEffect(Float2 *, int, bool)` (`0x0008a52c`, in place, the effect mixes its own direct sound). The core's BEAT FX stage rewrites a copy of the first and wraps the second: `send` before the effect, `ret` after it.

**Routing, as on the DJM-900NXS2, A9 and V10 FX FREQUENCY.** The block is split into LOW, MID and HIGH; the lit bands go to the effect, the dark ones are added back after it, so they skip both the effect and its own direct mix. All three lit leaves the block untouched. Pioneer's manuals say a lit band receives the effect and give no crossover frequencies.

**Crossover.** The player's isolator split, `IsolatorCoeffs_AllinOne` at `0x0042a6f8`, installed by the `Isolator` constructor at `0x000ba978`: biquads at about 284 Hz and 4649 Hz (fs 44100), Q 0.7071068, each run twice. LOW = LP284^2, MID = LP4649^2(HP284^2), HIGH = HP4649^2. The three bands sum flat within -0.040 to +0.0002 dB from 20 Hz to 20 kHz, with the crossover's phase. Band changes ramp linearly over 145 frames (the isolator's `SMOOTHING_TIME`, 3.3 ms). Whether a DJM uses the same split is not known.

**Controls.** SPACE, DUB ECHO and SWEEP (`0x50a1`..`0x50a3`) are consumed before the player sees them, so `MixerChInnards::onEv_ColorFxSW` (`0x002d3684`) never selects their COLOR FX. Their LEDs are forced after `Mixer::checkLedStat` (`0x002d0874`) with `uif::Led::setForceState` (`0x0033e4a0`): `setState` ranks BLINK over OFF over ON and keeps the first, so it cannot turn a lit COLOR FX LED off.

**Emulator check (1.19).** Image `bb35d44d` (core, beatfx-eq, logging); a test track of three equal sines (60 Hz, 1 kHz, 10 kHz) on deck 1; BEAT FX ECHO on MASTER, LEVEL/DEPTH at maximum. Tone amplitudes at the output, each the same over four readings after about 10 s of audio:

| State | 60 Hz | 1 kHz | 10 kHz |
| --- | --- | --- | --- |
| BEAT FX off | 0.0119 | 0.0119 | 0.0119 |
| ECHO, all lit | 0.0083 | 0.0396 | 0.0312 |
| SPACE dark (LOW dry) | 0.0118 | 0.0394 | 0.0312 |
| SWEEP dark (HIGH dry) | 0.0084 | 0.0396 | 0.0121 |
| DUB ECHO dark (MID dry) | 0.0082 | 0.0121 | 0.0306 |
| ECHO, all lit again | 0.0082 | 0.0396 | 0.0312 |

Each press also flips one steady bit of the LED frame (EUP TX byte 19: SPACE `0x20`, DUB ECHO `0x04`, SWEEP `0x02`). The emulator's channel 2 is silent with or without the module, and its idle panel frame holds LEVEL/DEPTH (`0x448f`, wire bytes `0x4c`/`0x4d`) at zero; CH SELECT is wire `0x5a` bits 2-4 (0 is MASTER), BEAT FX ON wire `0x5b` bit `0x04`.

**Not established.** CPU cost on the deck (two crossovers, 16 biquads per stereo frame); the native block size (the stage copies at most 4096 frames); effect tails and Roll on hardware; a switch of the BEAT FX channel while a band is dark briefly continues the previous bus's filter state.

<!-- BEGIN INTEGRATED DOCS -->
## Complete documents migrated from `docs/`

Each section below incorporates a former engineering document. French source material is rendered in English, and headings and internal links have been adjusted for this file. Source markers and hashes identify the pre-consolidation originals, not the edited text below. Historical findings retain their original date and evidence level. The hardware acceptance booklet is maintained separately in [ACCEPTANCE.md](docs/acceptance/0.6.0/ACCEPTANCE.md).

<a id="doc-adr-0001-restructure-in-place"></a>
### ADR-0001: Restructure the desktop application in place behind a verified application boundary

<!-- source: docs/adr/0001-restructure-in-place.md | sha256: 2ed191479a474817bdb5d938f6fc1864c13ae8244be30d8f6b1f16cbdc1e64f8 -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

**Status:** Proposed, amended after independent review; not approved for implementation
**Date:** 2026-09-27
**Deciders:** François Brille
**Scope:** Desktop application, its public operations, workers and packaging. No redesign of the C runtime and no change to on-drive formats.

<a id="doc-adr-0001-restructure-in-place--context"></a>
##### Context

The desktop application is about 12,500 Python lines under `app/`, including a 1,169-line bridge exposing 57 public operations. It uses pywebview, Python services and engines, separately provisioned inference dependencies, and PyInstaller. At review time HEAD was `256596cbdb8b2fb59a1a52c342fa9de51918c4a8`, but extensive staged, unstaged and untracked changes mean HEAD alone does not identify the reviewed code. Capture the working-tree baseline before implementation.

The bridge contains application policy, engine calls, serialization and task scheduling. Four cancellation exception classes coexist. The stems import graph contains cycles across audition, importing, package, waveform and cache. The page loads nine global scripts. These are structural problems; changing the implementation language or the window shell does not resolve them by itself.

Existing tests remain useful but are not a complete behavioral oracle. At review time the suite ran 329 tests with one failure and two skips. The failure is `test_ui_setting_events_and_persistence`, in `tests/key_sync_settings.cjs`, reading `hidden` from an undefined element. The source self-test passes with 57 operations. Neither result validates the packaged UI, all supported operating systems, inference accelerators or playback on the RX3. The stems tests pin implementation internals with more than 50 `patch.object` calls (54 in `test_stems*.py` alone), which is a review signal, not a reason to delete them.

The existing exclusive task slot is valuable but narrower than first claimed. It is local to a Bridge instance. `mod_remove` (bridge.py:505), `samples_activate` (bridge.py:723) and `samples_remove` (bridge.py:728) reach mutating services while that slot is occupied, `drive_report` writes a probe file on the drive (services/drive.py:79), and `runtime/cli.py` invokes the build engine directly. Preserving `_claim` alone does not establish exclusion across all writers or application processes.

The desktop produces data consumed by the deck even when the C sources are unchanged. File structure, PCM properties, manifests, waveform interpretation and settings compatibility remain acceptance requirements. Local fixtures, real exports, packaged desktop workflows and hardware playback establish different parts of that evidence.

<a id="doc-adr-0001-restructure-in-place--decision"></a>
##### Decision

Retain Python, pywebview and PyInstaller for this restructuring. Introduce a typed, explicit application boundary and migrate one feature at a time. Keep existing behavior unless a defect and its intended correction are explicitly recorded. Reconsider the shell in a separate ADR only after a representative prototype demonstrates a useful improvement.

Do not combine code relocation with automatic relocation of installed data. First centralize path resolution while retaining existing physical locations. A physical data migration requires its own recovery and compatibility design.

The intended layout is:

```text
contract/              standard request/result schemas and operation metadata
app/
  platform/            paths, packaged resources, cancellation, owned processes,
                       tool discovery, diagnostic logging and process locks
  jobs/                exclusive task runner, identity, state and progress
  services/            application use cases and shared GUI/CLI entry points
  stems/               engines and formats, with an acyclic dependency graph
  samples/ ...         other engines and formats
  localization/        Message, LocalizedError and catalogs
  ui/
    shell.py           window creation and lifecycle binding
    host.py            native dialogs and file-manager actions, if extraction helps
    bridge.py          explicit dispatch, request validation and one serialization point
    web/               modular source, one folder per screen, shared client
```

`platform` names OS-facing facilities explicitly and distinguishes them from the embedded `mod/modules/core`. It must not become a catch-all business layer. No dependency injection container, CQRS or generic plugin system is introduced. Explicit arguments or small protocols at filesystem, process and inference boundaries are allowed where they make behavior testable.

<a id="doc-adr-0001-restructure-in-place--application-boundary-and-contracts"></a>
###### Application boundary and contracts

- Use an explicit operation registry. Adding a public Python helper must not expose a new operation automatically. Separate application operations from host actions such as file selection and Reveal.
- Keep one authoritative contract definition. Prefer standard JSON Schema for transport requests and results, validated through an established Python validator and used to generate JS type declarations and a typed client. Validate this choice on two representative operations before applying it to all 57; do not build a custom schema language or general code generator.
- Pass one named request object through pywebview rather than long positional argument lists. Temporary adapters preserve existing callers while each feature migrates; remove them when its callers and tests have migrated.
- Define nullability, defaults, numeric bounds, allowed enum values, unknown-field behavior and stable error codes. Structural validation does not replace filesystem checks or application invariants in services. CLI callers must enforce the same invariants.
- Use a consistent success/error envelope. Keep `Message` and `LocalizedError` machine-readable until the existing localization serialization boundary. Unexpected errors return a neutral localized message and a diagnostic identifier; sanitized stack traces remain in local logs, never in the page.
- Results are typed per operation, including task results discriminated by operation. A common envelope must not flatten build results, sample exports and per-track stems outcomes into an untyped dictionary.
- Generate and actually check the frontend client types, for example with checked JavaScript and `tsc --noEmit`. Type declaration generation alone proves nothing about callers. CI verifies generated files are current and checks representative serialized responses against the schemas.
- Fixtures, defaults and UI mocks derive from, or are checked against, the same contract definitions, so a drifting mock fails in CI instead of hiding a mismatch.
- Backend validation stays authoritative. The UI may use the same constraints for immediate feedback; removing all frontend validation is not a goal.

<a id="doc-adr-0001-restructure-in-place--tasks-exclusion-and-cancellation"></a>
###### Tasks, exclusion and cancellation

- Preserve one exclusive long-running task at a time. This restructuring introduces no queue, resume framework or concurrent preparation feature.
- Centralize all operations that can conflict with publication, including synchronous removal and activation. Admission and mutation must share a guard; checking an idle flag before a separate write is insufficient. Classify operations by actual side effects, since even `drive_report` writes a probe file.
- Add a shared interprocess exclusion mechanism for mutating GUI and CLI entry points, or explicitly enforce a single writer process. Internal service composition must not reacquire the guard recursively. Document the scope and its limits concerning external programs.
- Extract the generic cancellation primitive and owned-process control from `stems` to a neutral package. `jobs` must not depend on the stems engine. One cancellation exception and token do not imply that every operation owns subprocesses.
- Give each task a stable identity. Scope status, cancellation and progress updates to that identity so a delayed update cannot modify the next task.
- Specify transitions from running to cancelling and a terminal state. Cancellation is a request, not evidence of termination. Release the task slot only after workers, process trees and file handles are cleaned up, including on launch failure and window closure.
- Define progress as a localized stage, a fraction in `[0, 1]` or `null`, and typed detail. Distinguish per-stage from overall progress. Convert existing percentage callbacks through explicit adapters and permit returning to indeterminate progress.
- Preserve commit boundaries. Do not insert cancellation checkpoints into a publication sequence where interruption would make its reported outcome false. Per-track results must identify already committed outputs and remaining failures after cancellation or partial success.
- Scheduling threads belong to the task runner. Service use cases stay callable synchronously for tests and CLI execution; engine-managed worker pools and preview-server lifecycles remain explicitly owned resources.

<a id="doc-adr-0001-restructure-in-place--stems-dependency-structure-and-tests"></a>
###### Stems dependency structure and tests

Separate low-level format readers and writers and shared audio primitives from orchestration. Readers must not import publication workflows, waveform generation or audition orchestration. Move multi-engine workflows into application services or clearly identified orchestration modules. Preserve the persistent inference worker, its framed protocol, model reuse and disposal after failure.

Add behavioral characterization before moving each responsibility. Keep the precise low-level tests for PCM, binary formats, hashes, cache provenance, timing, frame counts and publication failures. Replace implementation-coupled mocks only when equivalent observable behavior is covered. Do not rewrite the implementation and its expected test output together merely to restore a green suite, because that can erase regressions from the assertions.

Use deterministic byte comparisons where output is deterministic; normalize documented volatile metadata before comparisons elsewhere. Real inference comparisons need recorded model hashes, package versions, accelerator and appropriate numerical tolerances. Successful mocked service calls are not proof of inference or audio parity.

<a id="doc-adr-0001-restructure-in-place--paths-and-installed-data"></a>
###### Paths and installed data

Centralize path and resource discovery without changing storage on the first pass. Preserve explicit environment overrides, external runtime precedence, existing model caches, sample project asset references and saved webview preferences. Keep different lifecycles for configuration, persistent user data, caches, logs and managed runtimes, even if they share a product namespace.

Do not treat renaming an existing virtual environment as a directory migration. Installed scripts can contain absolute interpreter paths, and Python documents virtual environments as generally non-portable. Reuse the old environment in place, or rebuild it at its final destination and validate it before switching the recorded location. Retain reusable models and the previous working environment until success. See the [Python venv documentation](https://docs.python.org/3/library/venv.html#how-venvs-work).

If consolidation is later justified, make it versioned, idempotent and recoverable after interruption. Define conflict precedence, free-space checks, verification before switching, rollback compatibility and treatment of absolute paths inside sample projects. Do not silently delete old data or trigger a multi-gigabyte download just to simplify the directory tree. Update user-facing folder-removal instructions if their scope changes.

<a id="doc-adr-0001-restructure-in-place--frontend-and-packaging"></a>
###### Frontend and packaging

Convert one screen at a time using a shared transport client and explicit imports. Preserve localization behavior, settings persistence, preview audio and UI outcomes. Native dialogs remain shell concerns; they do not become business services simply to make the bridge smaller.

The current shell loads a `file://` URL (shell.py:125), and native ES module loading has origin and CORS constraints there, so choose and validate the asset transport before converting all scripts. A small reproducible build that bundles modular source into local static assets is a reasonable initial option because it preserves the current origin and the saved browser state. A local HTTP asset server is another option, but requires explicit persistence and access-scope decisions. Neither option requires a frontend framework. See [JavaScript module loading constraints](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Guide/Modules) and the [pywebview API](https://pywebview.flowrl.com/api/).

Update packaging as part of this change: the PyInstaller spec copies only files directly under `web/` (packaging/toolkit.spec:50), so screen subdirectories would be silently omitted. Package generated schemas, client assets, worker scripts and transitive frontend resources deliberately, excluding audit tooling. Extend the self-test to verify the declared asset set and run a real packaged-webview startup test, because scanning HTML `src` and `href` attributes does not execute JS or discover its transitive imports.

<a id="doc-adr-0001-restructure-in-place--options-considered"></a>
##### Options considered

| Option | Assessment | Decision |
|---|---|---|
| Python restructuring with current shell | Preserves working engines and permits incremental verification. Medium risk overall; publication, task control and data migration deserve separate gates. | Chosen |
| Full Rust rewrite | Reimplements orchestration and requires a proven strategy for the current models and inference runtimes. Structure could improve, but language choice provides no automatic parity. | Rejected for current scope |
| Tauri with Python sidecar now | Adds process lifecycle, IPC, crash handling and per-platform packaging while the existing structural problems remain. | Deferred |
| Electron | Provides a bundled browser runtime, which can improve rendering consistency, but adds distribution and maintenance costs while retaining Python inference needs. | No demonstrated requirement |

Earlier drafts promised a static 10 MB binary, instant startup and about a week of porting work. Those figures were not measured and are removed. Tauri uses system webviews and a process architecture, a Python sidecar may itself be packaged with PyInstaller, and signed Windows applications can still encounter reputation warnings. See [Tauri sidecars](https://v2.tauri.app/develop/sidecar/), the [process model](https://v2.tauri.app/concept/process-model/) and [Windows signing](https://v2.tauri.app/distribute/sign/windows/).

A shell change is assessed on measured startup time, installed application size separately from models and runtimes, memory use, installation success, update reliability, native integration and maintenance cost. Python-to-Rust performance gains require profiling of actual bottlenecks; compiled inference does not imply every Python processing stage has negligible cost.

<a id="doc-adr-0001-restructure-in-place--implementation-sequence-and-acceptance-gates"></a>
##### Implementation sequence and acceptance gates

These are dependent milestones with small reversible changes inside each one, not independent bulk edits. Every behavior change is identified separately from structural movement.

| Milestone | Work | Required evidence before continuing |
|---|---|---|
| 0. Baseline | Identify the working-tree snapshot; resolve or explicitly isolate the existing UI-test failure; inventory operations, writers, data roots, outputs and runtime versions. | Reproducible baseline, relevant behavioral fixtures, documented remaining validation gaps. |
| 1. Boundary pilot | Specify request, error, progress and result envelopes; migrate module selection and one long-running build use case through the service boundary with temporary adapters. | Existing callers remain compatible; valid and invalid requests and serialized responses are checked; JS callers are type-checked. |
| 2. Execution control | Extract generic cancellation and process ownership and the task runner; apply admission control to all conflicting mutations and GUI and CLI writers. | Concurrent launch, synchronous mutation, second-process exclusion, early cancellation, launch failure, cleanup and close tests. |
| 3. Application API | Move remaining business rules from the bridge into services one feature at a time; relocate sample draft orchestration; migrate contracts and remove adapters by feature. | Operation parity, service-level behavior and no engine-to-service or engine-to-UI imports. Host operations are separately identified. |
| 4. Stems internals | Extract pure format and audio primitives, break cycles, split settings, catalogue and provisioning responsibilities and remove proven unused code. | Characterization exists before each move; format, PCM, cache, worker and interruption checks pass. Profile representative workloads. |
| 5. Platform policy | Centralize data, resource and tool resolution while preserving existing locations and runtime precedence. | Legacy installs, overrides, managed and external runtime detection and packaged resource discovery behave as specified. No physical migration in this milestone. |
| 6. Modular frontend | Migrate shared infrastructure and screens; choose module delivery; update asset packaging and replace source-position tests with behavior tests. | Packaged startup, settings persistence, six-screen workflows, preview audio and localization on the supported webview and OS matrix. |

Physical data consolidation and a shell replacement are separate optional follow-up decisions. Neither is required for this ADR to be complete. Any shell prototype must cover dialogs, worker startup and failure, cancellation, window closure, preview streaming, persisted settings and signed distribution on the target platforms.

<a id="doc-adr-0001-restructure-in-place--consequences"></a>
##### Consequences

- New operations have an explicit contract and reuse existing services and task infrastructure.
- The shell boundary becomes narrower and easier to replace, but transport contracts do not eliminate OS integration, distribution or lifecycle work.
- Test coverage grows at behavior boundaries while the precise low-level tests remain. A green suite is evidence within its exercised scope, not a hardware guarantee.
- Installed data remains usable throughout the code restructuring. Migration complexity is paid only if a separate benefit justifies it.
- No change to the player-facing files or their semantics is implicit in this restructuring. Any intended format or DSP change requires its own decision and acceptance evidence.

<a id="doc-adr-0001-restructure-in-place--action-items"></a>
##### Action items

1. [ ] Review and accept this amended decision and its milestone gates.
2. [ ] Record a reproducible baseline and investigate the current UI-test failure.
3. [ ] Inventory all mutating entry points and specify their admission policy.
4. [ ] Implement and validate the boundary pilot before selecting contract-generation tooling for the whole surface.
5. [ ] Complete milestones 2 through 6 in independently reviewable changes.
6. [ ] Record packaged desktop results separately from fixture and hardware results.
7. [ ] Open a separate data-migration or shell ADR only when evidence justifies it.

---

<a id="doc-adr-0002-live-settings-and-fault-containment"></a>
### ADR-0002: Live settings, interactive Utility rows and runtime fault containment

**Status:** Accepted, reduced; layer 1 (settings file), layer 2 (editable Utility rows) and layer 4 (relaunch) built and checked in the emulator; layer 3 (containment inside `rbp`) dropped; hardware measurements pending
**Date:** 2026-11-08
**Deciders:** François Brille
**Scope:** The C core (`librx3_core.so`), the module contract, `mod/autoexec.sh` and a new resident watcher, the desktop app's drive writer. Inspired by AZ-MODS for the XDJ-AZ (issue #50), whose source is GPL-3.0-only: only ideas and documented behaviour are reused, no code.

<a id="doc-adr-0002-live-settings-and-fault-containment--context"></a>
##### Context

A DJ cannot change anything on the deck today. Module settings reach `rbp` as environment variables that it reads once at start (`mod/modules/samples/module.sh`: "rbp reads its environment once"), so every change means a new image or a restart. Utility already shows an RX3 TOOLKIT section (`core/firmware/rx3_utility.h`, read-only rows from `RX3_UTILITY_ROWS`, at most 25) and one interactive row, DISPLAY MODE (`theme-white/rx3_theme_utility.h`), which proves that a Utility row can change a setting live.

Every module runs inside `rbp`. A fault in module code kills the player, and with it the deck audio. Facts established on 2026-11-08:

| Fact | Evidence |
| --- | --- |
| Nothing relaunches `rbp` after it dies. | Stock `pdj/apl_start` (1.19) starts `/root/pdj/rbp &` once. `mod/autoexec.sh` relaunches only while it handles an insertion. A runtime crash leaves the deck silent until a power cycle. |
| `rbp` already contains faults the same way this ADR proposes. | `exception_initialize` (0x175980) stores the caller's tid and calls `set_signal_handler` (0x175870), which installs `signal_handler` (0x1757b0) for SIGILL, SIGTRAP, SIGBUS and SIGSEGV (sa_flags 0, empty mask) and saves the previous actions. The caller then runs `__sigsetjmp` and the risky call; `exception_deinitialize` (0x1757dc) restores the saved actions. 11 call sites, all DeviceSQL: `DBMCtrl_PageManagerOpen`, `DBSMain_OnHistoryCmd`, `djeplGetNewSearchResult_Content`, and others. |
| `rbp`'s handler hangs other threads. | `signal_handler` compares `vget_tid()` with the one saved tid and calls `siglongjmp` only on a match; otherwise it returns, and the faulting instruction runs again: a fault in another thread while a DeviceSQL call is guarded becomes an endless fault loop, not a crash. The saved tid and the saved actions are single globals, so two threads overlapping in guarded calls can leave `rbp`'s handler installed after both have left. |
| Other handlers. | SIGALRM (`create_timer`, `set_timer_handler`), SIGPIPE (juce `NamedPipe::openInternal`), SIGINT and SIGQUIT saved around `vfork` in `common::Shell::exec_system`. |
| The building blocks are imported. | `rbp` 1.19 imports `sigaction`, `sigprocmask`, `sigemptyset`, `sigaddset`, `__sigsetjmp`, `siglongjmp`, `signal`. The core already issues raw `svc 0` system calls (`core/firmware/rx3_patch.c`), so `gettid`, `sigaltstack` or `tgkill` need no new libc import. |
| 1.20 is identical here. | 1.19 (`cf309238...`) and 1.20 (`3513d34b...`) differ in three bytes, at file offsets 0x37181c, 0x4d7cf8 and 0x4d7d7c, far from 0x175870-0x1759e0. |
| Hook entry points. | About 45 direct `install_hook` sites on main (core services and the stems, theme-white, keyshift, key-match, now-playing and search-latin modules) plus the core's own dispatch of descriptor callbacks (`track_will_load`, `track_did_load`, `audio_started`, `text_observed`, providers, panels). Replacements take at most 6 arguments (`local_record` 6, `hooked_timestretch_manager` 5, all others 4 or fewer). |

<a id="doc-adr-0002-live-settings-and-fault-containment--decision"></a>
##### Decision

Three layers are built, settings and menu first (François, 2026-11-08). The fourth, fault containment inside `rbp`, was dropped the same day to keep the design simple (François: keep it simple); the relaunch alone keeps a crash from ending the set.

**1. Settings file on the USB drive.** One `key = value` text file on the drive, `RX3_RUNTIME/settings.cfg` (François, 2026-11-08: beside the display word, the sample banks and the logs), with a `version = 1` line, `#` comments, unknown keys kept, last duplicate wins, CR ignored, 64 KB at most. Keys are `<module>.<key>`. The drive is the source of truth and the options leave the image: a drive without the file runs with the defaults. Nothing is written to the deck's persistent storage, so "drive out, deck stock" still holds. Layer 1 is shell-side only (François, 2026-11-08): `module_setting` in `mod/lib/module-api.sh` reads the file as data at each insertion, the module validates the value, and the environment stays the transport to `rbp`. The desktop app writes the file before the image, changing only its own keys and keeping every other line; a file the deck would not read is left untouched and stops the build with a message. First keys: `key-sync.range`, `key-sync.mode`, `key-match.rules`, `browse-columns.column`, `theme-white.mode` (the older `RX3_RUNTIME/display` word still counts when that key is absent). Layer 2 adds what live changes need, as built on 2026-11-08 (see layer 2).

**2. Interactive Utility rows.** The RX3 TOOLKIT rows become choice rows built like DISPLAY MODE (the same stock row words and guards); a commit is read from the row by the core's watcher thread, wherever the row sits. Each module that honours `module_disabled_by_switch` gets an ON/OFF row, followed while it runs by the options its manifest declares (`settings`: key, deck label in English, environment name, live, closed list of choices); the build turns the declarations into `modules/settings` and the shell into `RX3_UTILITY_ROWS`, within the existing 25-row limit and with no help text. Decided by François, 2026-11-08: ON/OFF writes `<module>.enabled = off` and applies at the next insertion until layer 3's gate makes it live; KEY SYNC range and mode and the KEY MATCH rules are live (served by `services->settings->value()`, read from each module's `tick()`), the third BROWSE column applies at the next insertion. A row waiting for the next insertion reads "AFTER REPLUG". The core leaves every key the DJ touched in `/tmp/rx3-settings.pending` two seconds after the last change; a small shell loop left by `core_after_launch` for the insertion (the seed of layer 4's watcher) merges it into `settings.cfg` like the desktop app does and never rewrites a file the deck would not read. Two departures from the first draft: labels are English only, as the rest of Utility; and the write is not held until no deck plays, because the core has no play-state accessor yet. One small write per batch of changes is assumed harmless next to the play history the deck already writes; this is measured on hardware before release.

**3. Fault containment inside `rbp`: dropped.** The draft wrapped every module entry in `__sigsetjmp(env, 0)`, installed a SIGSEGV/SIGBUS/SIGILL/SIGFPE handler that jumped back and gated the module, and hooked `rbp`'s own `signal_handler` (0x1757b0). Module code is reached through its own hooks (18), the descriptor callbacks, the callbacks it registers with the core's services (panels, BROWSE markers, images, text colour, audio stages, often per glyph or per audio block) and its own threads; covering all of them touches most of the code base, a jump skips the module's cleanup and can leave a firmware lock held, and the cost on hot paths was never measured. A first lot covering only the hooks and descriptor callbacks would still leave most of the risky code outside. Not worth it until a module is seen to crash on hardware; then containment, if any, is scoped to that module.

**4. Relaunch after a crash.** The small loop layer 2 leaves running for each insertion (`session_watcher` in `mod/lib/module-api.sh`, started by `core_after_launch` with the player's pid) also watches `rbp` once a second. When the player dies it is relaunched as it was through the orchestrator's own `launch_rbp` and `announce_media`; a second death within `RBP_CRASH_WINDOW` (600 s) relaunches it without the mods' preload (the guarded words stay: they only widen the image ID range and change beat-jump constants, which stock `rbp` ignores or runs fine with); a third death leaves it stopped. While an insertion holds `/tmp/rx3-runtime.lock` the player may be stopped on purpose, so the loop does nothing; a newer insertion's token ends the old loop, checked again after each sleep. The loop ends when the drive is removed. Audio stops for the relaunch time and the decks are empty afterwards; the DJ can then turn the suspect module OFF in Utility. The core's existing safety nets (`write_guarded`, readiness markers, rollback) are unchanged.

<a id="doc-adr-0002-live-settings-and-fault-containment--limits"></a>
##### Limits accepted

- A crash still cuts the audio: several seconds on the emulator, not measured on hardware, plus reloading the tracks.
- The module that crashed is not named; the DJ chooses what to turn off.
- A player that hangs instead of dying is not detected.
- Once the drive is removed nothing watches the player.
- Live Utility changes saved during the session apply to a relaunched player only from the next insertion: the relaunch reuses the environment of the insertion.

<a id="doc-adr-0002-live-settings-and-fault-containment--options-considered"></a>
##### Options considered

| Option | Why not chosen |
| --- | --- |
| Containment inside `rbp` (sigsetjmp at every module entry, a signal handler, a hook on `rbp`'s handler). | Touches most of the code base for partial coverage, with failure modes (skipped cleanup, held firmware locks) that are hard to test. Dropped for the relaunch alone (AZ-MODS's crash-loop guard). |
| Generic assembly thunk in `install_hook` that sets the recovery point. | Must re-pass an unknown number of stack arguments; the census shows a C macro with the real signature is enough. |
| Unhooking a faulted module live. | The hook service forbids hot unload, and REFERENCES records half-written windows when patching live code. A gate gives the same effect with no code change in `rbp`. |
| Settings on the deck (`/root/settings`), as AZ-MODS does. | Breaks "drive out, deck stock" and writes persistent deck storage. Rejected by François, 2026-11-08. |
| Dynamic third-party modules (an SDK loading `.so` files). | `rx3_module_api.h` is a static composition contract, not a stable ABI. Out of scope; revisit once the gate and the settings index exist. |

<a id="doc-adr-0002-live-settings-and-fault-containment--consequences"></a>
##### Consequences

- A module declares the options it shows in Utility, and applies `live` ones from `tick()`.
- The orchestrator stops being a run-and-exit script: one small shell loop stays for each insertion.
- The drive gets one more writer during a set: one small write a couple of seconds after the last Utility change.

<a id="doc-adr-0002-live-settings-and-fault-containment--validation"></a>
##### Validation

Host tests: settings parser and merge (version, size, unknown keys, duplicates, corrupt file refused and kept), Utility rows and live values (C, host build), the round trip of every declared choice through its module's shell, relaunch decisions (as it was, without the mods, stopped) and the loop standing aside while an insertion holds the lock. Emulator, firmware 1.19, 2026-11-08: Utility rows edited and saved on the drive, applied after a reinsertion; `kill -9 rbp` three times: relaunched with the core (LIGHT, KEY tab), then without the mods (stock DARK), then left stopped; a reinsertion that restarts the player causes no extra launch and the new loop relaunches the new player. Hardware: the same by ear, the relaunch time, and a drive write during playback.

<a id="doc-adr-0002-live-settings-and-fault-containment--step-0"></a>
##### Step 0 measurements

Emulator, 2026-11-08: firmware 1.19 sysroot, test image v1 ee72153 (core, keyshift, stems, theme-white and ten other modules), the default stick with "DO IT" loaded and playing on DECK 1. Guest commands through the emulator's `cmd sh` verb (rx3-emulator branch `work/guest-shell-verb`). Captures: `local/runtime-guard/step0/` (private). QEMU runs at about a quarter of the deck's speed, so emulator times are upper bounds.

| Measurement | Result | Consequence |
| --- | --- | --- |
| Signals caught by `rbp` | `SigCgt` 0x180000000 (only 32 and 33, glibc's internal thread signals), `SigIgn` 0x1006 (SIGINT, SIGQUIT, SIGPIPE), `SigBlk` 0, at idle and over 600 samples every 50 ms during SOURCE, browse, load and playback. No DeviceSQL guard window was caught at that rate. | Outside DeviceSQL calls a SIGSEGV takes the default action and kills `rbp`: the core's handler is the only one most of the time. |
| Threads | 75. Audio output `JuceALSA` is SCHED_FIFO 99 on CPU 3; `UiMain`, `TouchPanel`, `JogCom:1/2`, `GpioManager` FIFO 98; `Player:0`, `Player:1` SCHED_RR 35; DeviceSQL tasks (`DB_*`, `DBSMain_Tsk`, `DBComm_Tsk-*`) RR 15-21; `gui_task` RR 24; `Tot_LoadTASK` x2 RR 33. List: `threads-idle.txt`. | `apl_start` sets `kernel.sched_rt_runtime_us=-1`, so a FIFO 99 thread caught in `rbp`'s fault loop (tid mismatch) would hold CPU 3 for good. Hooking `signal_handler` would have been required for containment, which was dropped. Which thread runs each of our hooks is inferred from names, not traced. |
| Relaunch cost | `kill -9` with DO IT playing: process gone 0.48 s, new `rbp` alive 0.69 s, USB channels open 7.85 s, drive announced 7.95 s. HOME then painted in LIGHT with the KEY and STEMS tabs (core active again), both decks "Not Loaded."; reloading DO IT and PLAY gave sound again (RMS 0.0184, as before the kill). | Layer 4 works with the existing `launch_rbp` and `announce_media` steps; on the deck, expect a few seconds of silence plus the DJ's reload. Hardware time not measured. |

Still open: the relaunch time on hardware, and the effect of a drive write during playback from the same drive (hardware only).

<a id="doc-adr-0002-live-settings-and-fault-containment--actions"></a>
##### Actions

1. [x] Step 0: static evidence and emulator measurements. [ ] Hot-path cost and hardware measurements.
2. [x] Settings file on the drive, written by the app, read by the modules (layer 1, shell-side).
3. [x] Manifest declarations, settings index, core settings service and editable RX3 TOOLKIT rows, saved to the drive by a small resident loop (layer 2; emulator 1.19, not yet on hardware). Unblocks the layout option of PR #52. [ ] Drive write during playback measured on hardware.
4. [-] Gate, wrappers, handler and hook on `signal_handler` (layer 3): dropped, see layer 3.
5. [x] Relaunch after a crash and fallback without the mods (layer 4, reduced; emulator only).
6. [ ] Hardware: relaunch time, drive write during playback, a full set.

---

<a id="doc-browse-scroll-performance"></a>
### BROWSE: reduction of repeated readings during scroll

<!-- source: docs/browse-scroll-performance.md | sha256: 7f45022046dec6863141474b466b675a1769e1db658c899f0edfc46c7445a89a -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

<a id="doc-browse-scroll-performance--current-correction-native-local-metadata"></a>
##### Current correction: native local metadata

The 29 September emulator follow-up isolated the extra per-track request/response streams: ten expired rows added about 872 ms before their page could be displayed. Increasing the timeout only postponed the pause.

The core now observes `DBSMain_ListBufGetContents` and `DBSMain_ListBufRec2CommCmd`. On the database server task, it copies artist, duration, BPM and key for the records being returned from a local rekordbox USB database. The client only reads bounded snapshots; neither the renderer nor another thread calls into that database connection. A page generation prevents reuse of an earlier server snapshot, including when clearing storage would contend with a reader. Drive identity, database kind and the local/remote connection flag separate sources. Remote and unsupported records retain the native metadata fallback.

The existing 32-entry client cache retains source/row/settings invalidation and retries failed reads. Unchanged exported metadata no longer expires by wall clock. A fresh local snapshot can update a cached record even when its title is unchanged. Colours and harmonic compatibility are still recomputed rather than cached. Server snapshots add approximately 9 KiB; allocation remains bounded. The counters distinguish server preparation time from client processing time, so a shift of work is not reported as a free speedup.

`ConvertRKey2RStr` consumes its DBCCmd input string, even for numeric values. The new snapshot path formats BPM and duration without calling it or allocating a native string. Native stream formatting keeps its original ownership rules.

Tests cover copied values, two drives with the same track ID, snapshot replacement, unknown keys, numeric rounding, allocation ownership and idle/clock changes.

<a id="doc-browse-scroll-performance--earlier-diagnosis-superseded-cache-timeout"></a>
##### Earlier diagnosis (superseded cache timeout)

<a id="doc-browse-scroll-performance--retour-matriel-du-29-septembre"></a>
##### Material return of 29 September

The scroll remains slow on the RX3, according to François' first essay. The gain
therefore does not validate a perceptible improvement. A building
diagnostic add meters and timings.

<a id="doc-browse-scroll-performance--diagnostic-et-porte"></a>
##### Diagnosis and scope

The target symptom is slow displacement in the list, not scrolling
horizontal text long. 60 ms interval and two seconds break
remain unchanged.

The line hook reconstructed at most fourteen tracks per message. Before
patch, each track triggered a reading of its metadata for the
column added/preserved, even if it was present on the previous page.
Additional key could also be requested for Key Match or
Key column. The local disassembly of `dbcl GetNewKeyID` shows an allocation,
a request sending and a reply waiting: this is not a simple access to
A table in memory.

This additional cost is demonstrated in the code and in a host bank. **Its share in the
* Other possible costs
remain rendering, native requests, USB support and creation of surfaces
of text. No promise of image frequency arises from the number of queries.

<a id="doc-browse-scroll-performance--correctif"></a>
##### Correctif

`core/services/rx3 browse.c` keeps 32 tracks raw metadata in
34 304 fixed bytes. It does not create any additional thread or dynamic allowance
and does not move any database access to rendering.

- Reuse requires the same context, object and basic connection, index
source, depth, sorting, requested fields, track ID and native line content.
- Each successful reading expires after 30,000 ms, without renewal on a hit.
An unobserved change in metadata can therefore remain visible until
expiry and next native update; the cache does not force a
Refreshing the screen after 30 seconds.
- Changes in track key, invalidation of a deck, rejected pages
or off track list and the removal of a provider invalidate the generation.
Worker alone changes entries; other callbacks only uncrement
an atomic generation.
- Incomplete streams, formatting failures, unknown keys/lookup failures and
clock failures do not remain frozen in the cache.
- MASTER, compatibility rules and colors are recalculated with each message;
no green/yellow/orange/red classification is cached.
- Without any additional key or column, no metadata request
is added. A purely tonal column does not open the full flow of fields.

The same IDs of a new key must never inherit indefinitely
values of the previous one. Connection/source range and short expiration
reduce this risk; the case of native reuse of the same objects after removal
and reintegration must be checked on the reader. The first page, the pages without
recovery and expired values retain the cost of native reading.

<a id="doc-browse-scroll-performance--reproduction-hte"></a>
##### Reproduction hôte

`tests/test browse performance.py` compiles the real service C by replacing its
firmware calls by doubles that count access and provide data
separate by track ID. No mapping to a firmware address is created on the Mac.

Deterministic scenario: 100 successive windows of 14 tracks, advancing from a
track, with a simulated clock moving 8 ms per window. These 800 ms are one
**Simulation parameter**, not a scrolling or calculation measurement.

| Access added by the service | Before | After |
|---|---:|---:|
| Metadata requests | 1 400 | 113 |
| Key requests | 1 400 | 113 |
| All these applications | 2 800 | 226 |

91.9 per cent reduction in this scenario. After the first window, only the new
piece requires information. Slower navigation beyond expiration
produce more readings; This is voluntary to limit seniority.

The tests also cover: return to a track, restricted eviction, change of
source/context/connexion/depth/tri/fields, line content changed,
publication/key invalidation, change of time, counter wrap,
interrupted stream, formatting failure and key request alone. Browse tests
cover sorting, preservation of native filters and markers, and
l’ownership des hooks et des chaînes.

```sh
.venv/bin/python -m unittest discover -s tests -p 'test_browse*.py'
make hook
make test PYTHON=.venv/bin/python
make preflight
```

<a id="doc-browse-scroll-performance--mesure-matrielle--mener"></a>
##### Physical action

Reuse BR-09 from the [acceptance cases](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-cas-de-test), with the
same firmware, export, support, sorting and settings on the buildings before/after.
Archive both hashs. No material gain is reported before this measure.

1. Pick up the stock drive, then the previous candidate, then the corrected candidate.
Check PID, core mapping and readiness for each build. Deployment
is not done during a mix in progress.
2. For everyone: Browse Columns alone (BPM), Key Match alone with MASTER known,
then both; Finish with the full profile and two reading decks.
3. Film the wheel and screen: 30 slow pins spaced more than a second,
30 steps at about 5 Hz, then a quick scroll of 100 positions and a return.
Repeat three times. Counting the gestures actually made, not only
those requested, and compare lines/IDs travelled.
4. Measuring time gestures → visible selection, total time, p50/p95 and worse gel;
simultaneously record audio and a CPU/light memory telemetry.
Separate cold first page, scrolling over and large jumps.
5. Check for correction of values and colors after change of MASTER,
Transposition, sorting, filter, category and USB drive, including same track IDs
between two exports. Confirm physical loading operation.
6. If no gain appears, do not blindly elongate the TTL: instrument the
native calls and rendering to measure the dominant cause before the continuation.

Status: local patch; hardware validation pending. Roadmap remains
« In progress ».

<a id="doc-browse-scroll-performance--deuxime-retour-matriel-du-29-septembre"></a>
##### Second material return of 29 September

Scrolling remains judged slow. The track of the candidate `e36fe0...` measures
6 list answers, 745 ms of added processing, 35 field readings,
22 new entries and 12 expirations, in a single cache context.
The average cost added is 21.3 ms per field reading. This quotient is
not an isolated measure of the time of each call, nor of the full screen latency.
There is no additional key request in this trace.

The initial delay of a second caused revisions at the normal rate of
the wheel. Next candidate increases absolute limit to 30 seconds keeping
Source, context, line and configuration invalidations. Compromise: one
metadata modification without invalidation event can remain in cache
up to this limit, then until the next list answer.
First readings remain synchronous; This change therefore does not demonstrate
resolution of all the slowness. The local test now covers the guts
spaced 1.2 seconds with 21 ms by missing reading, and not only one
Fast synthetic scanning. RX3 validation always required.

---

<a id="doc-extract-initramfs"></a>
### Getting a root filesystem from the published GPL sources

<!-- source: docs/extract-initramfs.md | sha256: be5a9951f718b5ca516b658d98c0a0d9f13bde3718a8124adee05a9508afb38a -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

The app does this for you when it needs the key: see [Install the mod](README.md#5-install-the-mod) in the README. This page is the same path by hand, for anyone who prefers to run it themselves or wants the whole filesystem rather than the key alone.

The XDJ-RX3 source package is distributed as two ZIP files:

```text
A9BEE4F7-6932-4E11-8D9F-5288F5F79EC2.zip
57CB205B-D45A-4143-BC09-22D8400074C2.zip
```

Each ZIP contains one part of a split `tar.bz2` archive. Reassemble the two parts, extract the tree, and the filesystem archive is already in it: for reading the filesystem, there is nothing to compile.

```text
ZIP files
   ↓
split .tar.bz2 parts
   ↓
reassembled .tar.bz2
   ↓
source tree
   ↓
initramfs.tar.gz          already in the tree — section 5
   ↓
root filesystem
```

Every step of that path is ordinary archive handling, so **macOS, Linux and Windows all do it natively**. `make_rootfs` produces the same archive from the sources instead; it is the one step that wants a Linux environment, it is section 6, and it is only for changing what goes into the filesystem.

---

<a id="doc-extract-initramfs--1-extract-the-two-zip-files"></a>
##### 1. Extract the two ZIP files

The ZIP files use **Deflate64**, so 7-Zip is recommended.

<a id="doc-extract-initramfs--macos"></a>
###### macOS

Install 7-Zip:

```bash
brew install sevenzip
```

Create a working directory and extract both files:

```bash
mkdir rx3-source
cd rx3-source

7zz x ../A9BEE4F7-6932-4E11-8D9F-5288F5F79EC2.zip
7zz x ../57CB205B-D45A-4143-BC09-22D8400074C2.zip
```

<a id="doc-extract-initramfs--linux"></a>
###### Linux

Install 7-Zip.

Debian / Ubuntu:

```bash
sudo apt update
sudo apt install 7zip
```

Fedora:

```bash
sudo dnf install 7zip
```

Then extract both files:

```bash
mkdir rx3-source
cd rx3-source

7zz x ../A9BEE4F7-6932-4E11-8D9F-5288F5F79EC2.zip
7zz x ../57CB205B-D45A-4143-BC09-22D8400074C2.zip
```

On some distributions, the executable may be named `7z` instead of `7zz`.

<a id="doc-extract-initramfs--windows"></a>
###### Windows

Install 7-Zip, then open PowerShell in the directory containing the ZIP files.

```powershell
mkdir rx3-source
cd rx3-source

& "C:\Program Files\7-Zip\7z.exe" x ..\A9BEE4F7-6932-4E11-8D9F-5288F5F79EC2.zip
& "C:\Program Files\7-Zip\7z.exe" x ..\57CB205B-D45A-4143-BC09-22D8400074C2.zip
```

After extraction, you should have:

```text
pioneerdj_xdj_rx3.tar.bz2.00
pioneerdj_xdj_rx3.tar.bz2.01
```

---

<a id="doc-extract-initramfs--2-reassemble-the-split-archive"></a>
##### 2. Reassemble the split archive

The two files are consecutive parts of the same `tar.bz2` archive.

<a id="doc-extract-initramfs--macos--linux"></a>
###### macOS / Linux

```bash
cat \
  pioneerdj_xdj_rx3.tar.bz2.00 \
  pioneerdj_xdj_rx3.tar.bz2.01 \
  > pioneerdj_xdj_rx3.tar.bz2
```

<a id="doc-extract-initramfs--windows-2"></a>
###### Windows

Using `cmd.exe`:

```cmd
copy /b pioneerdj_xdj_rx3.tar.bz2.00+pioneerdj_xdj_rx3.tar.bz2.01 pioneerdj_xdj_rx3.tar.bz2
```

---

<a id="doc-extract-initramfs--3-verify-the-reconstructed-archive"></a>
##### 3. Verify the reconstructed archive

This step is optional but recommended.

<a id="doc-extract-initramfs--macos--linux-2"></a>
###### macOS / Linux

```bash
bzip2 -tv pioneerdj_xdj_rx3.tar.bz2
```

Expected output:

```text
pioneerdj_xdj_rx3.tar.bz2: ok
```

<a id="doc-extract-initramfs--windows-3"></a>
###### Windows

Using 7-Zip:

```powershell
& "C:\Program Files\7-Zip\7z.exe" t pioneerdj_xdj_rx3.tar.bz2
```

Expected output:

```text
Everything is Ok
```

---

<a id="doc-extract-initramfs--4-extract-the-reconstructed-archive"></a>
##### 4. Extract the reconstructed archive

<a id="doc-extract-initramfs--macos--linux-3"></a>
###### macOS / Linux

```bash
mkdir source
tar -xjf pioneerdj_xdj_rx3.tar.bz2 -C source
cd source
```

<a id="doc-extract-initramfs--windows-4"></a>
###### Windows

Recent Windows versions include `tar`:

```powershell
mkdir source
tar -xjf pioneerdj_xdj_rx3.tar.bz2 -C source
cd source
```

Alternatively, use 7-Zip:

```powershell
& "C:\Program Files\7-Zip\7z.exe" x pioneerdj_xdj_rx3.tar.bz2
& "C:\Program Files\7-Zip\7z.exe" x pioneerdj_xdj_rx3.tar
```

At this point, the XDJ-RX3 source tree has been extracted.

---

<a id="doc-extract-initramfs--5-extract-the-filesystem"></a>
##### 5. Extract the filesystem

Find it first:

<a id="doc-extract-initramfs--macos--linux-4"></a>
###### macOS / Linux

```bash
find . -type f -name initramfs.tar.gz
```

<a id="doc-extract-initramfs--windows-5"></a>
###### Windows

```powershell
Get-ChildItem -Recurse -Filter initramfs.tar.gz
```

If the archive is there, unpack it and you're done:

```bash
mkdir ../initramfs
tar -xzf path/to/initramfs.tar.gz -C ../initramfs
```

The same `tar` command works in PowerShell. A root filesystem holds symlinks, device nodes and ownership that a desktop account cannot always recreate, so expect warnings on those entries; they are harmless here, because nothing in this path has to be bootable — it only has to be readable.

If the archive is not in your copy of the sources, build it: section 6.

> [!CAUTION]
> That archive is the manufacturer's own build, sitting alongside the sources published for the components covered by the GPL and the LGPL. Unpacking it on your own machine, for a device you own, is not the same act as passing it on. It stays on your disk: not in an issue, not in a pull request, not in a release, not in a repository. See [the legal position](LEGAL.md) and [SECURITY.md](SECURITY.md).

---

<a id="doc-extract-initramfs--6-if-step-5-didnt-work-rebuilding-the-filesystem-with-makerootfs"></a>
##### 6. If step 5. didn't work: rebuilding the filesystem with `make_rootfs`

You need this only if you intend to change what the filesystem contains, or if your copy of the sources does not carry the archive. It builds from the published sources, and it is the step that wants Linux.

<a id="doc-extract-initramfs--macos--linux-5"></a>
###### macOS / Linux

Change to the extracted directory, containing `make_rootfs`:

```bash
cd /path/to/directory/containing/make_rootfs
```

Make it executable if necessary:

```bash
chmod +x make_rootfs
```

Run it:

```bash
./make_rootfs
```

It then generates `initramfs.tar.gz`, which is unpacked as in section 5.

<a id="doc-extract-initramfs--windows-6"></a>
###### Windows

Use WSL2 for the `make_rootfs` step.

From WSL2, it is preferable to copy the source tree into the Linux filesystem instead of building directly under `/mnt/c`.

For example:

```bash
cp -a /mnt/c/path/to/source ~/rx3-source
cd ~/rx3-source
```

Locate `make_rootfs`:

```bash
find . -type f -name make_rootfs
```

Then:

```bash
cd /path/to/directory/containing/make_rootfs
chmod +x make_rootfs
./make_rootfs
```

---

<a id="doc-extract-initramfs--platform-support"></a>
##### Platform support

| Step | macOS | Linux | Windows |
|---|---:|---:|---:|
| Extract the ZIP files | Yes | Yes | Yes |
| Reassemble the split archive | Yes | Yes | Yes |
| Extract the `tar.bz2` | Yes | Yes | Yes |
| Unpack the `initramfs.tar.gz` in the tree | Yes | Yes | Yes |
| Rebuild it with `make_rootfs`, if you need to | Yes | Yes | Via WSL2 |

---

<a id="doc-extract-initramfs--full-process"></a>
##### Full process

```text
A9BEE4F7-6932-4E11-8D9F-5288F5F79EC2.zip
57CB205B-D45A-4143-BC09-22D8400074C2.zip
        │
        │ 7-Zip
        ▼
pioneerdj_xdj_rx3.tar.bz2.00
pioneerdj_xdj_rx3.tar.bz2.01
        │
        │ concatenate
        ▼
pioneerdj_xdj_rx3.tar.bz2
        │
        │ tar -xjf
        ▼
XDJ-RX3 source tree
        │
        ├───────────────► initramfs.tar.gz, already in the tree
        │                          │
        │                          │
        └─── make_rootfs ──────────┤ rebuilds the same archive
             then ./ltib --deploy  │ from the sources
                                   │
                                   │ tar -xzf
                                   ▼
                            root filesystem
```

---

<a id="doc-key-sync-follow-up"></a>
### KEY SYNC — harmonic evolution

<!-- source: docs/key-sync-follow-up.md | sha256: eba959bb7b35b777b2d3a6c3516f21b03a370371b7d027a807a840b171254543 -->


François's request: finish the coloured backgrounds of the controls first, then
extend KEY SYNC with a configurable harmonic mode in the Toolkit.

- Keep the current "Identical" mode.
- Add "Harmonic": same key, neighbours ±1 Camelot of the same mode,
relative major/minor (same number, other letter).
- Search for the smallest semitone shift within ±x.
- If already compatible, display "Compatible" without correction.
- Keep x = 1 by default and the actual transpositions of both decks.
- Do not include expressive/energy boost transitions in this mode.

Reference case accepted: against 8A, 9A is already compatible. 10A lowered
half-tone gives 3A, incompatible; Lowered by two gives 8A. With x = 1,
no correction; with x = 2, KEY SYNC proposes -2.

Implemented: both modes are available in the Toolkit, with persistence
local and integration into the generated module. Same mode remains the default.
The KEY MATCH state is informative and does not change the transposition. In case
equality of distance, an identical target is preferred, then positive direction.
The tests check the reference case and the minimumity on the 24 tones,
the transpositions of both decks and the absolute limits of ±12 half-tones.

---

<a id="doc-macos-distribution"></a>
### Sign and notarize the macOS app

<!-- source: docs/macos-distribution.md | sha256: f74edc494e990b72ad114a88381ca82be3af73d56b48a35364dff2c4c7b6b52c -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

Build separately on Apple Silicon and Intel. The certificate must be Developer ID Application, with its private key in the build machine's Keychain. Apple Development certificates do not sign an outside-App-Store distribution. No certificate, password or private key belongs in this repository.

Release bundles use `fr.francois-brille.rx3-toolkit` as their identifier; the display name remains XDJ-RX3 Toolkit.

From the repository root, using the build environment's Python:

```sh
make hook PYTHON=.venv/bin/python
RX3_PREBUILT_HOOK=build/librx3_core.so \
RX3_CODESIGN_IDENTITY='Developer ID Application: Your Name (TEAMID)' \
  .venv/bin/python -m PyInstaller --noconfirm --clean packaging/toolkit.spec
.venv/bin/python scripts/check_macos_bundle.py 'dist/XDJ-RX3 Toolkit.app'
'dist/XDJ-RX3 Toolkit.app/Contents/MacOS/XDJ-RX3 Toolkit' --self-test
codesign --verify --deep --strict 'dist/XDJ-RX3 Toolkit.app'
```

PyInstaller signs the collected binaries with hardened runtime and an Apple timestamp when `RX3_CODESIGN_IDENTITY` is set. No hardened-runtime exception is enabled by default. Open the resulting application and exercise Modules, Samples, Logo, Stems and Settings before notarizing; the headless self-test does not execute the page's JavaScript.

Create a notarization profile interactively in your own terminal. Enter credentials only in Apple's prompts, not in scripts, command arguments or chat:

```sh
xcrun notarytool store-credentials RX3-Toolkit
```

After testing, submit the signed application to Apple:

```sh
.venv/bin/python scripts/notarize_macos.py 'dist/XDJ-RX3 Toolkit.app' \
  --profile RX3-Toolkit --output local/release/XDJ-RX3-Toolkit-macOS.zip
```

The script saves the submission result and Apple log beside the archive, requires an Accepted result, staples and validates the ticket, checks Gatekeeper, then archives the app and notices with `ditto`. A failed check produces no distribution archive. It neither tags nor publishes a release. Keep the signed app and submission ID when a request fails or is interrupted so its status can be queried without resubmitting.

<a id="doc-macos-distribution--separation-runtime-baseline"></a>
#### Separation runtime baseline

Managed installations request audio-separator 0.44.5, librosa 0.11.0 and imageio-ffmpeg 0.6.0. Apple Silicon also fixes PyTorch at 2.13.0 and ONNX Runtime at 1.28.0, the versions exercised by the signed app. Other platforms and accelerators still need their own validated pins; this is not a complete transitive lock. Capture their installed versions when validating each release platform. The PCM cache records actual inference package versions and model asset hashes, so changing an engine invalidates automatic separation reuse. Imported PCM retains its original provenance.

Before release, exercise a silent worker cancellation, window closure during work, interrupted installation, interrupted publication, a full destination and a missing destination. Already published packages must remain readable; the next run must reuse completed tracks and regenerate unfinished ones. Tests use temporary directories, never an operator's USB drive.

---

<a id="doc-performance-tab-matrix"></a>
### Performance tab selection

<!-- source: docs/performance-tab-matrix.md | sha256: adb5b9c40c7febb82deaa9c88a0a234c396a5d076bc93092273a2ec6e1b121af -->


The on-device tab strip follows the modules that actually registered a panel, not a module list cached by the Toolkit. KEY is Key Shift's panel; Key Sync and Key Match do not add another tab. The eight selection combinations are:

| KEY | STEMS | SAMPLES | Upper strip | Lower left | Lower right |
|---|---|---|---|---|---|
| off | off | off | native ZOOM / GRID | native STATUS | native BEAT FX |
| off | off | on | native ZOOM / GRID | SAMPLES | native BEAT FX |
| on | off | off | KEY full width | native STATUS | native BEAT FX |
| on | off | on | KEY full width | SAMPLES | native BEAT FX |
| off | on | off | STEMS full width | native STATUS | native BEAT FX |
| off | on | on | STEMS full width | SAMPLES | native BEAT FX |
| on | on | off | KEY / STEMS | native STATUS | native BEAT FX |
| on | on | on | KEY / STEMS | SAMPLES | native BEAT FX |

With both modules present, the upper cells keep their original 90 x 50 pixel footprint. A single module extends its native-derived artwork across the 180 x 50 pixel strip, and the whole strip handles touch. The custom strip sits below QUANTIZE and shares a two-pixel inner border with STATUS / BEAT FX. Its touch area ends above the lower row. If either KEY or STEMS is active, both native ZOOM and GRID touch controls are replaced; the Toolkit says so beside the module choices. If neither is active, the core passes the native strip through unchanged.

Touching an active KEY, STEMS or SAMPLES tab again returns to the native status/pad display. With SAMPLES absent, STATUS is shown and explicitly handles touch even while a custom panel is open. BEAT FX remains separate and available. Physical pad-mode buttons still return to the native display. A panel registration that disappears while another panel is visible is recovered on the next tab touch; normal module removal stops the whole hook.

The image-choice and touch functions are covered by `tests/test_runtime_transitions.py`. The machine emulator has painted and responded in the isolated KEY, isolated STEMS, isolated SAMPLES and combined cases. The compact combined-tab capture uses core SHA-256 `19cb0bf4c68cdb74eb4ef7ff6b665fb13852b47feda3611e0fc6406bdeff57d7`. Physical RX3 behavior requires later hardware validation.

---

<a id="doc-recovering-a-module"></a>
### Porting a released runtime

<!-- source: docs/recovering-a-module.md | sha256: 53411c53835c0ba613d040c7fb52cda0d684bb2bccdd6f52d8341ebf478ef4d6 -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

The released runtime defines the behaviour to reproduce. Read each function and its surrounding state machine in Ghidra before writing it. A decompilation helps identify constants and branches; verify register use, pointer arithmetic and callback ordering in the disassembly.

The recovery target is the DJ's capabilities, not an identical internal architecture. Keep an existing implementation when it is more useful to the DJ and easier to maintain. In particular, native touch hooks replaced by the shared pad row are not missing features merely because their original function names disappeared. Compare the complete user action, resulting audio or display, fallback, and cleanup before deciding to port code.

Permission to use the reference is recorded in writing. The migration pull request must record the permission and the decision to defer attribution until merge in its Legal section. No supplied binary or unpacked resource is included in the repository. Local analysis material stays on the operator's machine.

<a id="doc-recovering-a-module--method"></a>
##### Method

Compare defined symbols and hook guards against the current core. Missing names identify work to inspect, but shared names do not prove shared behaviour. Compare known functions to calibrate the reading.

Trace each feature from configuration through hook installation, input, rendering or audio, and teardown. Shared hooks need an owner, and callbacks must finish before their data or trampoline is freed. An inner loop is not a complete feature.

Keep provisional addresses and disassembly evidence in local notes. [CONTRIBUTING.md](CONTRIBUTING.md#supporting-another-firmware-build) requires the firmware hash, guard bytes and a result on hardware before an address is documented as verified in [REFERENCES.md](REFERENCES.md).

<a id="doc-recovering-a-module--current-status"></a>
##### Current status

All migration changes remain uncommitted. The table distinguishes prior hardware observations from source work; compilation and native C tests do not establish device behaviour.

| Module | Source status | Hardware status |
| --- | --- | --- |
| [logo](mod/modules/logo) | Host conversion, container loading and dark/light image-table replacement. | The handover reports a byte-exact host conversion. The new light-table connection has no device run. |
| [Stems waveform](mod/modules/stems/WAVEFORM.md) | Refresh sequencing, three column render paths, Blue overview restoration and the four-role selection adapter. | The earlier hook fired on toggles. The new renderer and refresh request are untested on hardware. |
| [theme-white](mod/modules/theme-white) | Solid fills, lazy image conversion, shared-bitmap cache, light logo and optional tabs, Utility row, UI-thread switching and waveform palette. | Automated queued dark/light/dark/light transitions on 1.19 preserve the unloaded-deck background, header and eight hot-cue cells. Physical shortcut, Utility and loaded-track coverage remain pending. |
| [samples](mod/modules/samples) | Settings and WAV contract, resident bank loader, master mix, retriggering, shared pad routing, LEDs, volume strip and worker teardown. | No playback or pad validation. |
| [search-latin](mod/modules/search-latin) | Folding hook and configuration. | The handover reports installation. Search for an accented title using unaccented input remains untested. |
| [keyshift](mod/modules/keyshift) | Common time-stretch manager attachment, generated requests, transport resets, neutral on track load and Camelot labels. | The new attachment and key recognition need an audio and display comparison. |
| [stems](mod/modules/stems) | Playback hook, four-role selection, 256-frame fades, resident PCM16 loading, additional-file fallback, pad routing, LEDs and dynamic strip. | No comparison of the new audio path has been measured. |

Native tests cover waveform sequencing, settings and WAV rejection, the four-role mix, changes during fades, concurrent toggles, key recognition and labels, transport reset decisions, sample pad ownership, master mix order, slider capture across decks, memory reserve checks and failed hook restoration. ARM builds check the resulting imports. These checks do not validate device callback timing, audio continuity, display output or unloading.

The player hash, seven new or changed hook prologues and thirteen Utility words were checked against the supplied player image. The image lookup patch uses a file offset; the hook uses the corresponding virtual address. The regression suite pins that distinction. This is static evidence, not a hardware result.

Behavioural parity is not yet established. Diagnostic formatting, dark-image conversion and sustained performance refresh are present in the current source. The runtime coalesces worker redraw requests onto the render thread and repeats refreshes every 100 ms for a one-second window. This is an adaptation to assess against the visible result, not a missing function to copy back. Optional light tab files are accepted with a dark fallback; supplied artwork is not packaged.

<a id="doc-recovering-a-module--recovery-checkpoint-2026-09-25"></a>
##### Recovery checkpoint, 2026-09-25

The supplied runtime decrypts to the archived analysis image byte for byte. All 26 payload files match the analysis tree, and the core hash matches the Ghidra export. The refreshed inventory covers 103 function bodies, 286 data symbols, 29 reference guards and 23 undefined ELF imports. There are 77 same-name source candidates and 26 candidates under replacement names. These are navigation links, not 103 proofs of equivalent behaviour.

The current source passes 88 tests and the publication preflight. The address checker reports 37 matching hook or patch checks against the local 1.19 player. This does not check every pointer, callback contract or runtime transition.

The pure pixel functions were compared against execution of the reference ARM instructions under Unicorn. Every RGB565 input was tested for the dark transform and six light cases: ordinary image, each of the two special replacement image classes, with artwork both enabled and disabled. All 458752 comparisons matched. Only the unsigned integer division import was substituted with integer division on the host. This establishes the tested pixel calculations, not image classification, conversion allocation, display timing or the appearance of a complete screen. The script and hash-bound results remain under the ignored local analysis directory.

| DJ capability | Existing implementation to retain and inspect | Remaining acceptance |
| --- | --- | --- |
| Mute and combine vocal, instruments, drums and bass | Four-role stems, native pad routing, shared on-screen row and 256-frame transitions | Both decks, missing additional files, rapid loading, audible transitions and uninterrupted transport |
| Shift a deck's key and return to neutral | Per-deck shifter, Camelot labels and shared time-stretch attachment; the current interface also offers key matching | Real audio at positive and negative shifts, track changes and transport changes |
| Play samples and adjust their level | Resident bank, shared volume strip, master mix and pads; retain the added hold and loop modes and per-pad gain | Trigger, release, retrigger, loop exit, microphone talkover and bank replacement |
| Make waveforms follow stem selection | Flat, RGB/3 Band and Blue rendering with saved Blue overview | Selection changes, return to full mix, display-mode changes and track replacement |
| Use a light display | Image and fill transforms, Utility choice, shortcut, optional light artwork | Full screen with a loaded track, both switching routes, logo and tab assets |
| Search with accent folding | Bounded in-place query folding after the native shaping function | Actual indexed search results for accented titles, rather than just the folding buffer |
| Display custom artwork | Host image conversion and dark/light logo replacement | Placement, transparency, fallback and reload on the deck |
| Jump 32 beats and jump without quantization | Existing guarded byte patches | Both directions and the resulting transport position |

The subsequent device session confirmed the live 1.19 player hash and loaded only core, theme, Telnet and logging. SHIFT + SHORTCUT changed some panels, but left the central area dark and replaced the hot-cue cells with a checkerboard. Leaving and returning to the deck screen restored the complete light background and all eight cells. This establishes an incomplete refresh during the shortcut transition; it does not validate loaded-track rendering or audio.

A candidate using one native screen-refresh event instead of repeated glyph refreshes also produced an incomplete screen, with duplicate STATUS/BEAT FX strips. It was withdrawn from both source and device. The previous theme library was restored and its hash checked against the original test package. These failed candidates are not retained. The later bounded redraw fix below has narrower, unloaded-deck hardware evidence.

<a id="doc-recovering-a-module--display-comparison"></a>
##### Display comparison

Static analysis can recover image substitutions, panel geometry, labels, pixel conversion and drawing order. Compare the surrounding state as well as each drawing function. Native text and box rendering still depend on the player's renderer and resources; matching arguments alone does not establish matching screen output.

The reference's separate dark-image conversion is enabled at initialization when `RX3_THEME` starts with `d`. Its pixel function preserves the transparency key and colours whose expanded RGB channel spread exceeds 23. Other pixels are attenuated using integer arithmetic. This conversion must not be applied to every normal dark-mode draw merely because of its name. The launcher currently selects `switch`; the existence of the conversion alone does not establish which image path runs in that configuration.

The image hook, dark pixel function and initialization branch have been compared in Ghidra. This establishes the static branch and conversion rules, not a complete screen comparison. Remaining visual checks include both theme states, selected and idle controls, loading and error states, native text clipping, and redraw transitions. Compare the same resources and screen state before attributing a difference to the source port.

<a id="doc-recovering-a-module--device-checks"></a>
##### Device checks

Use player SHA-1 `cf309238491e73cdbdc1f08a09f7a3177e079068`, the build identified in the handover. Confirm the live player before installing a test build.

1. Load a track and exercise both decks. Check transport and audio continuity while switching each stem selection.
2. Compare flat, 3 Band/RGB and Blue waveforms. Return to the full mix, load another track and repeat.
3. Check theme switching against the loaded track, and search for an accented title without its accents.
4. Check sample playback, retriggering, volume, LEDs, shared pad hooks and teardown with audio callbacks active.
5. Check four-role fallback, rapid track replacement and repeated pitch direction changes. Verify both Utility and shortcut theme switches.

Stop a device run if transport freezes, audio drops or the guards reject the player. Record the build hash and observed failure before changing another feature.

Before preparing the migration pull request, run `make test`, `make preflight`, and read the complete diff. Use Summary, Changes, Testing and Legal. State every unverified behaviour.

<a id="doc-recovering-a-module--theme-transition-result"></a>
##### Theme transition result

The retained fix applies the pending theme at the beginning of a native render pass and invalidates the active windows once. Root traversal skips visible header groups beneath their hidden parent control, so the fix queues those groups through the native child-list iterator and renders them in a second pass. It does not change their visibility flags or write the framebuffer. Repeating root redraws for four seconds has been removed.

Automated dark/light/dark/light transitions on RX3 1.19 preserved the central background, header and eight hot-cue cells without screen navigation. The tests injected the existing queued request after checking the process, library hash, mapping, symbol and idle state; they did not inject physical button events. The test package enabled only core, theme, Telnet and logging, with both decks unloaded. Utility switching, loaded tracks, audio continuity and the other modules remain unverified. The core still exposes KEY/STEMS tabs in this theme-only configuration; that pre-existing module-gating issue is separate from the redraw fix.

The retained implementation passes 91 tests, publication preflight and 39 binary-address checks. Regression tests cover stable theme state within a render pass, window invalidation before root rendering, header rendering after the root, actual child-list iteration and a bounded exit for an unexpected cyclic iterator.

---

<a id="doc-runtime-framework"></a>
### Shared runtime framework

<!-- source: docs/runtime-framework.md | sha256: 927d8170fcdcc6c8aa0a624f0b94a5621d5a235153d4eb69a173578024020d9b -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

Decision: the core provides shared services. A module owns its behaviour and state and depends on the public service contract in full. Reading another module's globals or calling a private core helper is not a supported extension mechanism. Existing contracts may be replaced to establish this boundary.

<a id="doc-runtime-framework--source-organization"></a>
##### Source organization

Public contracts live in `mod/modules/core/api/`, lifecycle and composition in `runtime/`, shared implementations in `services/`, firmware adapters in `firmware/`, panel helpers and translations in `ui/`, and probe formats in `diagnostics/`. The root retains manifests, shell installation, asset generation and the performance entry point. See [the directory guide](mod/modules/core/README.md).

Native notification rendering belongs to rbp: the firmware adapter calls `ui::Caution::set` using B051. The queue coordinates toolkit requests only; it neither replaces Emergency Loop nor controls the priority of native player warnings.

<a id="doc-runtime-framework--implemented-boundary"></a>
##### Implemented boundary

The library is still `librx3_core.so`. Separate compilation units establish ownership without adding a dynamic loader or assuming new symbols in the player's libc. This is source modularity, not independent binary delivery or crash isolation. The module descriptor is versioned and size-checked, but is not yet a stable dynamic ABI.

- `rx3_module_api.h` is the module entry contract. It exposes a service table, opaque hook handles and copied observations. It exposes no feature implementation or PCM context.
- `rx3_modules.c` handles configuration, descriptor validation, start, partial-failure cleanup, reverse-order stop and track notifications. It names no feature.
- `rx3_composition.c` lists the module descriptors. It is the only core file that names individual modules, and it names only their public descriptors.
- `rx3_hooks.c` owns detour records, trampolines and an exclusive address registry. A second owner cannot hook an overlapping range, including while the first owner is draining callbacks. Relocating a live handle is forbidden.
- `rx3_patch.c` is the ARM instruction-writing adapter. Modules reach it only through `write_guarded`, which compares before it writes.
- `rx3_log.c` owns the shared destination and log budget.
- `rx3_mix_state.c` owns one typed provider registration. Readers receive values, never the provider's buffers. Only the current provider can withdraw its registration. Missing providers and invalid decks produce an empty observation.

Every feature is a separate compilation unit: Asshole Mode, Browse Columns, Key Match, Keyshift, Logo, Now Playing, Samples, Search Latin, Stems, Stemwave and Theme. Each includes only its own files and `core/api`; the core includes no module file. Each unit links alone and imports libc names only (`tests/test_extracted_modules.py`), and Samples and Stems run their start, failure and stop paths against mock services. The Makefile and application compiler read the same units from `arm_hook.sources`; every unit also belongs to its module's `build_files` for packaging.

<a id="doc-runtime-framework--ownership-and-calling-rules"></a>
##### Ownership and calling rules

Startup and hook mutation run serially. Descriptors, services and callback code live until process exit. There is no hot unloading. `start` returns success only after it has acquired its required resources; failure invokes that module's `stop`, without stopping unrelated modules. `stop` must accept a partial installation. Unselected modules are not started or stopped by the new lifecycle manager.

A hook handle starts at zero. `detach_hook` restores the native entry point while retaining the trampoline; after callbacks have drained, `release_hook` releases it. A failed restoration keeps the allocation and address reservation. Modules must not clear their original callback when removal fails. The simple `uninstall_hook` service combines both operations and is only suitable when its callbacks are quiescent. Audio modules must use the two-phase lifecycle. The low-level ARM writer still requires hardware acceptance; host tests cannot establish safe instruction replacement on the player.

The instruction writer saves the previous bytes and rolls them back if restoring
RX permissions fails. It retains execute permission during the write. If both
RX restoration attempts fail, the previous instructions remain on an RWX page;
the operation reports failure. This preserves executable code but is not a
guarantee of restored page permissions or atomic live patching. The core retains
original callbacks on cleanup failure. Search Latin and Now Playing detach
their hooks and drain admitted native callbacks before releasing trampolines.

`track_will_load` runs on the native loading thread before the original load, allowing metadata invalidation before new text can be observed. `track_did_load` runs after the original load and the existing providers' load callbacks. `tick` runs on the core watcher thread every 50 ms, whether or not rbp draws anything, for state that must follow the deck on a still screen. Mix observations may run on the waveform thread. A provider must return promptly without allocation, I/O or waiting, and its code must remain resident after withdrawal. Logging and hook installation are not audio-thread services. Workers remain owned and joined by their modules.

<a id="doc-runtime-framework--ownership-map"></a>
##### Ownership map

| Module | Owns | Uses from the core |
| --- | --- | --- |
| Asshole Mode | Visibility policy, eye artwork | Titles, copied bitmaps |
| Browse Columns | Field selection, captions | Browse |
| Key Match | Matching policy, colours | Browse, image recolours, harmony |
| Key Sync | Shell configuration of Keyshift and Key Match | None in process |
| Keyshift | Pitch state, native pitch adapter, configuration, panel | Hooks, audio-start notifications, text observations, panels |
| Logo | Artwork, its size and its native placement | Native image replacement |
| Now Playing | Worker, sockets, player observations | Hooks, logging |
| Samples | Bank, settings, voices, pad policy, pad colours, panel | Input (pads, SHIFT, pad lights, mode keys), master audio stage, panels, memory, loader |
| Search Latin | Transliteration | Hooks, logging |
| Stems | Files and formats, payloads, per-deck mix, pad and light policy, panel | Input (pads, SLIP LOOP lights, blink clock), deck stream stage, providers, panels, memory, loader, track notifications |
| Stemwave | Waveform rendering | Hooks, mix observations, waveform copies, track notifications |
| Theme | Chrome, text and conversion policy, SHIFT + SHORTCUT, Utility row, waveform palette, pixel arena, watcher | Image variants and fill adapter, text rendering, key handler, guarded writes, memory |
| Beat Jump variants, Decoder Sleep, Telnet, Logging variants | Shell lifecycle and guarded patches | None in process |

<a id="doc-runtime-framework--alternatives"></a>
##### Alternatives

A single large translation unit preserves accidental access to every private global. Merely moving its includes does not solve that. One independent shared object per feature would introduce loading order and overlapping hook ownership before the contracts are ready. Separate compilation with one composition root is the chosen first step; splitting the binary can follow once each feature passes the same contract and lifecycle tests.

<a id="doc-runtime-framework--acceptance"></a>
##### Acceptance

A migrated module must compile and link against the public API and mock services without the performance core or sibling modules. Test partial installation, ownership conflicts, cleanup and the behaviour it changes. Build through both Makefile and the application's manifest path, and verify the resulting ARM imports against the known player symbols. Compile generated module templates too.

The runtime changes in this migration have not yet run on hardware. Before deployment, exercise each module alone, the combined configuration, guard refusal, track replacement and the existing pad/SHIFT/audio acceptance sequence in CONTRIBUTING.md. A successful host build is not hardware validation.

<a id="doc-runtime-framework--notification-and-dsp-services-api-version-2"></a>
##### Notification and DSP services (API version 2)

`services->notices` now exposes `post`, `cancel` and `available`. A request contains a stable owner token, an owner-local ID, deck, priority, duration and UTF-16 text. The service copies up to 95 UTF-16 units and rejects longer or empty strings. It holds eight requests; a full queue returns `RX3_NOTICE_FULL`, and contention returns `RX3_NOTICE_BUSY` immediately. Producers must handle these results; an audio callback must never retry in a waiting loop. Accepted means queued, not displayed.

Owner/ID replacement updates a message without consuming another slot. Equal priorities retain FIFO order; higher priorities preempt. Duration starts on first display; time spent preempted counts toward expiry. Replacement restarts duration on its next display. The renderer owns a separate persistent text buffer and hides the previous notice before replacing that buffer. Native UI calls never run on producer threads, and recursive drawing cannot re-enter the pump. The existing translated startup warning now uses this service. Its language is selected before posting, then its text is copied.

The native adapter still needs the existing performance draw hooks. `available()` remains false until a usable renderer has run, and the disable switch clears queued notices. Messages on decks 0 and 1 are supported by the current adapter; global routing is reserved and explicitly rejected pending firmware verification. A module must not claim a notice was displayed merely because posting succeeded. Sentinel polling runs in the existing background watcher, not once per rendered frame.

Example inside a module that retains the service table from `start`:

```c
static const unsigned char notice_owner;
static const uint16_t ready[] = {'R', 'E', 'A', 'D', 'Y', 0};
struct rx3_notice notice = {
    &notice_owner, 1u, 0u, RX3_NOTICE_INFO, 3000u, ready
};
enum rx3_notice_result result = services->notices->post(&notice);
/* Handle FULL/BUSY or fall back to the module's status. */
```

`services->dsp` supplies interleaved stereo PCM16-to-float conversion, gain ramps, additive mixing, peak/mean-square measurements and integer milliseconds-to-frames conversion (rounded down). Counts are stereo frames, buffers belong to callers and ramps carry caller-owned state. Ramps continue across block boundaries and apply one gain to both channels. These functions allocate nothing, perform no I/O and add no libc imports. Finite PCM values are expected; there is no hidden limiter, normalization or clipping.

The scalar kernels `rx3_dsp_lerp` and `rx3_dsp_loop_edge` are shared inline operations, already used by Stems transitions and Samples loop edges. Existing PCM reconstruction and sample playback regression tests preserve their behaviour. The loop edge kernel retains the existing 32-frame edge on loops of at least 128 frames.

This implements reusable calculations, not a shared audio processing graph. Stream-stage arbitration and memory reservations arrived with API version 18 (below); resampling and public pitch adapters are still pending. The notification adapter and DSP refactor have not yet run on hardware.

<a id="doc-runtime-framework--startup-readiness"></a>
###### Startup readiness

The constructor clears the previous ready marker, then starts every configured module. Modules register their rows, images, handlers and stages first; each shared service installs its native hook when its first client arrives. Any module failure stops the ones already started and nothing is ready. The performance hooks follow only when a panel, an image contribution, Browse or titles need them; if one of them, or the audio-device hook, is rejected, every module is stopped and every hook removed. The ready marker and success log are published only after the whole selection succeeds. Readiness is an installation result, not proof of audio or rendering quality.

Logo registers its artwork as a native image replacement, which alone brings in the image tables. Its placement record is checked before changing it, and teardown restores the saved position only while the record still holds this module's value and no published table references the artwork. The seven light tab images are shipped alongside their dark variants.

<a id="doc-runtime-framework--panels-buttons-and-sliders-api-version-3"></a>
##### Panels, buttons and sliders (API version 3)

`services->panels` accepts a static `rx3_pad_row` through `register_row`, releases it through `unregister_row`, and queues render-thread selection through `open(panel_id)`. IDs 1-3 belong to Keyshift, Stems and Samples; 4-16 are available to additional clients. Registration rejects duplicate owners, invalid counts and sliders without accessors. Registering a panel is what makes the constructor install the shared rendering adapter before reporting readiness. Descriptors and callbacks must remain resident until runtime shutdown; arbitrary hot unload is not supported.

A client provides widget types, weights, captions, state/actions and slider accessors in its own units. Optional `kind` and RGB565 `colour` callbacks select presentation per deck, with slider accessors required when kind is dynamic. The framework owns layout, clipping, square button frames, selected/pressed states, slider tracks and caps, and touch capture. The same geometry drives rendering and touch. Leaving a button cancels it; sliders clamp at the track endpoints. Changing the panel during capture cancels the old gesture.

The Stems client declares one `RX3_PAD_TOGGLE_SLIDER` per available role. Tap toggles; holding for 350 ms then dragging changes volume relative to the initial gain. The core owns gesture recognition, geometry and RGB565-to-native-RGB888 accent conversion. API version 5 adds the optional `slider_visible` callback: Stems keeps partial volumes visible and hides a full-volume slider two seconds after release. Zero is off. The four percentages share one atomic word; enabling a muted role restores 100%. Changes use the existing 256-valid-frame interpolation before mixing the residual and prepared roles. Track loading resets the levels. Stemwave observes the nonzero role mask; it does not represent partial slider gain in its waveform amplitudes.

Samples declare one screen-wide slider plus a reset/readout button. Both deck halves access the same bank volume. No sample-specific drawing or coordinate calculation is part of the client.

The panel registry is compiled independently and exposed in the public service table. The native painter uses rbp adapters in the core's performance entry point. Panel clients do not draw or inspect the renderer's private state. API version 18 adds an optional `activate` callback, called with 1 when a row becomes the visible panel and with 0 whenever the core leaves or bypasses it; panel 3 replaces the native STATUS tab. `services->panels->refresh()` repaints the performance row from the render thread.


<a id="doc-runtime-framework--embedded-waveforms-api-version-4"></a>
##### Embedded waveforms (API version 4)

`services->waveform(deck, mask, destination, count)` copies the package's
amplitudes (0..31) on the native 150 Hz grid. Returns `count` on success, zero
when unavailable and `UINT32_MAX` when a package exists with an incompatible
axis. The destination belongs to the caller. The provider protects resident
package memory with its reader barrier; no provider pointers cross this API.

<a id="doc-runtime-framework--per-part-semantic-colours-api-version-6"></a>
##### Per-part semantic colours (API version 6)

`rx3_pad_row.part_colour(deck, widget, part)` optionally supplies an RGB565
semantic accent independently of selection. Zero means unknown/unavailable.
KEY uses it for the Camelot key actually shown by each stepper part. The core
renders the rail and preserves theme adaptation and the selected-state frame.

<a id="doc-runtime-framework--key-sync-configuration"></a>
##### KEY SYNC configuration

The Toolkit writes `key-sync.range` to the drive's `RX3_RUNTIME/settings.cfg`
(integer 1–12, default 1), read on the deck by `module_setting`. The module exports `RX3_KEY_SYNC_RANGE` through
`module_export`, including its restart detection. The KEY client declares a
second standard button only while a valid sync offer exists; the core owns its
layout, rendering and touch dispatch. No KEY-specific drawing is added.

KEY SYNC additionally writes `key-sync.mode`. New Toolkit preferences use `harmonic`, a one-semitone limit and no optional Energy Boost rules. Stored preferences and legacy missing-file defaults are preserved. API version 12 adds a copied harmonic reference and deck-key publication to the BROWSE service. Both clients use the observed native key set, the local MASTER and its effective transposed key; the KEY client never changes the MASTER through KEY SYNC. The pure shared solver is checked against the Python preview implementation. See [Transposition](#doc-transposition) for evidence and unavailable-reference behavior.

<a id="doc-runtime-framework--passive-panel-statuses-api-version-7"></a>
##### Passive panel statuses (API version 7)

`RX3_PAD_STATUS` declares a readable, non-actionable row element. The shared
painter omits button chrome and semantic accents; the shared touch machine
consumes the whole gesture without dispatching `fire` or a slider update. A
status becoming a button during the gesture remains passive until release.
Dynamic `kind` callbacks may now describe statuses without slider callbacks;
missing slider callbacks make a dynamically requested slider passive safely.
KEY uses the same slot for status and action to preserve touch geometry.

<a id="doc-runtime-framework--outlined-actions-api-version-8"></a>
##### Outlined actions (API version 8)

`RX3_PAD_OUTLINE_BUTTON` uses the regular release-action contract with a neutral
face, high-contrast caption and semantic outline (two pixels, three while held).
Shared steppers now keep their end actions neutral; only their value part may
use a full semantic fill. KEY supplies fixed −1/+1 labels and its target colours;
it does not own drawing or coordinates. Stem fills and status rendering remain
unchanged.

<a id="doc-runtime-framework--keyshift-boundary-api-version-9"></a>
##### Keyshift boundary (API version 9)

`keyshift/rx3_keyshift_module.c` owns the module descriptor, private state,
configuration, pitch hooks and panel. The core neither includes its private
headers nor calls its implementation. Only the composition root names it.
The native pitch effect adapter remains private to Keyshift; this is not a
shared audio processing graph or a firmware-independent DSP implementation.

The module descriptor now accepts audio-format, render-text and diagnostic
notifications. The core decodes the native glyph layout into a borrowed
`rx3_text_observation`; modules must not retain its text pointer. Keyshift
interprets the deck-key glyph and publishes its own refresh flag through the
existing `needs_refresh` panel callback. It cannot inspect renderer state.

The core installs the shared audio-start hook only when an active module
subscribes to audio-format notifications. Keyshift registers its panel and
pitch hook through the public service table. `detach_hook` and `release_hook`
are public services, preserving the two-phase audio hook teardown.

Shutdown closes notification admission and drains in-flight callbacks before
stopping modules. A module must not call runtime shutdown from a notification.
This drain covers lifecycle observations, not arbitrary native hook callbacks
or panel gestures; modules still own their hook quiescence. There is no hot
unload. Descriptor and panel storage remain resident.

Host tests link Keyshift without the performance core and exercise configuration,
manual pitch, track reset, harmonic sync, panel registration failure and hook
failure. A threaded test verifies notification draining before cleanup. These
checks do not establish audio fidelity or safe live patching on physical RX3.

Transport resets seed the pitch history directly, without first clearing it or
using per-frame integer modulo. The legacy stems fallback keeps its validated
PCM prefix rather than loading it again. Samples pack a 19-bit cursor and a
13-bit command generation into one ARM32 atomic word so an audio update cannot
overwrite a retrigger at the same cursor. Generation wraps after 8192 commands;
this assumes fewer than 8192 commands for one voice during a single mix callback.
The four-voice limit and eight-second sample limit remain unchanged.

Image recolours are invalidated when the source table, pixel offset or dimensions
change. Theme draws only enqueue image IDs. The existing watcher samples memory
and retries arena allocation every 250 ms. The render owner spends at most 8192
pixel visits (classification and conversion combined) and four job admissions
per outer render pass. It publishes only complete images, then requests native
invalidation. A partial job restarts if its source or conversion mode changes;
the old image remains visible until completion. The pixel budget is not a
measured millisecond deadline; large images can take several render passes.

Stems invalidate their loading generation at the start of a track replacement.
PCM/package reads and CRC checks observe cancellation between 64 KiB chunks;
waveform validation checks every 4096 columns. Cancelled allocations are released
without publishing them or changing the new track's status. A kernel read
already blocked on the USB device remains outside this cooperative cancellation
mechanism. Failure injection and pixel/audio equivalence checks live in
`tests/test_audit_regressions.py`, `tests/test_bounded_runtime.py` and
`tests/test_stem_package.py`; these are host tests, not RX3 acceptance.

<a id="doc-runtime-framework--native-browse-extensions-api-version-11"></a>
##### Native Browse extensions (API version 11)

`services->browse` shares the native row hook between Browse Columns and Key
Match. The core owns database requests on the native worker, record/string
allocator pairing, bounded UTF-16 transport with each queued row, and the extra
column's rendering. No database call runs on the paint thread. The feature
modules supply a field/caption or harmonic classification/image callbacks.
Registering another provider of the same kind fails without replacing it;
removing one provider preserves the other and its shared hook.

The first two columns keep their native sources. Browse Columns chooses only
the extra field. Registering a column hides the floating Browse LOAD images
and disables their list touch handlers, reclaiming the selected row for all
three values. Physical LOAD handlers and controls in other screens are unchanged.
The extra hooks are guarded, acquired only by the column provider and released
with it; Key Match alone retains the native LOAD controls.

<a id="doc-runtime-framework--deck-title-visibility-api-17"></a>
###### Deck title visibility (API 17)

`services->titles` registers one module-owned provider. The module owns title
visibility bits, toggle policy, eye coverage artwork and four precomputed themed
image variants. The core owns native identity checks, gesture capture and redraw
requests. `services->images->register_bitmap` copies a module's RGB565 pixels;
partial installation and teardown release only that module's registrations.
The Asshole Mode unit links and executes against mock public services alone.
Track text observers continue to receive original metadata. See
[the native contract and hardware checks](#doc-title-visibility).

<a id="doc-runtime-framework--asset-ownership-and-enforced-boundary"></a>
##### Asset ownership and enforced boundary

Feature artwork belongs to the feature, including its light variants:

| Owner | Packaged assets |
| --- | --- |
| Core | Shared glyph atlases and native STATUS/BEAT FX neutral frame |
| Keyshift | KEY selected, combined KEY/STEMS neutral, single KEY states |
| Stems | STEMS selected and single STEMS states |
| Samples | Three SAMPLES/BEAT FX states |
| Asshole Mode | Open/closed eye coverage compiled in `rx3_asshole_artwork.h` |
| Logo | User-supplied artwork installed by the Logo module |
| Theme | Conversion policy; it consumes contributors' light variants |

The combined neutral KEY/STEMS image belongs to Keyshift because it is only
used when both panels are available. A Stems-only selection uses its own single
tab. No optional module asset is packaged or staged by Core.

Each module stages its tab files through `stage_panel_asset` and publishes the
fixed native slot using `RX3_TAB_DARK_00..10` and `RX3_TAB_LIGHT_00..10`.
The shared loader knows slot numbers and RGB565 dimensions, not feature paths.
It ignores absent contributions, refuses missing selected dark assets, and
retains dark rendering when selected light variants are unavailable. Staging
preserves live files until the orchestrator commits; changed artwork requests
a restart even when its published path is unchanged. Slot allocation is part
of the renderer contract, not a dynamically extensible tab registry.

`tests/test_module_boundaries.py` scans every C/header include: modules may use
their own files and `core/api` only; public APIs may include public APIs only;
the core includes no module file. There is no exception. The test also pins
Core's shared-only asset inventory and checks package ownership, and
`tests/test_extracted_modules.py` checks that every module unit links alone
against libc names.

<a id="doc-runtime-framework--shared-input-audio-images-memory-and-loading-api-version-18"></a>
##### Shared input, audio, images, memory and loading (API version 18)

These services replace the last private couplings between the core and its
features. Each one owns its native hooks, installs them for its first client,
and detaches, drains and releases them after its last. A failed restore keeps
the trampoline and passes every event through untouched.

**Input.** `services->input` owns the pad dispatcher, SEND_KEY, the two pad
light refreshes and the physical pad-mode dispatcher. Pad handlers run in
priority order (Samples 10, Stems 20); the first that consumes an event ends
it, otherwise the player handles it exactly once. The event carries the code,
operation, native channel, resolved deck and pad mode. SHIFT is tracked per
channel before key handlers run; a key handler may consume a key (Theme takes
SHORTCUT while SHIFT is held) or only watch it (Samples). `claim_mode_keys`
asks the core to close its panels when a physical pad-mode key is pressed on
the path that inlines SLIP LOOP.

**Pad lights.** A module declares, per deck and control (pads 0 to 7, SHIFT),
whether a light is native, on, dim or blinking, and its colour. The core maps
controls to native LED IDs, writes them, and keeps the rules each native
refresh needs: the SLIP LOOP refresh changes only colours for steady lights,
the unit-wide refresh sets states too. Blinking uses the shared clock
(`blink_on`, `blink_restart`), which the on-screen controls read as well, so
LEDs and toggles keep one parity. No module sees an LED ID.

**Audio stages.** `services->audio` offers two typed stages with one owner
each: the deck stream after TimeStretch (deck, reader, position, frames) and
the master bus before the talkover attenuator. Deck identity is published by
the core's PcmReader::load adapter. Stage callbacks may not allocate, read
files or wait; release drains them before returning. `deck_bpm` reads the
player's BPM for a deck in hundredths, behind a guard, and returns 0 when there
is none. It calls into the player, so it is for input and worker threads.

**Images.** `services->images` owns the private extended table and the
optional light table, their publication and their selection. Logo replaces a
native record with its pixels; once a published table references them they
stay for the life of the process. Theme claims the variants with a policy: a
`drawn` callback that queues conversions and a `fill` callback the core's fill
adapter consults while the light table is shown, never while the core paints
its own panels. Theme reads records through `native_image` and publishes
converted pixels with `publish_variant`; it never writes a table.

**Text (API version 20).** `services->text` accepts one process-lifetime
`rx3_text_policy`. Its `colour(const rx3_text_draw *)` callback receives the
native glyph colour, its resolved window colour, window format, borrowed
palette, layer and rectangle, and the native visible-list selection index and
focus flags.
It returns the native colour for this draw only. The core copies a changed
glyph before calling rbp, so the player's model and other modules' text stay
intact. Observation and pending UI work precede the policy; BROWSE's split
glyphs and generated captions pass through it as well. `invalidate()` queues
the active native glyph tree for redraw at a render-pass boundary. Claim and
release run during serial module lifecycle; the colour callback and
invalidation run on the render thread and must not allocate, perform I/O or
wait. They never run on the audio callback.

On 1.19 (`cf309238491e73cdbdc1f08a09f7a3177e079068`),
`ui_ListBrowse_SetText` at `0x00299b9c` and `ui_Utility_SetText` at
`0x002952e8` call `ui_com_SetListDispText` at `0x001940fc`. That routine
assigns glyph colour at offset `0x28` from `ALL_COLOR_LIST_TEXT` at
`0x00514be8`. `NS_PALRender_DrawText` at `0x001d23e4` resolves the window
format and passes that colour to `DS_GR_SetWindowColor` at `0x001a0680`
before `DS_GR_DrawWString`. For paletted windows the setter resolves the low
byte through the window palette. The theme policy remaps only neutral list
style zero, outside the native selected visible row. It leaves semantic
colours and other screens untouched. This service and the theme's text policy
have emulator and host-test evidence; they have not yet run on hardware. The
native selection index remains zero while focus is on the BROWSE sidebar.
The list's `0x10` focus flag controls whether that row keeps its white ink;
without focus, it takes the same dark ink as the other light rows.

**Settings (API version 22).** A module declares the options a DJ may change
in Utility in its manifest, under `settings`: a `key`, a deck `label`, the
`environment` name its module.sh exports, `live`, and a closed list of
`choices` (value, deck text). The build writes them to `modules/settings`
beside `modules/utility`, which now ends with a 1 when the module honours
`module_disabled_by_switch`. At each insertion module-api.sh turns both into
`RX3_UTILITY_ROWS`: an ON/OFF row per switchable module, then its options while
it runs, each with the value the module exported. `services->settings->value(key)`
returns the value the DJ chose for a live option, or null when the key has no
live row (the environment then holds it); modules read it from `tick()`, on
the watcher thread. Options declared `live: false` and the ON/OFF rows apply at
the next insertion and read "AFTER REPLUG" until then. Changes reach the drive
through `/tmp/rx3-settings.pending`, replaced as a whole by the core two
seconds after the last change and merged into `RX3_RUNTIME/settings.cfg` by
`session_watcher`, the small loop core_after_launch leaves running for the
insertion (it also relaunches `rbp` after a crash, see ADR-0002). tests/test_module_consistency.py round-trips every declared choice
through the module's own shell.

**Memory.** `services->memory` is one ledger for stems, sample banks and the
theme arena. A module reserves before it allocates, settles once the pages are
resident, and releases when it frees them. A reservation is granted when the
available RAM, less what other owners still have in flight, covers the bytes
and leaves the caller's floor: the player reserve for Stems, the arena floor
for Theme, none for Samples. Each module keeps its own ceilings (Stems 512 MiB
across both decks, the sample bank 16 MiB).

**Loading.** `services->loader` runs module jobs on one background worker, one
at a time, in order. Stems submits a job whenever a deck has a new request and
the job loads whatever is pending, newest per deck; Samples loads its bank as
one job. Release drops the owner's queued jobs and waits for its running job,
which sees `stopping()` between bounded reads. Formats, validation and
cancellation by track generation stay in the modules.

**Guarded writes and providers.** `write_guarded` replaces at most eight
firmware bytes only while they still hold the expected value; Theme uses it
for the Utility row and the waveform palette. `provide_mix` and
`provide_waveform` register the single provider Stemwave reads.

Host tests cover dispatch order, consumption, light mapping, the blink clock,
stage ordering, the ledger rule, loader ordering and release, and each
module's start, failure and stop paths against mock services. None of this
has run on an RX3: pad and LED behaviour, audio timing and live hook
replacement still need the hardware acceptance sequence.

---

<a id="doc-runtime-reinsertion-plan"></a>
### Runtime reinsertion and recovery plan

<!-- source: docs/runtime-reinsertion-plan.md | sha256: 4b9c99cbf4aa0a7b27b8a9047e9ae26208efa824b7d1182cfa386aec2b2d78c9 -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

<a id="doc-runtime-reinsertion-plan--contract"></a>
##### Contract

Reinserting an unchanged mod must leave the running `rbp` PID, its loaded core,
its hook order and its audio state unchanged. The orchestrator may recheck the
drive and repoint drive-dependent links. A changed module set, core binary,
startup setting or resource consumed only at startup requires a planned restart
when the media guard permits one. Unknown firmware, patch words or process state
must stop before writes.

The first local branch merges PR #34 with the current core layout. It kept the
same-boot removal of the former `librx3_stems.so` preload; PR #43 later dropped
it, so a deck hot-swapped from a v0.4.0 drive keeps that preload until it is
powered off. A second commit
avoids replacing unchanged core/logo images and avoids recreating stems/sample
links when they already point at the selected directory. Those changes do not
establish the full contract below.

<a id="doc-runtime-reinsertion-plan--verified-code-observations"></a>
##### Verified code observations

| Area | Current behavior | Consequence to test or change |
| --- | --- | --- |
| No-restart path | The core now publishes its PID on readiness; reuse requires that PID and an executable mapping of the installed core inode. The orchestrator also checks that the live `rbp` executable is the guarded file before proceeding, and a replacement launch checks its own PID marker. | Host tests cover stale markers, old/deleted mappings and executable mismatches; verify `/proc/<pid>/maps` and continuity on an RX3. |
| Core assets | Core binary and artwork are now compared and staged without changing live paths. Changed assets request a restart; unchanged files retain their inode. | Device validation must show that an unchanged insertion keeps the PID and that changed artwork appears only after a safe restart. |
| Samples | The active bank name, settings and numbered WAV contents now form a startup generation. A moved bank with identical bytes may repoint the live link; a changed or disabled bank stages its link transition and requests a restart. | Host tests cover moved, changed-name and changed-audio banks. Measure hashing cost and validate pad state/playback on the device. |
| Module removal | The ordered module index and active deck switches are now exported as `RX3_RUNTIME_MODULE_SET`. Removing or disabling a feature while Core remains selected requests a restart. | Host tests cover that comparison; removing Core itself still needs an explicit unload and guarded-word migration. |
| Recovery | Core and Logo changes are published after `rbp` stops. Old files remain in a private same-filesystem stage until the replacement is ready, and rollback restores them before relaunching the previous process. | Host tests cover deferred, partial-commit and optional-file rollback. Device and launch-failure validation remain; Samples links and module removal are not yet transactional. |
| Concurrency | `mod/autoexec.sh` uses the fixed `/tmp/rx3-runtime` workspace and now claims `/tmp/rx3-runtime.lock` before clearing it. | A concurrent invocation stops; a lock left by SIGKILL fails closed until reboot or manual inspection. Host contention is tested; device launcher behavior remains to verify. |
| USB after restart | The orchestrator waits for the new `rbp` to open its USB procfs channels, then sends `connect` and `mount` directly. The former block `add` replay could invoke the udev rule that runs `decrypt_autoexec.sh` again. | Host tests check message routing and missing mounts. Measure time to visible USB database and confirm no second autoexec launch on an RX3. |

<a id="doc-runtime-reinsertion-plan--decision-matrix"></a>
##### Decision matrix

| Event | Expected action |
| --- | --- |
| Same image, settings, startup resources and mount | Recheck state, keep PID and links unchanged. |
| Same image and settings, drive returns under another device name | Repoint drive-dependent links; keep PID. |
| New core, changed startup asset, changed sample bank or settings | Stage the new generation; restart only when the media guard says it is safe. |
| Module removed or disabled | Compare the complete desired module set with the live one; restart safely to withdraw the old feature. |
| Unexpected patch word, unrecognized binary or ambiguous live process | Stop without installing anything. |
| Another DJ drive mounted and restart required | Defer the change without stopping playback or replacing live resources. |
| SHIFT held on either deck when the USB runtime starts | Bypass this insertion before logging, locking, module loading or patching; an unreadable panel frame also bypasses it. Already active live mods require a restart to clear. |
| Startup or readiness failure after a restart | Restore the prior binary, core, resources and preload together, then verify the restored player. |

<a id="doc-runtime-reinsertion-plan--work-sequence"></a>
##### Work sequence

1. Record the desired and live generations: core hash, ordered module set,
   startup settings and startup resources. Keep drive-dependent stems paths out
   of that identity. Module selection and Samples content markers are
   implemented; an older build without them restarts once. Core removal still
   needs an explicit unload path.
2. Split preparation into read-only planning, private staging and one committed
   transition. A no-op does not rewrite assets. A deferred restart does not
   replace files used by the current process. Core/Logo and changed Samples
   links use private staging; a moved identical bank can repoint its live link.
3. Check the actual `rbp` executable, loaded core and current readiness. Avoid
   using a stale ready marker as sole evidence. State why a restart is requested
   in the session log. PID-bound readiness, executable identity and core
   mapping checks are implemented locally; device proof remains.
4. Make recovery generation-aware: preserve previous core/art files until the
   replacement process is ready, restore them on failure and test a second
   insertion after recovery. Core/Logo rollback and a subsequent file commit
   are host-tested; full orchestrator and device tests remain.
5. Exercise unchanged, moved, changed, removed, interrupted and two-drive
   cases in host tests. Validate the active core, framebuffer and useful input
   response in the emulator, then verify PID and playback continuity on an RX3.
6. On the RX3, test both SHIFT buttons held from before insertion through USB
   recognition, an ordinary insertion with the loading notice, and reinsertion
   after a mod is already active. Confirm the first two cases from the live
   process and UI, not from absence of a notice alone. Check that the one-frame
   EUP read does not interfere with normal panel input.

No hardware claim follows from host tests or the ARM build alone. The current
CI failure must also be resolved before release qualification.

---

<a id="doc-samples-local-projects"></a>
### Local sample projects

<!-- source: docs/samples-local-projects.md | sha256: 8b06f45ca6da4cb1e1e6ce414daa2ffcc80809ac1d3a8d21d8e6cb5ff9bce977 -->


The work is kept in `~/.rx3-toolbox/sample-projects/`: one project by
key path and audio copies named by their footprint. New sounds
And the pads read from a key are copied to that computer. The project remains
recoverable even if the original audio file disappears. No network access.

Each modification is transmitted to the local backup; the requests are
serialized and the latest consolidated changes. An immediate copy in
browser storage protects pending changes. The interface
Distinguished current backup, successful local backup, failed and sent state
on the key. A failure proposes Retry and prevents changing key before the
local backup. Projects are found by selecting the same path;
a change in volume name is not automatically identified.

Creation, bank change, name, pads, volume, SHIFT,
abolition and active bank remain local. "Save to USB Flash Drive"
send all modified banks, select active and then apply the
deletions. Modification of samples is suspended during this shipment.
Local backup is declared synchronized only after complete success.
Writing is protected by bank by the existing service; Failure
between two banks may leave a partial export, reported as unsynchronised.
The project remains intact to try again. Local audio copies are kept.

Validation: `test sample drafts.py`, `samples drafts.cjs`, bank tests
existing pre-listening; synthetic pywebview path targeted in `verify samples.py`.

---

<a id="doc-stem-package"></a>
### Package of items `.rx3stem`, versions 2 and 3

<!-- source: docs/stem-package.md | sha256: 454401e63b98c02bec3b82a23510c5e484d2e717272a9febcc9ebffb48f0b8e0 -->


Only one file `RX3 STEMS/<song name>.rx3stem` contains the items
their description and their waveforms. Automatic export and import
Toolkit manual produce this format. The old format `RX3STM1` and its
sidecars remain legible; they are not rewritten at simple reading.

<a id="doc-stem-package--contenu"></a>
##### Contenu

The package contains a binary index and an internal JSON manifest. Roles
currently offered by the Toolkit are voice or voice + battery. The bass
separate remains legible in old packages. Instrumental (or other instruments with several
stems) remains calculated from the original mix; his waveform is included.
The package is autonomous for its stems and waveforms; the original piece
The reader remains required for the complete mix and the remaining instruments.

- Each selected item is included in stereo PCM 44,1 kHz, signed 16 bits,
on the player's time grid, with its explicit role in the index.
- The waveform section contains 150 Hz columns of each role, including
the residual. It keeps the PWV3 or PWV5 format of the template when it is
is compatible. Without a usable template, a PWV5 grid is calculated and
the analysis identity is zero: no Rekordbox analysis is invented.
- Manifesto indicates version, roles, frame duration, format, metadata
of the piece, SHA-256 of the source file and prepared parameters provided.
- The entrances carry length, offset and CRC32. The reader refuses the
overlaps, unknown roles, truncated data, divergent temporal axes,
non-zero reserved fields and section corruptions.

The header is 64 bytes, little-endian: `<8sIIIIQQ24s>` — magic `RX3PKG2\0`,
version 2 or 3, header size 64, number of entries, input size 64,
Total size, number of frames and 24 bytes reserved null.
Each entry `<IIQII32s>` describes type, role, offset, length, CRC32,
zero reserved field and ASCII name supplemented by zeros. The types are PCM=1.
waveform=2 and manifest=3; PCM bits are voice=2, battery=4, bass=8.
The sections are contiguous: PCM in the order of roles, waveform, manifest.
Internal PCM `RX3STM1` and waveform `RX3WAV1` formats remain versioned.
The limit of the package is 512 MiB, included in the shared budget of both decks.

<a id="doc-stem-package--publication-et-lecture"></a>
##### Publication and reading

Toolkit prepares and verifies the complete package before a single publication
atomic with rereading. A waveform impossible to generate fails this
preparation; the old package remains present. The ancient `.rx3drums`,
`.rx3bass` and `.rx3wave` are withdrawn only after successful publication.
The cache and pre-listening read bounded sections of the package.

The core worker loads the package in memory, checks its sections and publishes
all the roles at once. An invalid package is refused in full.
The `waveform` service of the framework (API 4) copies amplitudes under the same
Reader barrier that the PCM; Stemwave does not retain any pointer to
the private state of the supplier.

<a id="doc-stem-package--stemwave-et-niveau-de-preuve"></a>
##### Stemwave and level of evidence

Enable `RX3 STEMWAVE=1` with the Stems provider. Detailed Waveforms
then use embedded amplitudes for partial selections.
The complete mix finds the native rendering. RX3WAV3 analyzes each combination
Audio separately; the envelopes are not added. The Blue preview still retains its historical native filter.
An incompatible axis retains the native waveform and produces a diagnosis.
Old files without embedded waveform now retain native rendering.

Validated on firmware 1.19 in QEMU on September 26, 2026: "DO IT", package
vocal + waveforms vocal/instrumental, activation instrumentale et vocale,
reading, pause, restoration of the full mix. Traces explicitly indicate
`stems package: PCM and embedded waveform verified` puis
`stem waveform: rendered embedded package amplitudes`.
Session : `rx3-emulator/outputs/rx3-machine/20260926-104838`.
One, two and three PCM items are also tested on the host side and
by C drive. The three display modes and fidelity to RX3 physical
remain to be validated; emulation does not certify them.

<a id="doc-stem-package--inspection-et-migration-dune-copie-de-travail"></a>
##### Inspection and migration of a working copy

Depuis `rx3-toolbox` :

```sh
python3 -m app.stems.package inspect '/chemin/morceau.rx3stem'
python3 -m app.stems.package migrate --drive '/chemin/copie-cle' \
  --track '/chemin/copie-cle/Contents/artiste/album/morceau.aiff'
```

The migration retains the existing PCMs and describes them as coming from the
format v1, without retrospectively certifying their separation. It rebuilds
waveforms and checks that the length of the song corresponds to the stems.
For the current test, only the copy `rx3-emulator/build/media/stemwave-usb`
has been amended; `~/Desktop/key` remained intact.

<a id="doc-stem-package--waveform-combinations-rx3wav3"></a>
##### Waveform combinations (RX3WAV3)

New packages retain RX3PKG2 framing, with an RX3WAV3 version-3 waveform
member. The 128-byte header, 64-byte directory entries, and six-byte column
stride are unchanged. Masks 1..3 represent INST/VOCAL, or 1..7 with DRUMS;
bits are INST=1, VOCAL=2, DRUMS=4. Silence is implicit. Every curve is analyzed
from the exact reconstructed PCM combination, with its own PCM hash.

Each 150-Hz cell stores BLUE/PWV3 (one byte), RGB/PWV5 (big-endian word),
and PWV7 (three bytes, low/mid/high). PWV7 replaces the approximate stacked
0..31 band heights of RX3WAV2. The new version prevents confusing those
representations. Readers retain RX3WAV1/2 support; old v2 BLUE/RGB remain
usable, while detailed 3Band falls back until its waveform is regenerated.
Verified cached PCM is reused without repeating separation.

The PWV7 analysis uses the same quantized stereo-to-mono projection as RGB,
Butterworth low-pass 300 Hz, band-pass 250–1200 Hz and band-pass 3000–9000 Hz.
Integer millisecond peaks feed envelopes with 300/200/100 ms look-back and
0.99/0.98/0.97 release factors. Gains come from 1200 whole-track windows,
are peak-limited and quantized to hundredths; the high band has a cosine
transfer. There is no new storage cost, no intermediate-volume combinations.

Core waveform service formats: 0 BLUE, 1 RGB, 2 legacy band heights, 3 PWV7.
PWV7 envelopes overlap: the renderer converts their boundaries to successive
coloured layers with the native mixed palette, rather than stacking their
absolute heights. Firmware display modes remain BLUE=0, RGB=1, 3Band=2.
Full mix continues to use the native waveform. Overview handling is unchanged.

An optional hash-pinned real-export regression uses
`RX3_WAVE_3BAND_MANIFEST` (operator-local JSON with source/dat/ext/2ex paths
and hashes). It compares the entire calculated PWV7 byte stream with the
export, not an image or a few samples. This does not certify every codec or
hardware rendering.

<a id="doc-stem-package--waveforms-facultatives-et-calcul-diffr"></a>
##### Optional Waveforms and Deferred Calculation

The box "Calculating the waveforms of the stems" is checked by default and its choice
is stored in the interface. It applies to separation and import.
Unchecked, it allows to publish PCMs without launching waveform analysis.
It does not remove waveforms from a re-used package. The choice does not make
part of the identity of the separation cache.

A single audio package retains the magic `RX3PKG2\0`, but uses **version 3
package header** and manifest. Its input waveform exists in
index with zero length and CRC; It contains no byte.
The manifest bears `waveform: null` and keeps the SHA-256 of the source piece.
The PCM and manifest sections remain mandatory and not empty. One length
waveform null is prohibited in version 2. Former readers refuse the
version 3; You must install the updated Stems module for these packages.
Packages with waveforms remain in version 2, with an RX3WAV3 section.
These two version numbers relate to separate structures.

The reader reports voluntary absence by `0xfffffffe` to the waveform service.
Stemwave then keeps the original display before any write, preview included.
The incompatible axis diagnosis remains `0xffffffff`.

In Stems, **Preparing the items** processes the selected playlist: preparation
in three items, conversion of old formats, addition of missing battery
and completion of waveforms. Valid complete packages are retained. APIs
maintenance of waveforms remain available for compatibility.
They check the complete package and the identity of the song
original, reuse PCMs and preserve their provenance. The new package
is checked before atomic replacement; an error or cancellation before
publication keeps the old. The external manifest is updated after the
package; an error writing at this stage leaves audio usable but can
require a new recalculation of this manifest.

Size limits and estimates take into account choice. Add
waveforms can make a single audio package too voluminous close to the limit:
the deferred calculation controls this limit before analysis and then keeps the package.

<a id="doc-stem-package--gain-preserving-pcm-format-3"></a>
##### Gain-preserving PCM (format 3)

New preparations bypass audio-separator's output peak normalization and write
floating-point intermediate WAVs. Input normalization, where the architecture
uses it, is still undone before encoding. PCM stays stereo s16 at 44.1 kHz.
The RX3STM1 header's format field is 3; bytes 32–35 contain a little-endian
float32 playback scale in [1, 64], with bytes 36–63 zero. Stored samples are
divided by this scale to fit s16; the reader restores it before mixing.
NaN, infinity, out-of-range scales and nonzero remaining bytes are rejected.
Format 2 keeps its zero-filled reserved field and unit gain.

The preview, waveform analysis, standalone loader and package loader use the
same scale. RAM and file size remain unchanged. An older mod rejects format 3,
so reinstall the mod before using newly prepared stems on the RX3. Existing
normalized files cannot recover their true scale from their header; regenerate
the affected role from the original track. The separator cache identity changed.

Validation: `test stems gain` exercises >0 dBFS preservation, cancellation,
preview transport, every waveform mask, native mixing and malformed gains.

<a id="doc-stem-package--hauteurs-rgb-hors-plage"></a>
###### RGB heights off the beach

The PWV5 calculation cap heights at 31 before encoding. A peak in a
millisecond excluded from the normalizer can otherwise produce a height greater than
31; a binary mask would drop that height to zero or low
value. The ceiling keeps a full peak. It also corrects an overflow
present in a column of the native reference Ladies
a voluntary difference with Pioneer export. RGB waveforms already
prepared can be recalculated from the Stems screen, without further separation.

---

<a id="doc-stems-migration"></a>
### Migration of release items v0.5.2

<!-- source: docs/stems-migration.md | sha256: 9d9f600bee243e1a29ac2f0e6656ab5ca1b5c0f37a16f25d12f4bcbf56ed2b50 -->


Release verified on GitHub on September 27, 2026: [v0.5.2](https://github.com/Tratosca/rx3-toolkit/releases/tag/v0.5.2). The local and remote annotated tag corresponds to `2a49406c3d75113ada74ed0190dfcf1618275baa`, commit `73bf2cedda4d1bab4666ae7f43efce59da265255`.

The published generator calls `write sidecar(..., sample format="s16")` ([source of release](https://github.com/Tratosca/rx3-toolkit/blob/v0.5.2/tools/rx3 stems/job.py)). The `RX3STM1` container contains a 64-byte header followed by stereo PCM16 at 44.1 kHz. The new package can embed this file without changing a single audio byte.

<a id="doc-stems-migration--parcours-dans-stems"></a>
##### Route in Stems

1. Select the USB drive and open its library or export XML.
2. Select the playlist to prepare.
3. Click **Prepare the items**. The mode is set to **voice + battery + instrumental**, with the fast preset (`quick`, Democs to a shift) for recalculations. The old quality and number settings no longer alter this behavior.
4. The same job checks each title: it keeps valid complete packages, adds the battery to existing voices, converts old files and completes the Blue/RGB/3Band waveforms. No preset change alone triggers a new separation of a valid package.
5. Cancel or restart the same button to interrupt or resume. Completed titles are retained. Only the selected playlist tracks are processed.

There is no more migration window or separate waveform completion button. Former `stems migrant` calls delegate to the same preparation job with their selection of titles; they no longer offer conversion into two stems.

<a id="doc-stems-migration--ce-qui-change-dans-les-fichiers"></a>
##### What changes in files

**Title already with voice and battery:** exact copy of the old stems in the current package and CPU calculation of waveforms for combination of stems. No audio separator or encoder is launched for the existing Stem. The decoding of the original piece is only used for waveform analysis and length verification.

** Missing battery:** the existing separation engine produces the missing battery from the original piece. Only this new Stem is encoded and aligned. The historic vocal stem remains unchanged. A model can calculate multiple outputs internally; His new vocal results never replace the old stem.

Historical files are copied and verified in `RX3 STEMS/backup-v0.5.2` before any replacement. A different backup is never overwritten. The new package is checked and published by atomic replacement. The old supplementary files are kept. An error in calculation or cancellation before publication leaves the old stem usable. An interruption after publication keeps the package finished and its backup.

The remux does not correct a historical misalignment and does not claim to certify its provenance. Incompatible lengths are refused; no silent adjustment masks the difference. Old floating files created outside the standard v0.5.2 path are not implicitly converted to PCM16.

Recent packages in two items also follow this path: their voice is copied without reencoding, and the source of the new battery calculation is recorded separately. Recent packages are associated with their source by the embedded SHA-256, even if the external manifest is missing. A modified source triggers a new preparation; a corrupted package is reported without crushing.

Migrant packages are intended for the current mod. No migration was executed on a real key during development.

<a id="doc-stems-migration--prvisualisation"></a>
##### Preview

With prepared waveforms, sounds arrive in binary blocks of two seconds in a low latency audio context; play is available from the first block. When it already works, play and seek start without waiting for promise; switching changes the winnings directly. A pause also cancels a start still waiting to wake up the context.

A local worker analyzes PCM combinations signed by bounded blocks. It keeps filters between blocks and calculates envelopes by selection; Stem envelopes are not simply added. The 3Band, Blue and RGB performances cover the whole piece and follow the active items. The style is preserved locally. No analysis calculation or Python call is required when switching. This pre-listening representation does not claim a pixel to pixel identity with the graphics resources of the RX3 player.

<a id="doc-stems-migration--vrifications"></a>
##### Verifications

The tests cover bit-to-bit copying, backup, recovery, refusal of a different backup, addition of battery without voice replacement, differences in length, cancellation before publication and actual creation of waveforms on synthetic audio. The JavaScript tests cover the synchronous audio path, the non-stop switching or Python call, the local seek, outdated responses, cancellation during the audio alarm, cancellation of identical signals and continuity of filters between blocks. The acoustic latency of the output device and the reading of packages on real RX3 still need to be measured.

<a id="doc-stems-migration--chargement-progressif-de-la-prvisualisation"></a>
##### Progressive loading of preview

Packages with prepared waveforms use a strictly local HTTP server
(`127.0.0.1`, ephemeral port, random token per session). No arbitrary file
The two-second PCM slots of the session are available.
The original file is decoded in the background by FFmpeg. The transfer transports
original float32 and PCM16 studs, without audio base64 encoding
Conversion loops per sample to Python. The gain of each stem is
returned in the browser, with the same rounded float32 and the same management
silence as the reader.

The roles are programmed on the same Web Audio clock with several blocks
in advance. Switching acts on persistent gains without restarting
sources. An already loaded displacement is local; an area still absent is
requested as a priority, with possible waiting time for its reception. One
sub-feed suspends promotion to the last available block. Closing
or a song change cancels requests and releases the decoder and server.
The files without prepared waveforms keep the previous scan path.

Local measures of 27 September 2026 on Antisocial (323.76 seconds, voice + battery):
- former Python course: 8.58 s to produce all Base64 blocks, excluding
transport pywebview and build buffers in the browser;
- new Python course: metadata in 25 ms, first block in 78 ms;
- Real WKWebView: first block ready in 239 ms, metadata included, with
88 200 frames on 14 277 888 loaded. The test is silent and does not measure
audio output latency or performance on Windows.

Tests : `tests/stems_audio.cjs`, `tests/stems_preview.cjs`,
`tests/test tems preview.py`. They cover early start,
block synchronization, winnings, priority seek, pause, answers
obsolete, cancellation, source integrity and server restrictions.

---

<a id="doc-title-visibility"></a>
### Deck title visibility — Asshole mode

<!-- source: docs/title-visibility.md | sha256: 7782d306b31c2babf7d7abb23016dd6a80ea7130a41474be465ae766dc14848b -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

Status: second hardware run painted both eyes, but tapping did not toggle them.
The current candidate repairs screen gating and replaces pixel strokes with
supersampled bitmap artwork; hardware retest pending.

<a id="doc-title-visibility--dj-behaviour"></a>
##### DJ behaviour

An optional screen module replaces each performance deck's musical-note icon with
an eye. A completed tap hides or restores that deck's title. A drag outside the
button cancels the gesture, even if the finger returns before release. The two
decks are independent. New tracks retain the current choice; restart restores
visible titles. Other track metadata, BROWSE and Now Playing remain unchanged.

The visible eye occupies the native note position. Its 38 × 50 touch target stays
inside the title background, before the title text. No extra pad tab is needed.

<a id="doc-title-visibility--firmware-evidence"></a>
##### Firmware evidence

The local extracted **rbp 1.19** used for inspection has SHA-256
`60bcbd8876116bf09f0d8f747f95d7c7d3081ebd39d6fe14d56005a22f7f3b09`.
This implementation was derived from native objects, not from a newer MOLE binary.

- `ui_CTRL_COUNTER_CounterInfoUpdate` (`0x002899d8`) selects the active winscape's
  deck-counter instances **2480** and **2569**.
- The exported native object properties identify title group **64**, title text
  **62**, and musical-note image **61** in the table at `0x0052b0e8`.
  The suffixes 22/24/25 in symbol names are not runtime IDs. The first hardware
  run exposed this mismatch; the module loaded but could not match its objects.
- `Obj_CTRL_COUNTER_GRP_TITLE_TEXT_TITLE_24` (`0x00538f00`) contains local bounds
  `(135,15)-(599,48)`. `NS_GlyphText_CreateFromProperty` (`0x00279414`) copies
  those bounds to glyph offset `0x18`.
- The native music-icon property (`0x00538ee8`) starts at `(107,15)` and uses
  image ID `0x0bf3`. The background property (`0x00538f2c`) starts at `(96,4)`.
- The adapter checks native object **identity** inside the active counter, in
  addition to the cheap geometry/image-ID filter. Shared music icons and similar
  text elsewhere do not match.
- Native lookup, invalidation, render-origin and rectangle-fill entry points have
  byte guards. An unexpected ABI disables the adapter. Firmware 1.20 is listed
  alongside existing core modules but still requires its own hardware acceptance;
  these 1.19 observations are not a 1.20 measurement.

Text observers run before display suppression. The original text buffer is never
changed. A toggle requests native invalidation of the entire title group, including
its background and icon, on the UI thread. No framebuffer patching or track-list
lookup is introduced. Touch handling requires the performance-screen gate and the
same current native counter instance that supplied the eye's geometry. The
counter, title group and icon must also remain visible.

The title-visibility service owns native gestures and invalidation; the module
owns visibility state and artwork through its provider. Module API version is 17. The eye uses 26 × 24 RGB565 bitmap variants with supersampled edges,
rendered in one native image call. The shared image service copies each bitmap
once; native image resources and their caches are not overwritten.

<a id="doc-title-visibility--host-verification"></a>
##### Host verification

`python3 -m unittest tests.test_title_visibility tests.test_framework`

Tests execute the C service and adapter against fake native UI objects. They cover
independent toggles, owner lifecycle, restart state, gesture cancellation, exact
object matching, unmodified metadata, new-track state, screen gating, translated
hitboxes, both theme colours, invalidation and adapter refusal. This is **not**
evidence that the hardware painted the eye or that native invalidation latency is
acceptable. `make hook` checks ARM compilation; the full suite checks integration.

<a id="doc-title-visibility--additional-hardware-acceptance-all-not-run"></a>
##### Additional hardware acceptance (all NOT RUN)

These cases supplement the [0.6.0 acceptance plan](docs/acceptance/0.6.0/ACCEPTANCE.md#doc-acceptance-0-6-0-readme).
Prepare two tracks with distinct titles, including a long accented title, plus a
third track for replacement. Export them normally; enable Asshole mode and core.
Repeat with Asshole mode alone, then alongside KEY/STEMS/Samples/Theme/Now Playing.

| ID | Action | Expected result |
| --- | --- | --- |
| AH-01 | Boot, load both tracks | Both titles visible; two open eyes replace notes, no overlap |
| AH-02 | Tap left eye, then right eye, then restore each | Only the selected title changes; correct open/closed icon |
| AH-03 | Hold, drag off, return, release; start outside then drag onto eye | No unwanted toggle and no native action triggered |
| AH-04 | Hide, load the third track, unload/reload USB, load again | Choice retained on that deck; no title flash; other deck unaffected |
| AH-05 | Use the long accented title, leave playing for 60 seconds, hide/restore repeatedly | No text residue or scrolling leakage; full title restored |
| AH-06 | Hide, enter BROWSE/search/info/settings, touch the former eye position, return | Native screen works; no invisible eye action; hidden state retained |
| AH-07 | Change dark/light theme, return from other screens, refresh displays | Eye remains legible, no old note or crossed-eye residue |
| AH-08 | Play both decks; operate tempo, cue, KEY, STEMS and Samples | Audio and non-title deck controls unaffected |
| AH-09 | Inspect BROWSE and Now Playing while a title is hidden | Original metadata remains available in those features |
| AH-10 | Restart; then build without the module and restart | First: titles visible. Second: native notes and titles, no eye touch interception |
| AH-11 | Repeat on firmware 1.20 | Same results; record version and core hash separately |

Capture before/after screens and logs for each firmware, including the built core
hash. Record toggle latency and any audio underruns during AH-08; do not infer
performance from the host gesture tests.

<a id="doc-title-visibility--second-trial-input-diagnosis"></a>
##### Second-trial input diagnosis

A HEADER_LAYER text draw cleared `overlay_seen_us`, even while performance
controls remained visible. This disabled both eye and custom-tab interception
until another ZOOM/GRID draw. The screen gate now reads `BrowseUiIf` display
state, as native touch dispatch does: `UiNotifyDispInfoUpdate` at `0x000ff58c`
publishes player states 1/2, BROWSE 3, and other distinct states for other views.
Native object identity and show checks remain required for each eye.
`TouchStatus` carries pixel coordinates; the previous speculative 4096-unit
conversion also corrupted lower-screen touches and has been removed.
Host tests now execute the complete touch hook for press/release, browser
exclusion and a return to the second player view, without any fresh tab draw.
The next hardware trace records eye hitbox origins and hidden-state transitions.

A second input defect omitted the native window translation from hitboxes.
`NS_GlyphRender_InitialOffsetPos` excludes type 0x14 windows, while its ABS
variant includes them. Normal counter windows start at (10,584)/(650,584), with
a (0,-4) child translation. The adapter now adds the live ancestor window's
signed position for touch coordinates only; drawing remains window-local.
Tests use these independent native property values, rather than an assumed
render origin of (0,580). A missing window disables touch on that eye.

<a id="doc-title-visibility--ownership-module-api-17"></a>
##### Ownership (module API 17)

Asshole Mode owns hidden-deck state, the toggle callback, eye coverage and themed
RGB565 variants. Core accepts an exclusive `rx3_title_provider` and handles only
native object identity, touch capture and invalidation. Bitmap registration copies
pixels into Core-owned native records; the module withdraws its title provider
before releasing image registrations. These descriptors remain resident for the
process lifetime. This is not a hot-unload protocol.

---

<a id="doc-transposition"></a>
### Transposition reference and compatibility

<!-- source: docs/transposition.md | sha256: 7c032435461e509b307a5f8379f896bfacb8bd3332d61e0937ede2e3684fe171 -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

The Harmonic mixing category contains independent Key Shift and Key Match modules. Key Sync requires both and owns the automatic mode and range settings. Key Shift alone exposes only the manual stepper. BROWSE suggestions and KEY SYNC share the optional Key Match rule mask. New desktop preferences use compatible mode, a one-semitone allowance and no extensions. Saved preferences are retained. Old runtime packages without settings keep their historical defaults; newly generated packages always contain explicit values.

<a id="doc-transposition--reference-contract"></a>
##### Reference contract

The BROWSE service publishes a copied local MASTER index, effective Camelot key and 24-bit native compatibility set. KEY SYNC consumes this contract; it does not infer that the other deck is MASTER. The reference deck has an inert MASTER status. No local MASTER, unknown reference data or a stale source key produces no sync action.

The native set is captured when BROWSE processes its track list. If BROWSE has not supplied a usable set yet, KEY SYNC waits for that data. A load notification clears the corresponding published key and native snapshot. A reference-deck change rejects the previous deck's snapshot. A published source key inconsistent with the snapshot also rejects it. The service carries source keys separately from shifts and rotates the accepted set with a transposed MASTER. The native Traffic Light display flag remains in control of BROWSE highlighting. Native green classifications remain authoritative; the module no longer adds presumed classic matches independently.

The stored music-ID device byte identifies a storage source, not a deck. Both decks may load from the same USB source. MASTER association uses the explicit native per-deck flag and never derives a deck number from that byte. Network or ambiguous MASTER states are unavailable to KEY SYNC.

<a id="doc-transposition--static-firmware-evidence"></a>
##### Static firmware evidence

The inspected 1.19 rbp SHA-256 is `60bcbd8876116bf09f0d8f747f95d7c7d3081ebd39d6fe14d56005a22f7f3b09`. `GetTrafficTargetTrackInfo` at `0x001c7da8` calls `CmnFunc_CmnInfo_GetSyncMasterPlayerNo`, checks local MASTER flags via `CmnFunc_CmnInfo_IsMasterON` at `0x0018579c`, and then obtains the playing music ID. Its native fallback can consult the on-air player; the modification requires an unambiguous local MASTER for sync offers.

`UpdateTrafficLightKeySet.part.0` at `0x001c7e9c` populates the four key IDs at BROWSE context offsets `0x10b08` through `0x10b14`. `GetTrafficLightOnFlg` compares candidates against those values. The shared service copies those actual values instead of substituting a generic wheel formula. IDs are one-based, interleaved A/B; the public contract is zero-based. The MASTER accessor's first eight instruction bytes are checked before use on ARM.

This is static 1.19 evidence and host-test coverage, not hardware validation or proof of other firmware versions. On an unsupported MASTER accessor, the service returns an unavailable reference.

<a id="doc-transposition--preview-and-checks"></a>
##### Preview and checks

The preview reads no USB drive, player or music library. Its fictional MASTER is 8A, with a declared native example set of 7A, 8A, 8B and 9A. All candidate colours and KEY SYNC results are calculated by the Python service using the current controls. The pure C solver and Python implementation are compared across 82,944 combinations of source key, reference key, selected rules, mode, range and existing shift. Native-set tests include an observed set that differs from classic wheel adjacency, MASTER changes, source-device independence, pitch changes and load invalidation. WebKit verification covers both languages at 880x560.

Not yet run on hardware. Hardware acceptance must check changing MASTER while KEY is open, loading a new MASTER track, transposing MASTER before reopening BROWSE, source-drive changes, native Traffic Light settings and the absence of an actionable KEY SYNC on MASTER.

<a id="doc-transposition--deck-key-metadata"></a>
##### Deck key metadata

Key Shift observes `UiBrowseComm_SetPlayTitleLine` and `UiBrowseComm_ConvInfoListToDeckList` after the native browse communication task updates its deck cache. `getUiPlayKeyLinePointer` uses deck indices 0 and 1; category 15 contains the UTF-16 key. The observer performs no database request or drawing. An empty or invalid key clears the previous value. Decoder loading still resets pitch, but does not erase newer metadata. Text observation remains a fallback if the guarded native hooks cannot be installed.

The machine emulator reproduced a missing DECK 2 key with DECK 1 empty: the native panel showed 1A and Key Shift showed KEY --. Observing the native deck cache made Key Shift show 1A for that same load. Hardware validation remains pending.

MASTER changes also use the latest published deck key immediately. If the native Browse compatibility snapshot still belongs to the previous MASTER or track, Key Sync temporarily uses the classic Camelot set (same key, relative major/minor, adjacent wheel numbers). A matching native snapshot takes precedence once available, preserving its exact key set. No MASTER or an unknown key yields no automatic action.

---

<a id="doc-troubleshooting"></a>
### Troubleshooting

<!-- source: docs/troubleshooting.md | sha256: 4892e3b533c22d5a01170c0da10d1e8e305d6f8043cb9147ffa08cc6aeec1b05 -->

<!-- SPDX-License-Identifier: MPL-2.0 -->

Symptoms, in the order you are likely to hit them. Each heading is linkable.

<a id="doc-troubleshooting--macos-says-the-application-is-damaged"></a>
##### macOS says the application is damaged

It is unsigned, and macOS refuses unsigned applications that carry a download marker. Clear the marker on the unpacked `.app`, wherever you actually put it, not on the `.zip`:

```sh
xattr -rc "/path/to/XDJ-RX3 Toolkit.app"
```

Control-click then Open used to be enough. Recent macOS releases no longer offer that path for an unsigned application.

On Windows the equivalent is a SmartScreen dialog: choose **More info**, then **Run anyway**.

<a id="doc-troubleshooting--nothing-happens-when-i-insert-the-drive"></a>
##### Nothing happens when I insert the drive

Check three things, in this order:

1. the file is named exactly `autoexec.bin`, lower case, no second extension;
2. it sits at the root of the drive, not in a folder;
3. it was built for a firmware the RX3 is actually running, which is `1.19` or `1.20`.

If the RX3 does not see the drive at all, it is formatted as something other than FAT32 or exFAT, or it was unplugged without ejecting. It is always one of those two.

A key file that is empty, or that holds something other than the key on its first line, produces an `autoexec.bin` the RX3 decrypts to garbage and silently ignores. There is no error on the device.

<a id="doc-troubleshooting--the-drive-disappears-after-the-patch-is-applied"></a>
##### The drive disappears after the patch is applied

Applying a module restarts the player. The restart misses the announcement the drive made when you inserted it. The runtime now waits for the replacement player's USB channels, then sends it the mounted drive's `connect` and `mount` messages directly. In the log this reads `announced mounted /dev/... to rbp pid ... via USB1` (or `USB2`). It does not replay the block-device hotplug event, which could rerun `autoexec.bin`.

The player may still need time to read the drive database after this announcement. Keep the drive inserted while it loads; do not unplug and reinsert it to force detection. Timing and UI behavior still need RX3 hardware validation.

<a id="doc-troubleshooting--the-interface-does-not-come-back"></a>
##### The interface does not come back

Remove the drive and power cycle. The RX3 returns to stock, because nothing was written to it.

To find out why, rebuild with the **Session logging** module ticked, reproduce, and read `RX3_RUNTIME/session.txt` from the drive on your computer. See the two sections below.

<a id="doc-troubleshooting--there-is-no-session-log-on-the-drive"></a>
##### There is no session log on the drive

Expected. Session logging is a module of its own and is not selected by default, so an ordinary build writes nothing to the drive at all.

Tick **Session logging** in the builder to get `RX3_RUNTIME/session.txt` and the player's output. **Eject the drive from the RX3 when that build is in use, never pull it out**: the player keeps the log file open for as long as it plays, so pulling the drive out mid-write can corrupt it. The open handle also stops the kernel releasing the device, which is why a drive pulled out while logging comes back under a different name.

<a id="doc-troubleshooting--the-session-log-says-stop-or-failed"></a>
##### The session log says STOP or FAILED

Delete `autoexec.bin` from the drive before using the RX3 again.

`STOP:` means a precondition failed and nothing was modified. The most common one is `STOP: unsupported rbp SHA-1`, which means the player binary is not one the runtime recognises. That is a firmware other than `1.19` or `1.20`, or a build of one of them this project has not seen.

A drive that was removed and pushed back in without a power cycle used to report that same `STOP`, because the player binary carried the writes of the first run and no longer matched the state it started from. It no longer does: the guarded words are put back to their stock values before the comparison, so an already-patched session is recognised and the log says `accepted rbp SHA-1: … (already patched; normalises to …)`.

`FAILED:` means something went wrong during modification and the previous state was restored automatically. The exception is a player that exits straight after being relaunched: there the previous state is what just died, so the stock binary is put back instead and this runtime's shared objects are taken out of the preload. The log then says `stock rbp restarted`.

Either way, attach the full `session.txt` when reporting the problem.

<a id="doc-troubleshooting--slip-loop-pads-still-create-loops"></a>
##### Slip Loop pads still create loops

No valid `.rx3stem` matched the loaded track. This is the intended fallback, not a failure: an unprepared track behaves exactly like stock.

<a id="doc-troubleshooting--a-prepared-track-has-no-stem-controls"></a>
##### A prepared track has no stem controls

The stem and the audio file must share exactly the same name before the extension. `Artist - Title.mp3` needs `Artist - Title.rx3stem`. A trailing space, a different dash character, or a renamed audio file all break the match.

Compare the names on the drive, not the names in your library. Rekordbox cuts a filename to 44 characters when it exports the track, so a long title reaches the drive shortened while the library keeps it whole. The app applies the same cut. A stem generated before it did needs the same treatment: keep the first 44 characters of the name and the `.rx3stem` extension.

Check also that `RX3_STEMS` sits at the root of the drive and not inside another folder.

<a id="doc-troubleshooting--the-instrumental-still-has-the-vocal-in-it"></a>
##### The instrumental still has the vocal in it

The vocal pad works, the instrumental pad does not, and the vocal is as loud as ever rather than merely leaking. The stem and the audio the deck plays are on different timelines.

You used an older version: please generate the track again with a current version. An MP3 or AAC file declares samples its encoder prepended, which FFmpeg drops but the deck plays; a stem built without accounting for them sits about 25 ms early, which is far more than subtraction tolerates. Releases before this handling shipped are affected only for lossy sources that declare padding, which is why some of your tracks work.

If the run reports that the padding could not be measured, the source is one the pipeline could not line up. Convert it to WAV or FLAC and generate it again.

<a id="doc-troubleshooting--the-app-reports-a-missing-runtime"></a>
##### The app reports a missing runtime

Use **Install** in Advanced options, Runtime tab. Or point `RX3_SEPARATOR` and `RX3_FFMPEG` at your own installation of audio-separator and FFmpeg, which the application prefers over its own copy.

<a id="doc-troubleshooting--runtime-installation-refuses-to-start"></a>
##### Runtime installation refuses to start

No Python between 3.10 and 3.13 was found on your computer. Install one from [python.org](https://www.python.org/downloads/) and retry. The newest supported one installed is the one used.

<a id="doc-troubleshooting--every-track-fails"></a>
##### Every track fails

If separation itself completes and then every track fails, the managed environment is incomplete. Use **Install** again in Advanced options, Runtime tab. The same button completes an environment that already exists, which is the fix for a runtime installed by an older version.

If the failure mentions `No such file or directory: 'ffmpeg'`, the runtime is from a build that did not yet bundle FFmpeg. Reinstall the runtime, or install FFmpeg so it sits on `PATH`.

<a id="doc-troubleshooting--separation-fails-partway-with-an-ffmpeg-filter-error"></a>
##### Separation fails partway with an FFmpeg filter error

The FFmpeg on your `PATH` is missing a filter the pipeline needs. Install the separation runtime, which brings a complete copy the application prefers, and the runtime summary will name the filter that was missing.

If you set `RX3_FFMPEG` yourself, that override is used as given and a gap in it is reported rather than worked around. Point it at a complete build or unset it.

<a id="doc-troubleshooting--the-gpu-is-idle-during-separation"></a>
##### The GPU is idle during separation

The runtime was installed for a different accelerator. The Runtime tab says so. Select **Reinstall**, which rebuilds the environment rather than completing it, because a CPU-only PyTorch cannot be accelerated afterwards.

The job log reports a fallback to the CPU whenever one happens.

On an Intel Mac this is expected and cannot be changed: audio-separator gates its Metal path on an ARM processor.

<a id="doc-troubleshooting--the-waveform-still-shows-the-full-track"></a>
##### The waveform still shows the full track

Expected. The waveform is precomputed from the file and is not rebuilt from the modified audio stream, so it does not follow the pad state.

<a id="doc-troubleshooting--stems-or-leds-are-wrong-across-two-decks"></a>
##### Stems or LEDs are wrong across two decks

Reproduce with one prepared track per deck, then attach both `RX3_RUNTIME/session.txt` and `/tmp/rx3-stems.log` from the device. The second file needs the Telnet module to be reachable.

---

<a id="doc-waveform-formats"></a>
### Waveform formats of stems

<!-- source: docs/waveform-formats.md | sha256: 8e26aa82a4e512128470a2acc5ac34d3f1966fbe6278197b7fd9f945386d7e5e -->


The Toolkit prepares together **Blue, RGB and 3Band** for the seven
audible combinations of the three-stem mode. No choice of format or confirmation My Settings is
necessary. Changing the RX3 display therefore does not require recalculation for the
new packages.

<a id="doc-waveform-formats--calcul-et-compatibilit"></a>
##### Calculation and compatibility

The installed engine uses NumPy and SciPy to decode the source once,
Filter blocks of two seconds in memory and produce all three formats.
He does not write PCMs or intermediate filtering. The memory estimate is
limited to 512 Mio; beyond, or without this engine, the previous path remains in use.
This estimate is not a memory measurement available on the computer.

The old packages remain legible. **Prepare the items** completes the formats
missing in the selected playlist, in the same job as migration and
addition of battery. Three already complete and valid items packages are
retained. There is no window or separate completion button.

The completion checks the identity of the source, copies existing PCMs without
separation and reencoding and replacing the package in an atomic manner. Cancellation
does not publish the current song; the pieces already finished remain valid.
Old My Settings format and print profiles no longer condition
this journey. Explicit format APIs remain available for compatibility.

<a id="doc-waveform-formats--lecture-et-contrat-binaire"></a>
##### Reading and binary contract

The RX3PKG2 container is kept. The complete preparation uses RX3WAV3,
MULTI format, 150 columns/second: one Blue byte, two RGB, three 3Band.
RX3WAV4 single format remains legible. Number 4 refers to this variant of
storage; Using version 3 for all three formats is not a regression.

The current mod provides the format chosen on the RX3. For an old package where
format missing, it retains the native waveform of the original piece, which does not
Then do not reflect the cut items. The sound of the poles remains usable.
Preview directly uses the stored columns.

<a id="doc-waveform-formats--mesures-et-validation"></a>
##### Measurements and validation

On Antisocial (5 min 24 s), the integrated path produced the three formats and
seven combinations in **17.274 s**, including worker launch, during a test
local also accompanied by automated tests. The Old Full Path
measured 37,216 seconds. The warm prototype was 13.430 s. These measures exclude
separating and publishing the package on USB; These are not guarantees.

The 2,040,306 bytes of the section are identical to the complete reference:
`1f89e913beef729aff6982d2a3c41ed18576a30c03af8d26bbee4046644f3ea2`.
Windows, distributed package and a physical RX3 player are not validated by these
Local testing.
