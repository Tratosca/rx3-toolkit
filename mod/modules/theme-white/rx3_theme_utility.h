/* SPDX-License-Identifier: MPL-2.0
 * DISPLAY MODE in UTILITY, among the stock rows. The core builds the table;
 * this row only says which mode is shown and takes the DJ's choice.
 */
#ifndef RX3_THEME_UTILITY_H
#define RX3_THEME_UTILITY_H

static const uint16_t utility_theme_title[] = {
    ' ', ' ', ' ', ' ', ' ', ' ', 'D', 'I', 'S', 'P', 'L', 'A', 'Y',
    ' ', 'M', 'O', 'D', 'E', 0
};
static const uint16_t utility_dark[] = {'D', 'A', 'R', 'K', 0};
static const uint16_t utility_light[] = {'L', 'I', 'G', 'H', 'T', 0};
static const uint16_t *const utility_theme_choices[] = {utility_dark, utility_light};

static unsigned int utility_theme_current(void)
{
    return theme_light_active() != 0;
}

/* The draw callbacks make the switch; this only asks for it. */
static void utility_theme_chosen(unsigned int choice)
{
    if ((choice != 0u) != (theme_light_active() != 0))
        __sync_bool_compare_and_swap(&theme_toggle_pending, 0, 2);
}

/* Before stock row 28, where DISPLAY MODE has always been. */
static const struct rx3_utility_choice utility_theme_row = {
    utility_theme_title, utility_theme_choices, 2u, 28u,
    utility_theme_current, utility_theme_chosen
};

static void utility_install_theme_row(void)
{
    if (!framework->utility || !framework->utility->add_row(&utility_theme_row))
        log_line("light theme: no DISPLAY MODE row in Utility");
}

static void utility_remove_theme_row(void)
{
    if (framework->utility) framework->utility->remove_row(&utility_theme_row);
}

#endif /* RX3_THEME_UTILITY_H */
