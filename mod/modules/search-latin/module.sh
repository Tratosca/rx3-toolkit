#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Accent-insensitive browsing. The code lives in the performance core's shared
# object; this module only tells the operator what it does.

module_begin search-latin search_latin

search_latin_prepare()
{
    say "Accent folding prepared: browse queries are folded before the search"
}

search_latin_after_launch()
{
    say "SEARCH: typing a letter without its accent finds the track anyway"
}

register_prepare_hook search_latin_prepare
register_after_launch_hook search_latin_after_launch
