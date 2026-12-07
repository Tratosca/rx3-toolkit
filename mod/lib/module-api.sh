#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Registration API sourced by autoexec.sh. It mutates only the orchestrator's
# in-memory tables; device changes belong to registered lifecycle callbacks.

# Where the packaged performance core sits once the ISO is mounted. Feature
# modules refuse to prepare without it, and name it through this one constant
# rather than repeating the path.
CORE_OBJECT=/mnt/iso/modules/core/librx3_core.so

# Core and startup artwork are staged on the same RAM filesystem as their
# destinations. No live resource is replaced during prepare or media deferral.
RUNTIME_STAGE_DIR=${RUNTIME_STAGE_DIR:-/root/pdj/.rx3-stage.$$}
RUNTIME_STAGE_COUNT=0
RUNTIME_STAGE_OWNED=0

ensure_runtime_stage()
{
    [ "$RUNTIME_STAGE_OWNED" = 1 ] && return 0
    mkdir "$RUNTIME_STAGE_DIR" 2>/dev/null || return 1
    RUNTIME_STAGE_OWNED=1
}

stage_runtime_file()
{
    _rx3_source=$1
    _rx3_target=$2
    [ -r "$_rx3_source" ] || return 1
    [ -f "$_rx3_target" ] && [ ! -L "$_rx3_target" ] &&
        cmp -s "$_rx3_source" "$_rx3_target" 2>/dev/null && return 0
    ensure_runtime_stage || return 1
    _rx3_next=$((RUNTIME_STAGE_COUNT + 1))
    cp "$_rx3_source" "$RUNTIME_STAGE_DIR/new$_rx3_next" 2>/dev/null || return 1
    chmod 644 "$RUNTIME_STAGE_DIR/new$_rx3_next" || return 1
    printf '%s\n' "$_rx3_target" > "$RUNTIME_STAGE_DIR/target$_rx3_next" || return 1
    RUNTIME_STAGE_COUNT=$_rx3_next
}

# Tab artwork belongs to its module. A row names its files and the core gives
# them image IDs: a 180x50 strip, or a 90x50 half of the two-row strip, which
# the core puts together from both rows' halves. The core reads only paths
# published here for this launch, under RX3_TAB_DARK_<NAME> and
# RX3_TAB_LIGHT_<NAME>, NAME in upper case with "_" for "-".
stage_panel_asset()
{
    _rx3_panel_module=$1
    _rx3_panel_name=$2
    _rx3_panel_key=$(printf %s "$_rx3_panel_name" | tr 'a-z-' 'A-Z_')
    _rx3_panel_source=/mnt/iso/modules/$_rx3_panel_module/$_rx3_panel_name.rgb565
    _rx3_panel_target=/root/pdj/rx3-$_rx3_panel_name.rgb565
    _rx3_panel_before=$RUNTIME_STAGE_COUNT
    stage_runtime_file "$_rx3_panel_source" "$_rx3_panel_target" || return 1
    if [ -r "/mnt/iso/modules/$_rx3_panel_module/$_rx3_panel_name-light.rgb565" ]; then
        stage_runtime_file "/mnt/iso/modules/$_rx3_panel_module/$_rx3_panel_name-light.rgb565" "/root/pdj/rx3-$_rx3_panel_name-light.rgb565" || return 1
        module_export "RX3_TAB_LIGHT_$_rx3_panel_key" "/root/pdj/rx3-$_rx3_panel_name-light.rgb565" "Panel artwork" || :
    else
        module_export "RX3_TAB_LIGHT_$_rx3_panel_key" "" "Panel artwork" || :
    fi
    module_export "RX3_TAB_DARK_$_rx3_panel_key" "$_rx3_panel_target" "Panel artwork" || :
    [ "$RUNTIME_STAGE_COUNT" = "$_rx3_panel_before" ] || request_rbp_restart
    return 0
}

stage_runtime_removal()
{
    _rx3_target=$1
    [ -e "$_rx3_target" ] || [ -L "$_rx3_target" ] || return 0
    ensure_runtime_stage || return 1
    _rx3_next=$((RUNTIME_STAGE_COUNT + 1))
    printf '%s\n' "$_rx3_target" > "$RUNTIME_STAGE_DIR/target$_rx3_next" || return 1
    RUNTIME_STAGE_COUNT=$_rx3_next
}

stage_runtime_symlink()
{
    _rx3_link_target=$1
    _rx3_link_path=$2
    [ -L "$_rx3_link_path" ] &&
        [ "$(readlink "$_rx3_link_path")" = "$_rx3_link_target" ] && return 0
    ensure_runtime_stage || return 1
    _rx3_next=$((RUNTIME_STAGE_COUNT + 1))
    ln -s "$_rx3_link_target" "$RUNTIME_STAGE_DIR/new$_rx3_next" || return 1
    printf '%s\n' "$_rx3_link_path" > "$RUNTIME_STAGE_DIR/target$_rx3_next" || return 1
    RUNTIME_STAGE_COUNT=$_rx3_next
}

