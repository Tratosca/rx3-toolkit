#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Stem controls. The code lives in the performance core's shared object; this
# module points it at the stem directory and reports what it found.

module_begin stems stems

STEMS_DIR="$USB/RX3_STEMS"
# A drive does not come back under the same device node: pulled out as sda and
# pushed back in as sdb, it mounts somewhere else, and the absolute path handed
# to rbp on the first insertion goes stale. rbp reads this once at load time, so
# a moved path used to mean stopping and relaunching the player - which freezes
# the screen and empties the media list, the very thing that made the drive get
# pulled again. One fixed path, re-pointed on each insertion, makes the loop go
# away: the running player keeps resolving it, and nothing has to restart.
STEMS_LINK=/tmp/rx3-stems
STEMS_READY=0

stems_prepare()
{

    [ -r "$CORE_OBJECT" ] || {
        say "Stems disabled: the performance core is not selected"
        return 1
    }
    module_disabled_by_switch stems && return 0
    # STEM PADS in Utility: bottom keeps the roles on pads 5 to 7, echo moves
    # them to pads 1 to 3 and echoes them out from pads 5 to 7.
    stems_pads=$(module_setting stems.pads bottom)
    case "$stems_pads" in
        bottom|echo) ;; *) stems_pads=bottom ;;
    esac
    module_export RX3_STEMS_PADS "$stems_pads" "Stem pads"
    stage_panel_asset stems RIGHT_SELECTED stems-tab-selected || return 1
    stage_panel_asset stems RIGHT_NONE stems-tab-none || return 1
    stage_panel_asset stems 09 single-stems-none || return 1
    stage_panel_asset stems 10 single-stems-selected || return 1

    count=0
    for candidate in "$STEMS_DIR"/*.rx3stem; do
        [ -f "$candidate" ] || continue
        count=$((count+1))
    done

    published=$STEMS_DIR
    if [ -L "$STEMS_LINK" ] &&
       [ "$(readlink "$STEMS_LINK")" = "$STEMS_DIR" ]; then
        published=$STEMS_LINK
    elif [ ! -e "$STEMS_LINK" ] || [ -L "$STEMS_LINK" ]; then
        rm -f "$STEMS_LINK"
        ln -s "$STEMS_DIR" "$STEMS_LINK" 2>/dev/null && published=$STEMS_LINK
    fi
    [ "$published" = "$STEMS_LINK" ] || \
        say "Stems: $STEMS_LINK cannot be published, falling back to the mount path"

    STEMS_READY=1
    # Only a change of the published directory needs a restart; the core decides
    # for itself whether the binary changed.
    module_export RX3_STEMS_DIR "$published" Stems
    say "Stems prepared: $count stem(s) at $STEMS_DIR, asynchronous basename lookup"
}

stems_after_launch()
{
    [ "$STEMS_READY" = "1" ] || return 0
    if [ "$stems_pads" = echo ]; then
        say "SLIP LOOP: pads 1=instrumental, 2=vocal, 3=drums when prepared; pads 5 to 7 echo them out"
    else
        say "SLIP LOOP: pads 5=instrumental, 6=vocal, 7=drums when prepared"
    fi
    say "STEMS tab: INST and VOCAL, plus DRUMS when prepared; legacy bass follows INST"
    say "available pads blink while loading; the three-role port needs hardware validation"
    say "without a matching stem, audio and pads remain stock"
}

register_prepare_hook stems_prepare
register_after_launch_hook stems_after_launch
