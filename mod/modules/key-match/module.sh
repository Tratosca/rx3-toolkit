#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
module_begin key-match key_match
key_match_prepare()
{
    # Same default as the Toolkit: no added suggestion.
    key_match_rules=$(module_setting key-match.rules 0)
    case "$key_match_rules" in
        [0-9]|1[0-5]) ;; *) key_match_rules=0 ;;
    esac
    key_match_rules=$((key_match_rules & 14))
    module_export RX3_KEY_MATCH_RULES "$key_match_rules" "Key Match rules"
    return 0
}
register_prepare_hook key_match_prepare
