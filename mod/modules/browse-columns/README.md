# Browse Columns

Adds a third metadata column to the native Browse track list. With Rating,
the second column shows BPM and the Camelot key on every track page. Other
choices keep both native columns as configured in rekordbox. Folder/category
navigation remains native. While this module is active, the floating Browse
LOAD 1 / LOAD 2 buttons are hidden and their touch actions are disabled. The
selected row keeps all three values; use the physical LOAD buttons to load a
track. Other screens retain their native controls.

Tap a track-list column heading to sort the complete native list by that field;
tap the active heading again to reverse its order. A small arrow identifies the
active heading and direction. The selected track is retained by its database ID,
and sorting does not replace the configured columns. A drag away from the
heading cancels the tap. Folder/category lists and an open native menu do not
capture these gestures.

Overflowing text in the selected row reuses the two native scrolling surfaces.
It pauses for two seconds, moves at 50 pixels/second until the last character
has left the cell (plus 24 pixels of trailing space), then returns to the start
and pauses again. The added third field stays visible; it does not gain a
separate scrolling surface.

Choose **BPM** (default), **Key (Camelot)**, **Artist**, **Duration**, or **Rating** in the Toolkit module settings. The build writes `browse-columns.column` (7, 10, 11, 13 or 15) to the drive's `RX3_RUNTIME/settings.cfg`. The deck reads it as data and keeps BPM for any value that is not one of these five. No settings code is executed. On the deck, UTILITY > RX3 TOOLKIT > THIRD COLUMN changes it too; the new column shows once the drive is plugged in again (the line reads AFTER REPLUG until then).

Rating shows the deck's own five stars, filled and empty, as the native column does when the list is sorted by rating; an unrated track shows five empty stars. On firmware 1.19 the player formats the rating record itself, so the column copies that text like any other field. The same metadata request reads the stars and BPM. Scrolling reuses the visible rows while the track identity, source and sort order stay the same.

## USB settings

The inspected Rekordbox 7.2.16 export has `MYSETTING.DAT`, `MYSETTING2.DAT`, and
`DEVSETTING.DAT`. No third-column selection was identified. Rekordbox's existing
Column preference is distinct from player My Settings and is preserved.

- [Official Rekordbox 5.5 manual â€” device Column preference](https://cdn.rekordbox.com/files/20200214194946/rekordbox5.5.0_manual_EN.pdf)
- [rekordcrate settings structures](https://github.com/Holzhaus/rekordcrate/blob/main/src/setting.rs)

The third column is therefore selected in this module, not inferred from unused
USB bytes. Supporting a future export format requires identifying its actual
field; missing or unrecognised configuration defaults to BPM.

## Framework boundary

`core/services/rx3_browse.c` owns the native row hook, database record ownership,
UTF-16 transport, drawing and native sort dispatch. This module only chooses a
field and caption.
Key Match registers its own classification and image callbacks through the same
public service, so both modules can run without competing hooks.

Metadata queries run on the native database worker after its row stream has
finished. Bounded copies travel inside each queued row; no database work or
track-name matching occurs in the renderer. Native strings and records are freed
with their original allocators. No exported USB file is rewritten. Header touches enqueue a private native UI
message; the Browse worker issues the normal database request. A guarded database
dispatch hook preserves the direction across the native signed-byte conversion,
scoped to the current native task. The existing comparator performs the actual
sort, including cached requests; the renderer never reorders a visible page.

Overlapping row updates reuse raw metadata and track keys for up to thirty seconds
in a fixed 32-entry cache (about 34 KiB). Identity includes the database context,
connection, source index, navigation depth, sort and requested fields, plus the
native track row. Track-key changes and provider removal invalidate it through
an atomic generation. Expiry is absolute: repeated hits never keep a value alive
indefinitely. Read failures are retried; colours and MASTER compatibility are
not cached. This reduces redundant database work.

Firmware entry points are guarded against the examined rbp 1.19 image:
SHA-256 `60bcbd8876116bf09f0d8f747f95d7c7d3081ebd39d6fe14d56005a22f7f3b09`.