commit_runtime_stage()
{
    _rx3_index=1
    while [ "$_rx3_index" -le "$RUNTIME_STAGE_COUNT" ]; do
        _rx3_target=$(cat "$RUNTIME_STAGE_DIR/target$_rx3_index") || return 1
        [ ! -d "$_rx3_target" ] || [ -L "$_rx3_target" ] || return 1
        # Mark before the first rename so even a partial commit can be undone.
        : > "$RUNTIME_STAGE_DIR/started$_rx3_index" || return 1
        if [ -e "$_rx3_target" ] || [ -L "$_rx3_target" ]; then
            : > "$RUNTIME_STAGE_DIR/had$_rx3_index" || return 1
            mv -f "$_rx3_target" "$RUNTIME_STAGE_DIR/old$_rx3_index" || return 1
        fi
        if [ -e "$RUNTIME_STAGE_DIR/new$_rx3_index" ] ||
           [ -L "$RUNTIME_STAGE_DIR/new$_rx3_index" ]; then
            mv -f "$RUNTIME_STAGE_DIR/new$_rx3_index" "$_rx3_target" || return 1
        fi
        _rx3_index=$((_rx3_index + 1))
    done
}

restore_runtime_stage()
{
    _rx3_index=$RUNTIME_STAGE_COUNT
    _rx3_failed=0
    while [ "$_rx3_index" -gt 0 ]; do
        if [ -f "$RUNTIME_STAGE_DIR/started$_rx3_index" ]; then
            _rx3_target=$(cat "$RUNTIME_STAGE_DIR/target$_rx3_index") || return 1
            if [ -e "$RUNTIME_STAGE_DIR/old$_rx3_index" ] ||
               [ -L "$RUNTIME_STAGE_DIR/old$_rx3_index" ]; then
                if [ -d "$_rx3_target" ] && [ ! -L "$_rx3_target" ]; then
                    _rx3_failed=1
                elif rm -f "$_rx3_target"; then
                    mv -f "$RUNTIME_STAGE_DIR/old$_rx3_index" "$_rx3_target" || _rx3_failed=1
                else
                    _rx3_failed=1
                fi
            elif [ ! -f "$RUNTIME_STAGE_DIR/had$_rx3_index" ]; then
                rm -f "$_rx3_target" || _rx3_failed=1
            fi
        fi
        _rx3_index=$((_rx3_index - 1))
    done
    [ "$_rx3_failed" = 0 ]
}

discard_runtime_stage()
{
    [ "$RUNTIME_STAGE_OWNED" = 0 ] || rm -rf "$RUNTIME_STAGE_DIR"
    RUNTIME_STAGE_OWNED=0
    RUNTIME_STAGE_COUNT=0
}

module_begin()
{
    _rx3_module_id=$1
    _rx3_module_namespace=$2
    case "$_rx3_module_id" in
        ""|*[!a-z0-9-]*)
            say "FAILED: invalid module id [$_rx3_module_id]"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    case "$_rx3_module_namespace" in
        ""|*[!a-z0-9_]*)
            say "FAILED: invalid namespace [$_rx3_module_namespace] for $_rx3_module_id"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    case " $LOADED_MODULES " in
        *" $_rx3_module_id "*)
            say "FAILED: duplicate runtime module $_rx3_module_id"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    LOADED_MODULES="$LOADED_MODULES $_rx3_module_id"
    CURRENT_MODULE=$_rx3_module_id
    CURRENT_NAMESPACE=$_rx3_module_namespace
}

register_lifecycle_hook()
{
    _rx3_phase=$1
    _rx3_hook=$2
    [ -n "$CURRENT_MODULE" ] || {
        say "FAILED: lifecycle hook registered outside a module"
        MODULE_LOAD_FAILED=1
        return 1
    }
    case "$_rx3_hook" in
        "${CURRENT_NAMESPACE}_"*) ;;
        *)
            say "FAILED: $CURRENT_MODULE hook [$_rx3_hook] escapes namespace $CURRENT_NAMESPACE"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    # Each entry is module:hook, so run_hooks can skip a module switched off.
    _rx3_hook="$CURRENT_MODULE:$_rx3_hook"
    case "$_rx3_phase" in
        prepare) PREPARE_HOOKS="$PREPARE_HOOKS $_rx3_hook" ;;
        after)   AFTER_LAUNCH_HOOKS="$AFTER_LAUNCH_HOOKS $_rx3_hook" ;;
        post)    POST_LAUNCH_HOOKS="$POST_LAUNCH_HOOKS $_rx3_hook" ;;
        report)  REPORT_HOOKS="$REPORT_HOOKS $_rx3_hook" ;;
        *)
            say "FAILED: unknown lifecycle phase [$_rx3_phase] for $CURRENT_MODULE"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
}

