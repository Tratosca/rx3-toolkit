<!-- SPDX-License-Identifier: MPL-2.0 -->
# Key Sync

Optional automatic transposition in Harmonic mixing. Requires Key Shift for pitch changes and Key Match for compatibility rules. Key Shift and Key Match each remain usable alone.

The module declares two options, the maximum adjustment (1-12 semitones) and the mode, and has no code of its own. The Key Shift panel exposes its sync action only when Key Sync is loaded and neither Key Sync nor Key Match is disabled. Deselecting Key Sync leaves manual transposition available.

The existing native solver, MASTER reference and accepted key set are unchanged.
