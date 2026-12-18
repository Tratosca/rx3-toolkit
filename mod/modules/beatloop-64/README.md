<!-- SPDX-License-Identifier: MPL-2.0 -->
# 🔁 64-beat Beat Loop

Pad **8** on the BEAT LOOP page starts a **64-beat** loop. Sixteen bars in one press, for long blends and build-ups.

The other pads move one place left, so the page reads **1/2, 1, 2, 4, 8, 16, 32, 64**: shortest on the left, longest on the right. The 1/4 loop leaves this page. SLIP LOOP still has it. The second BEAT LOOP page (3/4 to 9) and SLIP LOOP are unchanged.

The pad lights follow the new lengths.

Off by default.

## The 64 label

The player has no `64` pad label of its own. At startup the module puts one together on the deck from the player's own `16`, `4` and `32` labels: the 6 of 16 and the 4 of 4, set where 32 sets its digits. It uses the two images of the `1/4` label, which this page no longer shows. No artwork ships with the toolkit.

## Known limits

- The label needs the performance core, which any core feature such as Key Shift or Stems brings in. Without it, pad 8 still starts 64 beats but reads `32`.
- With the light theme, pad 8's label stays dark.
- With SLIP on, the player refuses a loop longer than about eight seconds, as it does for every pad. 64 beats is longer than that at any usual tempo, so pad 8 does nothing while SLIP is on.