register_patch()
{
    [ -n "$CURRENT_MODULE" ] || {
        say "FAILED: binary patch registered outside a module"
        MODULE_LOAD_FAILED=1
        return 1
    }
    case "$1" in
        ""|*[!0-9]*)
            say "FAILED: $CURRENT_MODULE registered invalid patch offset [$1]"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    case " $PATCH_OFFSETS " in
        *" $1 "*)
            say "FAILED: modules share guarded patch offset $1"
            MODULE_LOAD_FAILED=1
            return 1
            ;;
    esac
    PATCH_OFFSETS="$PATCH_OFFSETS $1"
    PATCH_TABLE="${PATCH_TABLE}
$1 $2 $3 $CURRENT_MODULE:$4"
}

# Restarting rbp costs a frozen screen and a fresh media rescan, so a session
# that asks for one has to say which hook asked and why.
request_rbp_restart()
{
    NEED_RBP_RESTART=1
    _rx3_requester=${RUNNING_HOOK:-runtime}
    case " $RESTART_REQUESTED_BY " in
        *" $_rx3_requester "*) ;;
        *) RESTART_REQUESTED_BY="$RESTART_REQUESTED_BY $_rx3_requester" ;;
    esac
}

# A shared object this runtime injects. Rolling back to a stock binary has to
# take these out of LD_PRELOAD: stock bytes under our hook is neither state.
register_runtime_preload()
{
    [ -n "$CURRENT_MODULE" ] || {
        say "FAILED: preload entry registered outside a module"
        MODULE_LOAD_FAILED=1
        return 1
    }
    case " $RUNTIME_PRELOAD_ENTRIES " in
        *" $1 "*) ;;
        *) RUNTIME_PRELOAD_ENTRIES="$RUNTIME_PRELOAD_ENTRIES $1" ;;
    esac
}

# Keep a preload at its first position, collapse its duplicates, or append it.
# Separately packaged modules must not reorder each other's interposers.
ensure_preload_entry()
{
    _rx3_target=$1
    [ -n "$_rx3_target" ] || return 1
    _rx3_pending=$RBP_PRELOAD
    _rx3_cleaned=""
    _rx3_seen=0
    while [ -n "$_rx3_pending" ]; do
        case "$_rx3_pending" in
            *:*) _rx3_entry=${_rx3_pending%%:*}; _rx3_pending=${_rx3_pending#*:} ;;
            *)   _rx3_entry=$_rx3_pending; _rx3_pending="" ;;
        esac
        [ -n "$_rx3_entry" ] || continue
        if [ "$_rx3_entry" = "$_rx3_target" ]; then
            [ "$_rx3_seen" = 0 ] || continue
            _rx3_seen=1
        fi
        if [ -n "$_rx3_cleaned" ]; then
            _rx3_cleaned="$_rx3_cleaned:$_rx3_entry"
        else
            _rx3_cleaned=$_rx3_entry
        fi
    done
    if [ "$_rx3_seen" = 0 ]; then
        if [ -n "$_rx3_cleaned" ]; then
            _rx3_cleaned="$_rx3_cleaned:$_rx3_target"
        else
            _rx3_cleaned=$_rx3_target
        fi
    fi
    RBP_PRELOAD=$_rx3_cleaned
}

preload_without_runtime()
{
    _rx3_pending=$1
    _rx3_cleaned=""
    while [ -n "$_rx3_pending" ]; do
        case "$_rx3_pending" in
            *:*) _rx3_entry=${_rx3_pending%%:*}; _rx3_pending=${_rx3_pending#*:} ;;
            *)   _rx3_entry=$_rx3_pending; _rx3_pending="" ;;
        esac
        [ -n "$_rx3_entry" ] || continue
        case " $RUNTIME_PRELOAD_ENTRIES " in
            *" $_rx3_entry "*) continue ;;
        esac
        if [ -n "$_rx3_cleaned" ]; then
            _rx3_cleaned="$_rx3_cleaned:$_rx3_entry"
        else
            _rx3_cleaned=$_rx3_entry
        fi
    done
    printf '%s' "$_rx3_cleaned"
}

# Write every guarded word into `directory`, one file per word, numbered by its
# position in PATCH_TABLE, plus an `order` index sorted by offset.
extract_guarded_words()
{
    _rx3_directory=$1
    _rx3_index=0
    printf '%s\n' "$PATCH_TABLE" | while read -r _rx3_offset _rx3_stock _rx3_patched _rx3_label; do
        [ -n "$_rx3_offset" ] || continue
        _rx3_index=$((_rx3_index + 1))
        printf "$_rx3_stock" > "$_rx3_directory/stock$_rx3_index"
        printf "$_rx3_patched" > "$_rx3_directory/patched$_rx3_index"
    done
    printf '%s\n' "$PATCH_TABLE" | awk '/^[0-9]/ {print $1, ++n}' | sort -n \
        > "$_rx3_directory/order"
}

