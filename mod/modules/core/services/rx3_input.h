/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_INPUT_H
#define RX3_INPUT_H
#include "../api/rx3_input_api.h"
/* The owner-taking entries behind the owner-less ones. Only the module
   runtime calls them: it registers for the module that is starting and
   releases by that module when it stops. */
struct rx3_input_owned {
    int (*register_pad)(const void *owner, unsigned int priority, rx3_pad_handler);
    int (*register_key)(const void *owner, unsigned int priority, rx3_key_handler);
    int (*register_lights)(const void *owner, unsigned int refresh, rx3_light_fn);
    int (*claim_mode_keys)(const void *owner);
    void (*unregister_owner)(const void *owner);
};
extern const struct rx3_input_owned rx3_input_owned;
/* The action the core runs when a physical pad-mode key is pressed. */
void rx3_input_bind_mode_keys(void (*action)(void));
/* Diagnostic: describe this many SEND_KEY events in the log. */
void rx3_input_trace_keys(unsigned int limit);
#endif
