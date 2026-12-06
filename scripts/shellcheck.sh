#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Shellcheck ratchet on the shell the deck runs as root (everything under mod/).
# A finding listed in scripts/shellcheck-baseline.txt passes; any other fails.
# Fix a listed finding and remove its line. The list also holds what only CI's
# older shellcheck reports, so it is edited by hand, never regenerated.
set -eu
cd "$(dirname "$0")/.."
baseline=scripts/shellcheck-baseline.txt
command -v shellcheck >/dev/null || { echo 'shellcheck is not installed' >&2; exit 2; }

# -s sh, not busybox: CI's apt shellcheck (0.9) predates the busybox dialect.
# Keys drop line and column so an edit above a known finding keeps it known.
raw=$(find mod -name '*.sh' -print | LC_ALL=C sort | xargs shellcheck --shell=sh --format=gcc || true)
new=$(printf '%s\n' "$raw" | sed -E 's/^([^:]+):[0-9]+:[0-9]+: /\1: /' | grep -v '^$' |
    LC_ALL=C sort | LC_ALL=C comm -23 - "$baseline")
[ -z "$new" ] && exit 0
# A new key may share its text with a listed one: show every line carrying it.
printf '%s\n' "$raw" | NEW="$new" awk '
    BEGIN { n = split(ENVIRON["NEW"], k, "\n"); for (i = 1; i <= n; i++) want[k[i]] = 1 }
    { key = $0; sub(/:[0-9]+:[0-9]+: /, ": ", key); if (key in want) print }' >&2
echo 'shellcheck: new findings under mod/ (https://www.shellcheck.net/wiki/SCxxxx). Fix them; a false positive takes a "# shellcheck disable=SCxxxx" with its reason on the line above.' >&2
exit 1