# SHA-1 of `binary` with every guarded word put back to its stock value.
#
# The identity check hashes the whole file, so a session this runtime already
# patched no longer matches the state it started from and reinserting the drive
# stops. Normalising first asks the question the check means to ask - is this
# the binary I know? - without being fooled by our own writes. A guarded word
# holding neither value survives normalisation, but the word-by-word audit that
# follows rejects it before anything is written.
#
# Words are 32-bit instructions at aligned offsets, which is what lets the
# untouched spans stream back out of dd. An unaligned registration would need a
# byte-at-a-time pass over a multi-megabyte binary, so it is refused rather than
# served slowly. /tmp is half a megabyte on this device, so the stream is piped
# rather than staged as a patched copy.

# Copy `from`..`to` of the binary to stdout, in whole pages wherever the span
# allows it. A page holds 1024 guarded-word slots, so reading the whole file at
# word granularity would cost three orders of magnitude more read calls than the
# deck needs to spend here.
_rx3_emit_span()
{
    _rx3_from=$1
    _rx3_to=$2
    while [ "$_rx3_from" -lt "$_rx3_to" ]; do
        if [ $((_rx3_from % 4096)) -eq 0 ] && [ $((_rx3_to - _rx3_from)) -ge 4096 ]; then
            _rx3_count=$(((_rx3_to - _rx3_from) / 4096))
            dd if="$_rx3_binary" bs=4096 skip=$((_rx3_from / 4096)) \
                count="$_rx3_count" 2>/dev/null
            _rx3_from=$((_rx3_from + _rx3_count * 4096))
        else
            _rx3_limit=$(((_rx3_from / 4096 + 1) * 4096))
            [ "$_rx3_limit" -gt "$_rx3_to" ] && _rx3_limit=$_rx3_to
            _rx3_count=$(((_rx3_limit - _rx3_from) / 4))
            dd if="$_rx3_binary" bs=4 skip=$((_rx3_from / 4)) \
                count="$_rx3_count" 2>/dev/null
            _rx3_from=$_rx3_limit
        fi
    done
}

normalized_rbp_sha1()
{
    _rx3_binary=$1
    _rx3_directory=$2
    awk '$1 % 4 != 0 { unaligned = 1 } END { exit !unaligned }' \
        "$_rx3_directory/order" && return 1
    _rx3_size=$(wc -c < "$_rx3_binary" 2>/dev/null)
    [ -n "$_rx3_size" ] || return 1
    {
        _rx3_previous=0
        while read -r _rx3_offset _rx3_index; do
            _rx3_emit_span "$_rx3_previous" "$_rx3_offset"
            cat "$_rx3_directory/stock$_rx3_index"
            _rx3_previous=$((_rx3_offset + 4))
        done < "$_rx3_directory/order"
        _rx3_emit_span "$_rx3_previous" $((_rx3_size - _rx3_size % 4))
        [ $((_rx3_size % 4)) -gt 0 ] && dd if="$_rx3_binary" bs=1 \
            skip=$((_rx3_size - _rx3_size % 4)) 2>/dev/null
    } | sha1sum | awk '{print $1}'
}

# Read one variable out of the running rbp environment. A module uses this to
# distinguish an active runtime from one that still has to be installed.
rbp_environment_value()
{
    [ -n "$PID" ] || return 1
    tr '\0' '\n' < "$PROC_ROOT/$PID/environ" 2>/dev/null | sed -n "s/^$1=//p" | head -1
}

# A process named rbp may still be running an old or unrelated executable.
# Guarded writes target the file at RBP, so its live executable mapping must
# refer to that exact file before a transition is planned.
rbp_executable_matches()
{
    _rx3_exe="$PROC_ROOT/$PID/exe"
    [ "$(readlink "$_rx3_exe" 2>/dev/null)" = "$RBP" ] || return 1
    _rx3_live_inode=$(ls -iL "$_rx3_exe" 2>/dev/null | awk '{print $1}')
    _rx3_file_inode=$(ls -i "$RBP" 2>/dev/null | awk '{print $1}')
    [ -n "$_rx3_live_inode" ] && [ "$_rx3_live_inode" = "$_rx3_file_inode" ]
}

# Export one setting for the core, and ask for a restart when the running player
# does not already carry it.
#
# rbp reads its environment once, at load. A module that only exports leaves a
# player started without the variable running exactly as before, which is
# indistinguishable from a module that did nothing: the file changed, the deck
# did not. Every module that configures the core needs this comparison, so it
# lives here instead of being written out five times.
#
# Returns 0 when a restart was asked for, 1 when the running player is already
# carrying the value. Modules that have a second reason to restart, such as
# artwork that changed on the drive, test the result.
module_export()
{
    _rx3_setting=$1
    _rx3_wanted=$2
    _rx3_owner=$3
    export "$_rx3_setting=$_rx3_wanted"
    _rx3_running=$(rbp_environment_value "$_rx3_setting")
    [ "$_rx3_running" = "$_rx3_wanted" ] && return 1
    say "$_rx3_owner needs a restart: running rbp carries $_rx3_setting=[${_rx3_running:-none}]"
    request_rbp_restart
    return 0
}

