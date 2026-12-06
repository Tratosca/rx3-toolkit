#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Read-only measurement: what the stock player costs in CPU, screen refresh
# and timers. Loads nothing into rbp, patches nothing, never asks for a restart.
# Raw counters go to the drive; the computer does the arithmetic.
module_begin cpu-snapshot cpu_snapshot

cpu_snapshot_start()
{
    _cs_out="$OUT/cpu-snapshot.txt"
    _cs_script=/tmp/rx3-cpu-snapshot.sh
    mkdir -p "$OUT" 2>/dev/null || return 0
    [ -f "$_cs_out" ] && mv -f "$_cs_out" "$OUT/cpu-snapshot-previous.txt" 2>/dev/null
    # The image is unmounted once autoexec returns: run a copy from RAM.
    cp /mnt/iso/modules/cpu-snapshot/measure.sh "$_cs_script" || return 0
    echo "started rbp pid=$NEW" > "$_cs_out"
    # The autoexec runs from a udev rule: leave its session, like a daemon.
    if busybox setsid true 2>/dev/null; then
        busybox setsid sh "$_cs_script" "$_cs_out" "$NEW" < /dev/null > /dev/null 2>&1 &
    else
        sh "$_cs_script" "$_cs_out" "$NEW" < /dev/null > /dev/null 2>&1 &
    fi
}

register_after_launch_hook cpu_snapshot_start
