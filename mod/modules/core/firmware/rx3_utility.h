/* SPDX-License-Identifier: MPL-2.0 */
/* The RX3 TOOLKIT section of Utility, private to the core: see rx3_utility.c. */
#ifndef RX3_UTILITY_H
#define RX3_UTILITY_H
#include "../api/rx3_utility_api.h"
int rx3_utility_add(const struct rx3_utility_choice *row);
void rx3_utility_drop(const struct rx3_utility_choice *row);
const char *rx3_utility_setting(const char *key);
void rx3_utility_poll(uint64_t now_us);
void rx3_utility_remove(void);
void rx3_utility_install(void);
#endif
