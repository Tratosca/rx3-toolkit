/* SPDX-License-Identifier: MPL-2.0 */
/* Notices in the native header, private to the core: see rx3_message.c. */
#ifndef RX3_MESSAGE_H
#define RX3_MESSAGE_H
#include "../services/rx3_notice.h"
extern uint16_t message_display_text[96];
extern unsigned message_display_active, message_refresh_pending;
extern void (*rx3_message_refresh)(void);
extern int messages_enabled;
int rx3_message_allowed(void);
int rx3_message_call_site_ready(void);
void rx3_message_run_pending(void);
enum rx3_notice_result rx3_message_show_startup(void);
#endif
