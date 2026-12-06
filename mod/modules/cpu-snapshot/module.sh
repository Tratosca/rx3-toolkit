#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Read-only measurement: what the stock player costs in CPU, screen refresh
# and timers. Loads nothing into rbp, patches nothing, never asks for a restart.
# Raw counters go to the drive; the computer does the arithmetic.
#
# Per window, four processes read everything at once (cat and grep over the
# glob): BusyBox's read builtin takes one byte per system call, and parsing
# each thread's status with it cost more than the measurement is worth.
module_begin cpu-snapshot cpu_snapshot

CPU_SNAPSHOT_DELAY=30      # seconds before the first window
CPU_SNAPSHOT_WINDOWS=30    # of 10 s each: five minutes

cpu_snapshot_window()
{
    read -r _cs_up _cs_idle < /proc/uptime
    echo "=== window $1 uptime $_cs_up"
    echo "--- task stat"
    cat "/proc/$2/task"/*/stat
    echo "--- task switches"
    grep -H ctxt_switches "/proc/$2/task"/*/status
    echo "--- stat"
    cat /proc/stat
    echo "--- interrupts"
    cat /proc/interrupts
}

cpu_snapshot_run()
{
    _cs_out=$1; _cs_pid=$2
    sleep "$CPU_SNAPSHOT_DELAY"
    {
        echo "=== setup"
        uname -a
        for _cs_f in /sys/class/graphics/fb*/name /sys/class/graphics/fb*/mode \
                     /sys/class/graphics/fb*/modes /sys/class/graphics/fb*/virtual_size \
                     /sys/class/graphics/fb*/bits_per_pixel /proc/cmdline /proc/cpuinfo; do
            [ -r "$_cs_f" ] && { echo "--- $_cs_f"; cat "$_cs_f"; }
        done
        echo "--- timer_list"
        grep -E 'hres_active|resolution|event_handler|Clock Event Device' /proc/timer_list 2>/dev/null | head -24
        [ -r /proc/config.gz ] && zcat /proc/config.gz | grep -E '^CONFIG_(HZ|HIGH_RES_TIMERS|NO_HZ|PREEMPT)'
    } >> "$_cs_out" 2>&1
    _cs_n=0
    while [ "$_cs_n" -le "$CPU_SNAPSHOT_WINDOWS" ] && [ -d "/proc/$_cs_pid" ]; do
        cpu_snapshot_window "$_cs_n" "$_cs_pid" >> "$_cs_out" 2>&1
        _cs_n=$((_cs_n + 1))
        sleep 10
    done
    echo "=== done after $_cs_n windows" >> "$_cs_out"
    sync
}

cpu_snapshot_start()
{
    _cs_out="$OUT/cpu-snapshot.txt"
    mkdir -p "$OUT" 2>/dev/null || return 0
    [ -f "$_cs_out" ] && mv -f "$_cs_out" "$OUT/cpu-snapshot-previous.txt" 2>/dev/null
    echo "started rbp pid=$NEW; first window in ${CPU_SNAPSHOT_DELAY} s" > "$_cs_out"
    # Detached like the session watcher: the orchestrator finishes now and the
    # measurement carries on.
    cpu_snapshot_run "$_cs_out" "$NEW" < /dev/null > /dev/null 2>&1 &
}

register_after_launch_hook cpu_snapshot_start