# The DJ's settings live on the drive, not in the image, so one drive keeps its
# setup from deck to deck. RX3_RUNTIME/settings.cfg is plain data, never
# sourced: a "version = 1" line, then "<module>.<key> = <value>" lines, "#"
# comments, the last line of a key wins. Without that version line, or over
# 64 KB, it is not a settings file and every key reads as its default.
# Prints the value of $1, or $2. The module still validates what it gets.
module_setting()
{
    _rx3_settings="$USB/RX3_RUNTIME/settings.cfg"
    if [ ! -r "$_rx3_settings" ] ||
       [ "$(wc -c < "$_rx3_settings" 2>/dev/null || echo 65537)" -gt 65536 ]; then
        printf '%s' "$2"
        return 0
    fi
    awk -v want="$1" -v fallback="$2" '
        { sub(/\r$/, "") }
        /^[ \t]*(#|$)/ { next }
        {
            at = index($0, "=")
            if (!at) next
            key = substr($0, 1, at - 1); value = substr($0, at + 1)
            gsub(/^[ \t]+|[ \t]+$/, "", key); gsub(/^[ \t]+|[ \t]+$/, "", value)
            if (key == "version") version = value
            else if (key == want) { found = 1; wanted = value }
        }
        END { printf "%s", (version == "1" && found) ? wanted : fallback }
    ' "$_rx3_settings"
}

# An absent module has no prepare hook to retract its old environment setting.
# Record the ordered image selection and runtime switches as one startup value
# so removing or disabling a module asks for a safe restart of the old player.
reconcile_module_set()
{
    case " $LOADED_MODULES " in
        *" core "*) ;;
        *) return 0 ;;
    esac
    _rx3_selection="${LOADED_MODULES# }|${DISABLED_MODULES# }"
    RUNNING_HOOK=module-set
    module_export RX3_RUNTIME_MODULE_SET "$_rx3_selection" "Module set" || :
    _rx3_count=0
    for _rx3_loaded in $LOADED_MODULES; do
        case "$_rx3_loaded" in
            compatibility|core) ;;
            *)
                case " $DISABLED_MODULES " in
                    *" $_rx3_loaded "*) ;;
                    *) _rx3_count=$((_rx3_count + 1)) ;;
                esac
                ;;
        esac
    done
    module_export RX3_ACTIVE_MODULES "$_rx3_count" "Module summary" || :
    # Utility lists each loaded module as NAME|ON, rows joined by ";". The
    # build wrote the names; only the state is decided here. A row
    # the DJ can change adds |KEY|LIVE|VALUE|WORD=TEXT,...: a module that
    # runs in the core gets an ON/OFF row (next insertion), and an active
    # module's declared options follow it, indented.
    _rx3_rows=
    _rx3_utility="${RX3_ISO_ROOT:-/mnt/iso}/modules/utility"
    _rx3_index="${RX3_ISO_ROOT:-/mnt/iso}/modules/settings"
    [ -r "$_rx3_utility" ] && while IFS='|' read -r _rx3_id _rx3_label _rx3_switch; do
        case " $LOADED_MODULES " in *" $_rx3_id "*) ;; *) continue ;; esac
        case "$_rx3_label" in *[!A-Za-z0-9' ().+-']*) continue ;; esac
        case " $DISABLED_MODULES $INACTIVE_MODULES " in
            *" $_rx3_id "*) _rx3_state=OFF ;;
            *) _rx3_state=ON ;;
        esac
        case "$_rx3_switch: $INACTIVE_MODULES " in
            1:*" $_rx3_id "*|[!1]*|"") _rx3_rows="$_rx3_rows${_rx3_rows:+;}$_rx3_label|$_rx3_state" ;;
            *) _rx3_rows="$_rx3_rows${_rx3_rows:+;}$_rx3_label||$_rx3_id.enabled|0|$(
                   [ "$_rx3_state" = ON ] && echo on || echo off)|on=ON,off=OFF" ;;
        esac
        [ "$_rx3_state" = ON ] && [ -r "$_rx3_index" ] &&
            while IFS='|' read -r _rx3_owner _rx3_key _rx3_text _rx3_live _ _rx3_choices; do
                [ "$_rx3_owner" = "$_rx3_id" ] || continue
                case "$_rx3_key" in ""|*[!a-z0-9-]*) continue ;; esac
                case "$_rx3_live" in 0|1) ;; *) continue ;; esac
                case "$_rx3_text$_rx3_choices" in ""|*[!A-Za-z0-9' ().+=,-']*) continue ;; esac
                # The id and the key were checked: the name is RX3_ and upper case.
                eval "_rx3_value=\${$(setting_variable "$_rx3_id" "$_rx3_key")-}"
                case "$_rx3_value" in ""|*[!A-Za-z0-9.+-]*) continue ;; esac
                _rx3_rows="$_rx3_rows;  $_rx3_text||$_rx3_id.$_rx3_key|$_rx3_live|$_rx3_value|$_rx3_choices"
            done < "$_rx3_index"
    done < "$_rx3_utility"
    module_export RX3_UTILITY_ROWS "$_rx3_rows" "Utility rows" || :
    # The version is only shown to the operator: an image without a valid one
    # still loads, and the boot message leaves the number out.
    _rx3_version=$(cat "${RX3_ISO_ROOT:-/mnt/iso}/toolkit-version" 2>/dev/null) ||
        _rx3_version=
    case "$_rx3_version" in
        ""|*[!A-Za-z0-9.+-]*)
            say "toolkit version missing or invalid in this image; boot message without it"
            return 0
            ;;
    esac
    module_export RX3_TOOLKIT_VERSION "$_rx3_version" "Toolkit version" || :
}

