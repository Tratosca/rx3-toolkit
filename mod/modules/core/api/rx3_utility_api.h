/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_UTILITY_API_H
#define RX3_UTILITY_API_H
/* A choice row a module adds among UTILITY's own rows, drawn like the stock
 * choice rows. The core builds the one table the firmware reads and is the
 * only writer of its references to it; the module only answers.
 * Add the row from start(): the core builds the table once modules have
 * started, keeps these pointers for the life of the process, and removes the
 * row's link to its module when that module stops.
 */
struct rx3_utility_choice {
    const uint16_t *label;           /* indented like the stock rows */
    const uint16_t *const *choices;  /* the texts shown, one per choice */
    unsigned int count;              /* 2 or more */
    unsigned int before;             /* the stock row it goes before, 1 to 32 */
    unsigned int (*current)(void);   /* the choice to show; any thread */
    void (*chosen)(unsigned int);    /* the DJ committed another one; any thread */
};
struct rx3_utility_service {
    int (*add_row)(const struct rx3_utility_choice *row);
    void (*remove_row)(const struct rx3_utility_choice *row);
};
#endif
