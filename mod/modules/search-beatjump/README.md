<!-- SPDX-License-Identifier: MPL-2.0 -->
# SEARCH One-bar Beat Jump

Enable **SEARCH One-bar Beat Jump** in Modules to use the physical SEARCH buttons on either deck. Press left to jump back four beats or right to jump forward four beats. Holding the button does not repeat the jump or scrub the track. Turn this option off to restore normal SEARCH behavior. TRACK SEARCH, Beat Jump pads and Quantize keep their own settings.

The module checks both SEARCH handlers before installing either. It leaves them in their original mode until both hooks are ready. Each press asks the player whether the jump is available. If it is unavailable, the press is consumed without moving the track.