# Where a module's kill switch lives. One shape for every module, so an operator
# who has learned one has learned them all.
module_switch_path() { printf '/tmp/rx3-%s.off' "$1"; }

# Whether the operator has turned this module off from the deck itself.
#
# Creating the file takes a shell on the player and no computer at all, and the
# switch is gone at the next power cycle. During a set that is the difference
# between a feature misbehaving for one track and a feature misbehaving until
# there is time to rebuild the drive.
#
# The path is built here from the module id, which module_begin has already
# constrained to lower case, digits and dashes, so no module can name a switch
# outside /tmp or diverge from the shape.
#
# activate_modules asks it for every module that runs in the core, before any
# prepare hook. It used to be each module's own prepare hook, and one of them
# answered with `return 1`: that stops the session and no guarded word is
# written, so a switch meant to take out one module took out every one of them.
# It shipped that way once and cost a session on hardware.
# A module that loaded but has nothing to do on this drive (Samples without a
# bank). Utility then lists it as OFF rather than ON.
module_inactive()
{
    case " $INACTIVE_MODULES " in
        *" $1 "*) ;;
        *) INACTIVE_MODULES="$INACTIVE_MODULES $1" ;;
    esac
}

# The DJ's own switch, set from Utility, lives on the drive as
# "<module>.enabled = off" and lasts until it is turned back on there.
module_disabled_by_switch()
{
    _rx3_switch=$(module_switch_path "$1")
    if [ -e "$_rx3_switch" ]; then
        _rx3_why="$_rx3_switch exists"
    elif [ "$(module_setting "$1.enabled" on)" = off ]; then
        _rx3_why="$1.enabled = off in settings.cfg"
    else
        return 1
    fi
    case " $DISABLED_MODULES " in
        *" $1 "*) ;;
        *) DISABLED_MODULES="$DISABLED_MODULES $1" ;;
    esac
    say "$1 disabled: $_rx3_why"
    return 0
}

# A module that runs in the core is switched here, the same way for every one,
# before any prepare hook: the DJ's switch, or a core left out of the image,
# turns it off, its hooks never run, and the core does not start it (the core
# reads the same list in RX3_RUNTIME_MODULE_SET). The build marks these
# modules with a 1 in the third field of modules/utility.
activate_modules()
{
    _rx3_utility="${RX3_ISO_ROOT:-/mnt/iso}/modules/utility"
    [ -r "$_rx3_utility" ] || return 0
    while IFS='|' read -r _rx3_id _ _rx3_core; do
        [ "$_rx3_core" = 1 ] || continue
        case " $LOADED_MODULES " in *" $_rx3_id "*) ;; *) continue ;; esac
        if [ ! -r "$CORE_OBJECT" ]; then
            DISABLED_MODULES="$DISABLED_MODULES $_rx3_id"
            say "$_rx3_id disabled: the performance core is not selected"
        else
            module_disabled_by_switch "$_rx3_id" || :
        fi
    done < "$_rx3_utility"
}

# Where the core finds a declared option: "key-sync.range" is
# RX3_SETTING_KEY_SYNC__RANGE. Ids and keys hold no "_", so no two options
# share a name.
setting_variable() { printf 'RX3_SETTING_%s__%s' "$1" "$2" | tr 'a-z-' 'A-Z_'; }

# Every option a running module declares in its manifest (the build's
# modules/settings: MODULE|KEY|LABEL|LIVE|DEFAULT|WORD=TEXT,...) is exported
# here, the same way for all of them: the drive's value when it is one of the
# declared choices, the declared default otherwise.
export_settings()
{
    _rx3_index="${RX3_ISO_ROOT:-/mnt/iso}/modules/settings"
    [ -r "$_rx3_index" ] || return 0
    RUNNING_HOOK=settings
    while IFS='|' read -r _rx3_owner _rx3_key _ _ _rx3_default _rx3_choices; do
        case " $LOADED_MODULES " in *" $_rx3_owner "*) ;; *) continue ;; esac
        case " $DISABLED_MODULES " in *" $_rx3_owner "*) continue ;; esac
        case "$_rx3_key" in ""|*[!a-z0-9-]*) continue ;; esac
        _rx3_value=$(module_setting "$_rx3_owner.$_rx3_key" "$_rx3_default")
        case "$_rx3_value" in ""|*[!A-Za-z0-9.+-]*) _rx3_value= ;; esac
        case ",$_rx3_choices" in
            *,"$_rx3_value"=*) ;;
            *)
                say "$_rx3_owner.$_rx3_key: [$_rx3_value] is not one of its choices; using $_rx3_default"
                _rx3_value=$_rx3_default
                ;;
        esac
        module_export "$(setting_variable "$_rx3_owner" "$_rx3_key")" "$_rx3_value" "$_rx3_owner" || :
    done < "$_rx3_index"
}

