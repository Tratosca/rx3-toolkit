#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# measure.sh OUT PID: raw counters for the computer to read, one window every
# 10 s. Four processes per window read everything at once (cat and grep over
# the glob): BusyBox's read builtin takes one byte per system call.
OUT=$1
PID=$2
WINDOWS=30   # after window 0: five minutes

window()
{
    read -r up _ < /proc/uptime
    echo "=== window $1 uptime $up"
    echo "--- task stat"
    cat "/proc/$PID/task"/*/stat
    echo "--- task switches"
    grep -H ctxt_switches "/proc/$PID/task"/*/status
    echo "--- stat"
    cat /proc/stat
    echo "--- interrupts"
    cat /proc/interrupts
}

{
    echo "=== setup"
    uname -a
    for f in /sys/class/graphics/fb*/name /sys/class/graphics/fb*/mode \
             /sys/class/graphics/fb*/modes /sys/class/graphics/fb*/virtual_size \
             /sys/class/graphics/fb*/bits_per_pixel /proc/cmdline /proc/cpuinfo; do
        [ -r "$f" ] && { echo "--- $f"; cat "$f"; }
    done
    echo "--- timer_list"
    grep -E 'hres_active|resolution|event_handler|Clock Event Device' /proc/timer_list 2>/dev/null | head -24
    [ -r /proc/config.gz ] && zcat /proc/config.gz | grep -E '^CONFIG_(HZ|HIGH_RES_TIMERS|NO_HZ|PREEMPT)'
} >> "$OUT" 2>&1
sync

n=0
while [ "$n" -le "$WINDOWS" ] && [ -d "/proc/$PID" ]; do
    window "$n" >> "$OUT" 2>&1
    sync
    n=$((n + 1))
    [ "$n" -le "$WINDOWS" ] && sleep 10
done
echo "=== done after $n windows" >> "$OUT"
sync
