<!-- SPDX-License-Identifier: MPL-2.0 -->
# MASTER REC

Records the master to USB1, USB2 or both. `master-rec.target` is `both`
(default), `usb1` or `usb2`, changed in UTILITY > RX3 TOOLKIT > MASTER REC. A
change counts from the next recording.

## One drive

rbp has one recorder, `mixerengine::WavWriter`, which it points at USB2 when that
drive mounts. To record to USB1, the module points it at USB1 when the key is
pressed and hands USB1's storage manager to the key handler, which only asks it
whether a drive is mounted. Once the recording ends the recorder points back at
USB2. The folder is read again before every recording to USB1, so a drive
exchanged in between never has a recording replaced.

USB1's manager does not know that its drive can be recording. When it is about to
unload the decks, the module ends the recording first and lets it go on once the
file is closed. USB2's manager is told that nothing is being recorded meanwhile,
so USB2 may come and go.

## Both drives

rbp records to USB2 as in stock. Each block it has written (8192 frames, behind
its recording compressor) is copied into a 2 MB ring, 11.8 s of audio, and a
thread of the module writes it to USB1. The recorder thread never waits for USB1:
when the ring is full the block is left out of the copy and the log says how many
frames are missing. TRACK MARK and the end of the recording travel with the audio,
so both files split at the same frame.

The file on USB1 has rbp's own header, rewritten after every batch, and is flushed
every 5 seconds. It is `RECTMP.WAV` until it closes. A number already on the drive
is skipped.

The ring and the thread exist from the first such recording on. Nothing is
allocated before.

## Limits

- Nothing on the screen says that the copy on USB1 stopped. The log does, with
  Session logging on.
- When rbp's recording to USB2 ends, for any reason, so does the copy.

`rx3_rec_copy.h` holds the copy and runs in the host tests.
`rx3_master_rec_module.c` holds the hooks.