# One small loop per insertion, for as long as the drive stays in. It saves
# Utility changes: the core leaves "key = value" lines in RAM once the DJ stops
# changing things, and this merges them into settings.cfg like the desktop app
# does (other lines kept, one line per key); a file the deck would not read is
# never rewritten. It also relaunches the player when it dies, so a crash costs
# seconds of silence and empty decks instead of the rest of the set; a second
# death within RBP_CRASH_WINDOW seconds relaunches it without the mods' preload.
# While an insertion holds $LOCK the player may be stopped on purpose, so the
# loop leaves it alone. A newer insertion takes over by writing its own token.
SETTINGS_PENDING=/tmp/rx3-settings.pending
SESSION_WATCHER=/tmp/rx3-session-watcher
RBP_CRASH_WINDOW=600

settings_merge()
{
    [ -s "$1" ] || return 0
    _rx3_existed=0
    if [ -e "$2" ]; then
        [ "$(wc -c < "$2" 2>/dev/null || echo 65537)" -le 65536 ] || return 1
        _rx3_existed=1
    fi
    awk -v existed="$_rx3_existed" '
        FILENAME == ARGV[1] {
            sub(/\r$/, "")
            if ($0 !~ /^[a-z0-9][a-z0-9-]*\.[a-z0-9][a-z0-9-]* = [A-Za-z0-9.+-]+$/) next
            at = index($0, " = "); k = substr($0, 1, at - 1)
            if (!(k in value)) order[++count] = k
            value[k] = substr($0, at + 3)
            next
        }
        {
            sub(/\r$/, ""); line[++lines] = $0; at = index($0, "=")
            if (!at || $0 ~ /^[ \t]*#/) next
            k = substr($0, 1, at - 1); gsub(/^[ \t]+|[ \t]+$/, "", k); key[lines] = k
            if (k == "version") { v = substr($0, at + 1); gsub(/^[ \t]+|[ \t]+$/, "", v); version = v }
        }
        END {
            if (existed && version != "1") exit 1
            if (!existed) print "version = 1"
            for (i = 1; i <= lines; i++) {
                k = key[i]
                if (k != "" && (k in value)) {
                    if (!(k in done)) print k " = " value[k]
                    done[k] = 1
                } else print line[i]
            }
            for (j = 1; j <= count; j++) if (!(order[j] in done)) print order[j] " = " value[order[j]]
        }
    ' "$1" "$( [ "$_rx3_existed" = 1 ] && echo "$2" || echo /dev/null)" > "$2.new" &&
        mv -f "$2.new" "$2" && sync && return 0
    rm -f "$2.new"
    return 1
}

# Sets _rx3_rbp to the relaunched player, or empties it to stop watching.
rbp_relaunch_after_crash()
{
    _rx3_now=$(sed 's/[. ].*//' "$PROC_ROOT/uptime" 2>/dev/null)
    if [ -n "$_rx3_crashed_at" ] && [ "$((_rx3_now - _rx3_crashed_at))" -lt "$RBP_CRASH_WINDOW" ]; then
        if [ "$_rx3_without_mods" = 1 ]; then
            say "STOP: rbp pid $_rx3_rbp died again without the mods; not relaunched"
            _rx3_rbp=
            return 0
        fi
        say "rbp pid $_rx3_rbp died twice within ${RBP_CRASH_WINDOW}s; relaunching it without the mods"
        RBP_PRELOAD=$(preload_without_runtime "$RBP_PRELOAD")
        _rx3_without_mods=1
    else
        say "rbp pid $_rx3_rbp died; relaunching it"
    fi
    _rx3_crashed_at=$_rx3_now
    launch_rbp "$RBP_RESTORE_OUTPUT"
    announce_media
    _rx3_rbp=$NEW
    say "rbp relaunched, pid=$NEW, preload=${RBP_PRELOAD:-none}"
}

session_watcher()
{
    _rx3_token=$1
    _rx3_rbp=$2
    _rx3_crashed_at=
    _rx3_without_mods=0
    while [ -d "$USB/RX3_RUNTIME" ]; do
        sleep 1
        # Checked after the sleep: a newer insertion may have stopped this
        # player and finished while we slept.
        [ "$(cat "$SESSION_WATCHER" 2>/dev/null)" = "$_rx3_token" ] || break
        if [ -n "$_rx3_rbp" ] && [ ! -d "$LOCK" ] && ! rbp_alive "$_rx3_rbp"; then
            rbp_relaunch_after_crash
        fi
        mv -f "$SETTINGS_PENDING" "$SETTINGS_PENDING.taken" 2>/dev/null || continue
        if settings_merge "$SETTINGS_PENDING.taken" "$USB/RX3_RUNTIME/settings.cfg"; then
            say "Utility changes saved in settings.cfg"
        else
            say "WARNING: settings.cfg is not a version 1 settings file; Utility changes not saved"
        fi
        rm -f "$SETTINGS_PENDING.taken"
    done
}

# $1: the pid of the player this insertion leaves running.
start_session_watcher()
{
    echo "$$" > "$SESSION_WATCHER" || return 1
    session_watcher "$$" "$1" < /dev/null > /dev/null 2>&1 &
}

preload_contains()
{
    case ":$PREVIOUS_PRELOAD:" in
        *":$1:"*) return 0 ;;
        *) return 1 ;;
    esac
}

