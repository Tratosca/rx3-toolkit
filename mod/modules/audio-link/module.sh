#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
module_begin audio-link audio_link

audio_link_prepare()
{
    audio_dir=
    echo "Preparing master TCP" > "$OUT/audio-link.log" || :
    # The RX3's /tmp is 512 KiB shared with settings and session logs.
    # An optional monitor must never prevent an otherwise valid player launch.
    if awk '$2=="/dev/shm" && $3=="tmpfs" && $4 !~ /noexec/ {ok=1} END{exit !ok}' /proc/mounts &&
        audio_dir=$(mktemp -d /dev/shm/rx3audio.XXXXXX) &&
        cp /mnt/iso/modules/audio-link/sender "$audio_dir/sender" &&
        cp /mnt/iso/modules/audio-link/pair "$audio_dir/pair" &&
        chmod 700 "$audio_dir/sender" && chmod 600 "$audio_dir/pair"; then
        module_export RX3_AUDIO_DIR "$audio_dir" "Master TCP" || :
    else
        if [ -n "$audio_dir" ]; then
            rm -f "$audio_dir/sender" "$audio_dir/pair"
            rmdir "$audio_dir" 2>/dev/null || :
        fi
        audio_dir=
        module_inactive audio-link
        say "Master TCP skipped: cannot stage in RAM"
        echo "Cannot stage sender in RAM" >> "$OUT/audio-link.log" || :
    fi
    return 0
}

audio_link_launch()
{
    [ -n "$audio_dir" ] || return 0
    (
        trap '' HUP
        cd / || exit 1
        umask 077
        # Record state changes only. Never hold an open USB handle during
        # playback or write PCM to the drive.
        "$audio_dir/sender" "$audio_dir" "$NEW" 2>&1 | (
            events=0
            while IFS= read -r event; do
                if [ "$events" -lt 64 ] && [ -f "$OUT/audio-link.log" ]; then
                    printf '%s\n' "$event" >> "$OUT/audio-link.log" || :
                    events=$((events+1))
                fi
            done
        )
        rm -f "$audio_dir/active" "$audio_dir/sender" "$audio_dir/pair" "$audio_dir/ring"
        rmdir "$audio_dir" 2>/dev/null || :
    ) </dev/null >/dev/null 2>&1 &
    say "Master TCP: started USB monitor for player $NEW"
    return 0
}

register_prepare_hook audio_link_prepare
register_post_launch_hook audio_link_launch
