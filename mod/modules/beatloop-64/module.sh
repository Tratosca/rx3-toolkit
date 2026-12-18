#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Runtime registration for the 64-beat Beat Loop patch.
#
# BEAT LOOP page 1 becomes 1/2, 1, 2, 4, 8, 16, 32, 64. The pad table maps
# pad 8 to length index 18, one past the last stock index. Each of the three
# 18-way switches that turn an index into beats falls through to a branch no
# stock table reaches; those branches go to a three-instruction 64/1 case in
# allinone_debug::simdCompareTest(Uint2), a debug routine the player never
# calls. The pad lights and the slip-mode length check keep their own copies
# of each pad's length, so both are shifted too.

module_begin beatloop-64 beatloop_64

register_patch 5028624 '\002\000\000\000' '\004\000\000\000' BEATLOOP_PAD_index_1_2_to_4
register_patch 5028628 '\004\000\000\000' '\007\000\000\000' BEATLOOP_PAD_index_2_4_to_7
register_patch 5028632 '\007\000\000\000' '\010\000\000\000' BEATLOOP_PAD_index_3_7_to_8
register_patch 5028636 '\010\000\000\000' '\011\000\000\000' BEATLOOP_PAD_index_4_8_to_9
register_patch 5028640 '\011\000\000\000' '\012\000\000\000' BEATLOOP_PAD_index_5_9_to_10
register_patch 5028644 '\012\000\000\000' '\013\000\000\000' BEATLOOP_PAD_index_6_10_to_11
register_patch 5028648 '\013\000\000\000' '\014\000\000\000' BEATLOOP_PAD_index_7_11_to_12
register_patch 5028652 '\014\000\000\000' '\022\000\000\000' BEATLOOP_PAD_index_8_12_to_18
register_patch 5028728 '\001\000\000\000' '\002\000\000\000' slip_check_PAD_beats_3_1_to_2
register_patch 5028732 '\002\000\000\000' '\004\000\000\000' slip_check_PAD_beats_4_2_to_4
register_patch 5028736 '\004\000\000\000' '\010\000\000\000' slip_check_PAD_beats_5_4_to_8
register_patch 5028740 '\010\000\000\000' '\020\000\000\000' slip_check_PAD_beats_6_8_to_16
register_patch 5028744 '\020\000\000\000' '\040\000\000\000' slip_check_PAD_beats_7_16_to_32
register_patch 5028748 '\040\000\000\000' '\100\000\000\000' slip_check_PAD_beats_8_32_to_64
register_patch 5028784 '\004\000\000\000' '\002\000\000\000' slip_check_PAD_division_1_4_to_2
register_patch 5028788 '\002\000\000\000' '\001\000\000\000' slip_check_PAD_division_2_2_to_1
register_patch 5018600 '\001\000\000\000' '\002\000\000\000' LED_PAD_beats_3_1_to_2
register_patch 5018604 '\002\000\000\000' '\004\000\000\000' LED_PAD_beats_4_2_to_4
register_patch 5018608 '\004\000\000\000' '\010\000\000\000' LED_PAD_beats_5_4_to_8
register_patch 5018612 '\010\000\000\000' '\020\000\000\000' LED_PAD_beats_6_8_to_16
register_patch 5018616 '\020\000\000\000' '\040\000\000\000' LED_PAD_beats_7_16_to_32
register_patch 5018620 '\040\000\000\000' '\100\000\000\000' LED_PAD_beats_8_32_to_64
register_patch 5018656 '\004\000\000\000' '\002\000\000\000' LED_PAD_division_1_4_to_2
register_patch 5018660 '\002\000\000\000' '\001\000\000\000' LED_PAD_division_2_2_to_1
register_patch 5369872 '\377\023\000\000' '\375\023\000\000' PAD1_off_image_5119_to_5117
register_patch 5369848 '\000\024\000\000' '\376\023\000\000' PAD1_on_image_5120_to_5118
register_patch 5369812 '\375\023\000\000' '\373\023\000\000' PAD2_off_image_5117_to_5115
register_patch 5369788 '\376\023\000\000' '\374\023\000\000' PAD2_on_image_5118_to_5116
register_patch 5369752 '\373\023\000\000' '\001\024\000\000' PAD3_off_image_5115_to_5121
register_patch 5369728 '\374\023\000\000' '\002\024\000\000' PAD3_on_image_5116_to_5122
register_patch 5369692 '\001\024\000\000' '\013\024\000\000' PAD4_off_image_5121_to_5131
register_patch 5369668 '\002\024\000\000' '\014\024\000\000' PAD4_on_image_5122_to_5132
register_patch 5369632 '\013\024\000\000' '\023\024\000\000' PAD5_off_image_5131_to_5139
register_patch 5369608 '\014\024\000\000' '\024\024\000\000' PAD5_on_image_5132_to_5140
register_patch 5369572 '\023\024\000\000' '\371\023\000\000' PAD6_off_image_5139_to_5113
register_patch 5369548 '\024\024\000\000' '\372\023\000\000' PAD6_on_image_5140_to_5114
register_patch 5369512 '\371\023\000\000' '\003\024\000\000' PAD7_off_image_5113_to_5123
register_patch 5369488 '\372\023\000\000' '\004\024\000\000' PAD7_on_image_5114_to_5124
register_patch 3116308 '\032\000\000\352' '\066\205\364\352' execAutoBeatLoop_index18_to_64_beat_case
register_patch 106996 '\360\100\055\351' '\001\300\240\343' execAutoBeatLoop_64_beat_case_den_1
register_patch 107000 '\000\013\321\355' '\100\340\240\343' execAutoBeatLoop_64_beat_case_num_64
register_patch 107004 '\024\320\115\342' '\342\172\013\352' execAutoBeatLoop_64_beat_case_rejoin
register_patch 3138964 '\021\000\000\352' '\031\157\364\352' onKey_Pad_set_index18_to_64_beat_case
register_patch 107008 '\010\140\215\342' '\001\300\240\343' onKey_Pad_set_64_beat_case_den_1
register_patch 107012 '\000\160\122\342' '\100\340\240\343' onKey_Pad_set_64_beat_case_num_64
register_patch 107016 '\217\007\115\364' '\366\220\013\352' onKey_Pad_set_64_beat_case_rejoin
register_patch 3139864 '\021\000\000\352' '\073\156\364\352' onKey_Pad_compare_index18_to_64_beat_case
register_patch 107020 '\000\013\320\355' '\001\060\240\343' onKey_Pad_compare_64_beat_case_den_1
register_patch 107024 '\217\007\106\364' '\100\040\240\343' onKey_Pad_compare_64_beat_case_num_64
register_patch 107028 '\027\000\000\332' '\324\221\013\352' onKey_Pad_compare_64_beat_case_rejoin

beatloop_64_report()
{
    say "Beat Loop pads: 1/2 1 2 4 8 16 32 64"
}

register_report_hook beatloop_64_report