register_rbp_sha1()
{
    case " $SUPPORTED_SHA1 " in
        *" $1 "*) ;;
        *) SUPPORTED_SHA1="$SUPPORTED_SHA1 $1" ;;
    esac
}

register_prepare_hook()      { register_lifecycle_hook prepare "$1"; }
register_after_launch_hook() { register_lifecycle_hook after "$1"; }
register_post_launch_hook()  { register_lifecycle_hook post "$1"; }
register_report_hook()       { register_lifecycle_hook report "$1"; }

validate_tmp_contract_path()
{
    case "$1" in
        /tmp/*)
            case "$1" in
                *[!A-Za-z0-9_./-]*|*/../*|*/..|*/./*|*/.) return 1 ;;
                *) return 0 ;;
            esac
            ;;
        *) return 1 ;;
    esac
}

register_ready_file()
{
    validate_tmp_contract_path "$1" || {
        say "FAILED: $CURRENT_MODULE registered unsafe readiness path [$1]"
        MODULE_LOAD_FAILED=1
        return 1
    }
    RBP_READY_FILES="$RBP_READY_FILES $1"
}

register_pid_ready_file()
{
    register_ready_file "$1" || return 1
    RBP_PID_READY_FILES="$RBP_PID_READY_FILES $1"
}

ready_file_matches_pid()
{
    _rx3_ready_file=$1
    _rx3_ready_pid=$2
    [ -s "$_rx3_ready_file" ] || return 1
    case " $RBP_PID_READY_FILES " in
        *" $_rx3_ready_file "*)
            [ "$(cat "$_rx3_ready_file" 2>/dev/null)" = "$_rx3_ready_pid" ] ;;
        *) return 0 ;;
    esac
}

register_diagnostic_file()
{
    validate_tmp_contract_path "$1" || {
        say "FAILED: $CURRENT_MODULE registered unsafe diagnostic path [$1]"
        MODULE_LOAD_FAILED=1
        return 1
    }
    RBP_DIAGNOSTIC_FILES="$RBP_DIAGNOSTIC_FILES $1"
}

# How long a relaunched rbp is given to come up.
RBP_LAUNCH_TIMEOUT=8

# Wait for the process to be up, and no longer than it takes.
#
# Sitting out the whole window costs the operator the media list: a restarted
# player knows nothing of a drive that is already mounted, and nothing is
# announced to it until it has been declared up. A registered readiness file is
# written from inside the hook's own constructor, so seeing it is at once proof
# that the launch did not crash and a reason to stop waiting. Without one there
# is no signal to wait for, and the full window is the only guard left.
wait_for_rbp()
{
    _rx3_pid=$1
    RBP_SETTLED_AFTER=0
    while [ "$RBP_SETTLED_AFTER" -lt "$RBP_LAUNCH_TIMEOUT" ]; do
        rbp_alive "$_rx3_pid" || break
        if [ -n "$RBP_READY_FILES" ]; then
            _rx3_pending=0
            for _rx3_ready in $RBP_READY_FILES; do
                ready_file_matches_pid "$_rx3_ready" "$_rx3_pid" || _rx3_pending=1
            done
            [ "$_rx3_pending" = "0" ] && break
        fi
        sleep 1
        RBP_SETTLED_AFTER=$((RBP_SETTLED_AFTER + 1))
    done
    say "rbp settled after ${RBP_SETTLED_AFTER}s"
}

run_hooks()
{
    _rx3_hooks=$1
    _rx3_hook_failed=0
    for _rx3_hook in $_rx3_hooks; do
        case " $DISABLED_MODULES " in *" ${_rx3_hook%%:*} "*) continue ;; esac
        _rx3_hook=${_rx3_hook#*:}
        RUNNING_HOOK=$_rx3_hook
        "$_rx3_hook" || {
            say "FAILED: lifecycle hook $_rx3_hook"
            _rx3_hook_failed=1
        }
    done
    RUNNING_HOOK=""
    return "$_rx3_hook_failed"
}
